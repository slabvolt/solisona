/**
 * Demo / simulator transport. Models a binaural pair speaking the Solisona
 * Control Service: every command is encoded to the real GATT byte layout
 * (with CRC-16) and decoded again by a simulated ear, so the protocol codec is
 * exercised end to end without hardware.
 */
import {
  channelsForRawSource,
  decodeComfort,
  decodeControl,
  decodeFittingTable,
  decodeMpoRead,
  decodeMpoWrite,
  decodeRawStream,
  decodeStatus,
  decodeStreamBlend,
  decodeSync,
  DEFAULT_COMFORT,
  DEFAULT_STREAM_BLEND,
  encodeComfort,
  encodeControl,
  encodeFittingTable,
  encodeMpoRead,
  encodeMpoWrite,
  encodeRawStream,
  encodeStatus,
  encodeStreamBlend,
  encodeSync,
  FittingOp,
  Opcode,
  RawStreamSource,
  type ComfortWire,
  type DeviceStatus,
  type EarSide,
  type FittingTableWire,
  type MpoRead,
  type RawStreamSourceCode,
  type StreamBlendWire,
} from "../protocol/gatt";
import { toHex } from "../protocol/crc16";
import { checkMpo, DEFAULT_MPO_DB_SPL } from "../dsp/mpo";
import { emptyTelemetry, type LogEntry, type Telemetry, type Transport } from "./types";

interface SimEar {
  side: EarSide;
  outputState: number;
  preset: number;
  sledType: number;
  battMv: number;
  batteryPct: number;
  runtimeMin: number;
  calibrationValid: boolean;
  volumeTrim: number;
  userCeiling: number;
  bandMpos: number[];
  confirmToken: number;
  lastRejected: boolean;
  couplerOffset: number;
  active: FittingTableWire | null;
  staged: FittingTableWire | null;
  recording: boolean;
  dropped: number;
  level: number;
  input: number;
  phase: number;
}

function newEar(side: EarSide, sledType: number, pct: number, mv: number, runtime: number): SimEar {
  return {
    side,
    outputState: 0,
    preset: 0,
    sledType,
    battMv: mv,
    batteryPct: pct,
    runtimeMin: runtime,
    calibrationValid: false,
    volumeTrim: 0,
    userCeiling: DEFAULT_MPO_DB_SPL,
    bandMpos: [100, 100, 100, 100, 100, 100, 100, 100],
    confirmToken: 0x4a1c,
    lastRejected: false,
    couplerOffset: 0,
    active: null,
    staged: null,
    recording: false,
    dropped: 0,
    level: 62,
    input: 58,
    phase: side === "left" ? 0 : 1.7,
  };
}

export class DeviceError extends Error {
  code: number;
  constructor(code: number, message: string) {
    super(message);
    this.code = code;
    this.name = "DeviceError";
  }
}

const tag = (side: EarSide) => side[0].toUpperCase();

export class DemoTransport implements Transport {
  readonly kind = "demo" as const;
  readonly capabilities = { fitting: true, presets: true, volume: true, recording: true, label: "Demo simulator" };

  private ears: Record<EarSide, SimEar> = {
    left: newEar("left", 1, 86, 1318, 612),
    right: newEar("right", 3, 73, 3892, 1490),
  };
  private syncSeq = 12;
  private linked = true;
  private txn = 0;
  private timer: ReturnType<typeof setInterval> | null = null;
  private tick = 0;
  private telemetry: Telemetry = emptyTelemetry("demo");
  private listeners = new Set<(t: Telemetry) => void>();
  private logListeners = new Set<(e: LogEntry) => void>();
  private connectedAt = 0;
  private blend: StreamBlendWire = { ...DEFAULT_STREAM_BLEND };
  private comfort: ComfortWire = { ...DEFAULT_COMFORT };
  private recSource: RawStreamSourceCode = RawStreamSource.Diag3Ch;

  async connect(): Promise<void> {
    this.telemetry.connection = "connecting";
    this.emit();
    await new Promise((r) => setTimeout(r, 180));
    this.connectedAt = Date.now();
    this.telemetry.connection = "connected";
    this.log("info", "Demo pair connected: L zinc-air Size 13, R Li-ion sled. Both ears boot muted.");
    this.refresh();
    if (!this.timer) this.timer = setInterval(() => this.step(), 120);
  }

  async disconnect(): Promise<void> {
    if (this.timer) clearInterval(this.timer);
    this.timer = null;
    this.telemetry = { ...emptyTelemetry("demo"), linked: this.linked };
    this.emit();
  }

  getTelemetry(): Telemetry {
    return this.telemetry;
  }

  subscribe(listener: (t: Telemetry) => void): () => void {
    this.listeners.add(listener);
    listener(this.telemetry);
    return () => this.listeners.delete(listener);
  }

  onLog(listener: (e: LogEntry) => void): () => void {
    this.logListeners.add(listener);
    return () => this.logListeners.delete(listener);
  }

  /** Demo-only: mark or clear the IEC 711 coupler calibration record. */
  setDemoCalibration(valid: boolean): void {
    for (const e of Object.values(this.ears)) {
      e.calibrationValid = valid;
      if (!valid && e.outputState === 1) e.outputState = 0;
    }
    this.log("info", valid ? "Demo: IEC 711 coupler calibration record stored for L and R." : "Demo: calibration records cleared; outputs return to boot muted.");
    this.refresh();
  }

  private log(direction: LogEntry["direction"], text: string) {
    const entry = { at: Date.now(), direction, text };
    this.logListeners.forEach((l) => l(entry));
  }

  private writeControl(opcode: number, arg0 = 0, arg1 = 0, arg2 = 0, sides: EarSide[] = ["left", "right"]) {
    const bytes = encodeControl(opcode, arg0, arg1, arg2, this.txn++ & 0xff);
    for (const side of sides) {
      this.log("tx", tag(side) + " 0x0002 <- " + toHex(bytes));
      const cmd = decodeControl(bytes);
      this.applyControl(this.ears[side], cmd.opcode, cmd.arg0, cmd.arg1, cmd.arg2);
    }
  }

  private applyControl(e: SimEar, opcode: number, arg0: number, arg1: number, arg2: number) {
    switch (opcode) {
      case Opcode.SafeMute:
        if (arg0 === 1) e.outputState = 2;
        else if (e.outputState === 2) e.outputState = e.calibrationValid ? 1 : 0;
        break;
      case Opcode.Arm:
        if (!e.calibrationValid) throw new DeviceError(0x83, "Arm refused: no valid coupler calibration record");
        e.outputState = 1;
        break;
      case Opcode.Disarm:
        e.outputState = 0;
        break;
      case Opcode.SetPreset:
        e.preset = Math.max(0, Math.min(3, arg0));
        break;
      case Opcode.VolumeTrim:
        e.volumeTrim = Math.max(-20, Math.min(10, (arg0 << 24) >> 24));
        break;
      case Opcode.ToneTilt:
        void arg1;
        void arg2;
        break;
      default:
        break;
    }
  }

  async setSafeMute(mute: boolean): Promise<void> {
    this.writeControl(Opcode.SafeMute, mute ? 1 : 0);
    this.syncSeq++;
    this.refresh();
  }

  async arm(): Promise<void> {
    try {
      this.writeControl(Opcode.Arm);
    } catch (e) {
      this.log("error", (e as Error).message);
      this.refresh();
      throw e;
    }
    this.refresh();
  }

  async setPreset(preset: number): Promise<void> {
    this.writeControl(Opcode.SetPreset, preset);
    this.syncSeq++;
    this.refresh();
  }

  async setVolumeTrim(side: EarSide | "both", db: number): Promise<void> {
    const v = Math.round(db) & 0xff;
    if (side === "both" || this.linked) {
      this.writeControl(Opcode.VolumeTrim, v);
    } else {
      this.writeControl(Opcode.VolumeTrim, v, 0, 0, [side]);
    }
    this.syncSeq++;
    this.refresh();
  }

  async setToneTilt(bass: number, speech: number, treble: number): Promise<void> {
    this.writeControl(Opcode.ToneTilt, bass & 0xff, speech, treble);
    this.refresh();
  }

  async setLinked(linked: boolean): Promise<void> {
    this.linked = linked;
    if (linked) this.ears.right.volumeTrim = this.ears.left.volumeTrim;
    this.syncSeq++;
    this.refresh();
  }

  async setRecording(on: boolean, source: RawStreamSourceCode = this.recSource): Promise<void> {
    this.recSource = source;
    const ch = channelsForRawSource(source);
    for (const e of Object.values(this.ears)) {
      const bytes = encodeRawStream({ command: on ? 1 : 0, state: 0, codec: 0, sampleRateHz: 16000, channels: ch, source, lc3BitrateKbps: 0, psm: 0x0081, droppedFrames: 0 });
      this.log("tx", tag(e.side) + " 0x0006 <- " + toHex(bytes));
      const cmd = decodeRawStream(bytes);
      e.recording = cmd.command === 1;
      if (on) e.dropped = 0;
    }
    this.refresh();
  }

  async setStreamBlend(blend: StreamBlendWire): Promise<StreamBlendWire> {
    const bytes = encodeStreamBlend(blend);
    this.log("tx", "L+R 0x0007 <- " + toHex(bytes));
    const decoded = decodeStreamBlend(bytes);
    this.blend = { ...decoded };
    this.syncSeq++;
    this.refresh();
    return this.telemetry.blend ?? decoded;
  }

  async setComfort(comfort: ComfortWire): Promise<ComfortWire> {
    const bytes = encodeComfort(comfort);
    this.log("tx", "L+R 0x0008 <- " + toHex(bytes));
    const decoded = decodeComfort(bytes);
    this.comfort = { ...decoded };
    this.syncSeq++;
    this.refresh();
    return this.telemetry.comfort ?? decoded;
  }

  async setMpo(side: EarSide, ceilingDbSpl: number, confirmed: boolean): Promise<MpoRead> {
    const e = this.ears[side];
    const raising = ceilingDbSpl > e.userCeiling;
    const bytes = encodeMpoWrite({
      ceilingDbSpl,
      couplerOffsetDb: e.couplerOffset,
      confirmToken: raising && confirmed ? e.confirmToken : 0,
      userConfirmedIncrease: raising && confirmed,
      storeCouplerOffset: false,
    });
    this.log("tx", tag(side) + " 0x0003 <- " + toHex(bytes));
    const w = decodeMpoWrite(bytes);
    const chk = checkMpo(w.ceilingDbSpl);
    if (!chk.ok) {
      e.lastRejected = true;
      this.log("error", tag(side) + " 0x0003 rejected: ATT error 0x" + chk.code.toString(16) + " (" + chk.reason + ")");
      this.refresh();
      throw new DeviceError(chk.code, chk.reason);
    }
    if (w.ceilingDbSpl > e.userCeiling && (!w.userConfirmedIncrease || w.confirmToken !== e.confirmToken)) {
      e.lastRejected = true;
      this.log("error", tag(side) + " 0x0003 rejected: ATT error 0x82 (confirmation token)");
      this.refresh();
      throw new DeviceError(0x82, "Confirmation token missing or wrong for a ceiling increase");
    }
    e.userCeiling = w.ceilingDbSpl;
    e.lastRejected = false;
    e.confirmToken = (e.confirmToken * 7 + 13) & 0xffff;
    const read = this.readMpo(e, true);
    this.refresh();
    return read;
  }

  private readMpo(e: SimEar, log = false): MpoRead {
    const state: MpoRead = {
      ceilingRequestedDbSpl: e.userCeiling,
      ceilingAppliedDbSpl: Math.min(e.userCeiling, ...e.bandMpos),
      couplerOffsetDb: e.couplerOffset,
      calibrationValid: e.calibrationValid,
      lastWriteRejected: e.lastRejected,
      confirmToken: e.confirmToken,
    };
    const bytes = encodeMpoRead(state);
    if (log) this.log("rx", tag(e.side) + " 0x0003 -> " + toHex(bytes));
    return decodeMpoRead(bytes);
  }

  async pushFitting(side: EarSide, table: FittingTableWire, persist: boolean): Promise<FittingTableWire> {
    const e = this.ears[side];
    const stage = encodeFittingTable({ ...table, operation: FittingOp.Stage, ear: side });
    this.log("tx", tag(side) + " 0x0004 <- stage " + stage.length + " B, crc " + toHex(stage.slice(136), ""));
    const staged = decodeFittingTable(stage);
    if (staged.ear !== side) throw new DeviceError(0x85, "Wrong ear");
    for (const b of staged.bands) {
      if (b.bandMpoDbSpl > 110) throw new DeviceError(0x80, "band_mpo above 110.0 dB SPL");
    }
    e.staged = staged;

    const commit = encodeFittingTable({ ...table, operation: persist ? FittingOp.CommitPersist : FittingOp.Commit, ear: side });
    this.log("tx", tag(side) + " 0x0004 <- " + (persist ? "commit+persist" : "commit") + " table_id " + table.tableId);
    const c = decodeFittingTable(commit);
    if (!e.staged || e.staged.tableId !== c.tableId) throw new DeviceError(0x86, "Nothing staged, or table_id mismatch");
    e.active = { ...e.staged, operation: FittingOp.Read };
    e.staged = null;
    e.bandMpos = e.active.bands.map((b) => b.bandMpoDbSpl);

    const readback = encodeFittingTable(e.active);
    this.log("rx", tag(side) + " 0x0004 -> readback " + readback.length + " B, matches staged table");
    this.refresh();
    return decodeFittingTable(readback);
  }

  private statusOf(e: SimEar): DeviceStatus {
    const bytes = encodeStatus({
      protocolVersion: 1,
      earSide: e.side === "left" ? 1 : 2,
      outputState: e.outputState,
      activePreset: e.preset,
      flags: {
        rawRecording: e.recording,
        beamformerCardioid: e.preset === 1,
        feedbackSuppressor: true,
        calibrationValid: e.calibrationValid,
        peerInSync: true,
        leAudioStream: e.preset === 3,
        fittingLoaded: e.active !== null,
      },
      sledType: e.sledType,
      battMv: e.battMv,
      batteryPct: Math.round(e.batteryPct),
      runtimeMin: Math.round(e.runtimeMin),
      dspFaultFlags: 0,
      mpoAppliedDbSpl: Math.min(e.userCeiling, ...e.bandMpos),
      volumeTrimDb: e.volumeTrim,
      syncSeq: this.syncSeq,
    });
    return decodeStatus(bytes);
  }

  private step() {
    this.tick++;
    const t = this.tick * 0.12;
    for (const e of Object.values(this.ears)) {
      e.phase += 0.12;
      const env =
        0.55 +
        0.25 * Math.sin(t * 1.7 + e.phase) +
        0.12 * Math.sin(t * 4.3 + e.phase * 2) +
        0.08 * Math.sin(t * 9.1 + e.phase);
      const burst = Math.sin(t * 0.23 + e.phase) > 0.92 ? 10 : 0;
      e.input = 52 + env * 22 + burst + (Math.random() - 0.5) * 2;
      const gain = e.outputState === 1 ? 8 + e.volumeTrim + (e.preset === 1 ? -1 : 0) : -60;
      const ceiling = Math.min(e.userCeiling, ...e.bandMpos);
      e.level = e.outputState === 1 ? Math.min(e.input + gain, ceiling - 1.5 - Math.random() * 2) : 0;
      const drain = (e.recording ? 3 : 1) / 3600 / 8;
      e.batteryPct = Math.max(0, e.batteryPct - drain * (e.sledType === 3 ? 0.6 : 1));
      e.runtimeMin = Math.max(0, e.runtimeMin - 0.12 / 60);
      if (e.recording && Math.random() < 0.004) e.dropped++;
    }
    this.refresh();
  }

  private refresh() {
    const ears: Telemetry["ears"] = {};
    const raw: Telemetry["raw"] = {};
    const mpo: Telemetry["mpo"] = {};
    for (const e of Object.values(this.ears)) {
      ears[e.side] = { side: e.side, status: this.statusOf(e), levelDbSpl: e.level, inputDbSpl: e.input };
      raw[e.side] = decodeRawStream(
        encodeRawStream({
          command: 0,
          state: e.recording ? 1 : 0,
          codec: 0,
          sampleRateHz: 16000,
          channels: channelsForRawSource(this.recSource),
          source: this.recSource,
          lc3BitrateKbps: 0,
          psm: 0x0081,
          droppedFrames: e.dropped,
        }),
      );
      mpo[e.side] = this.readMpo(e);
    }
    const l = this.ears.left;
    this.telemetry = {
      kind: "demo",
      connection: this.telemetry.connection,
      ears,
      sync: decodeSync(
        encodeSync({
          syncSeq: this.syncSeq,
          origin: 3,
          preset: l.preset,
          volumeTrimL: l.volumeTrim,
          volumeTrimR: this.ears.right.volumeTrim,
          muteState: l.outputState,
          linkedVolume: this.linked,
          ageMs: Math.min(65535, Date.now() - this.connectedAt),
        }),
      ),
      raw,
      mpo,
      blend: decodeStreamBlend(
        encodeStreamBlend({
          ...this.blend,
          streamDetected: l.preset === 3,
          micsDucked: l.preset === 3 && this.blend.mode !== 0,
          activeType: l.preset === 3 ? 2 : 0,
          appliedStreamPct: l.preset === 3 ? (this.blend.mode === 0 ? 0 : this.blend.mode === 2 ? 100 : this.blend.blendPct) : 0,
        }),
      ),
      comfort: decodeComfort(
        encodeComfort({
          ...this.comfort,
          maskerPlaying: this.comfort.maskerMode !== 0 && l.outputState === 1,
          diagRecordingActive: l.recording && this.recSource !== RawStreamSource.RawFront,
        }),
      ),
      bench: null,
      latencyMs: 2.15 + Math.sin(this.tick * 0.05) * 0.04,
      linked: this.linked,
      message: null,
    };
    this.emit();
  }

  private emit() {
    this.listeners.forEach((l) => l(this.telemetry));
  }
}
