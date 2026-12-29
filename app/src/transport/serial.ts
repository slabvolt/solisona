/**
 * Web Serial transport for the Stage 1 Teensy 4.1 bench (firmware/teensy-bench).
 *
 * Line-delimited protocol at 115200 baud:
 *   STATUS / ?                              -> full telemetry line
 *   ARM | MUTE                              -> output arm / SafeMute
 *   PROG <0..3>                             -> Quiet, Restaurant, Music, Calls/Stream
 *   BEAM <omni|cardioid> | FB <0|1>         -> beamformer & adaptive feedback notch
 *   VOL [L|R|BOTH] <db>                     -> volume trim (-24..+12 dB)
 *   TONE <bass> <speech> <treble>           -> 3-band tone tilt (-6..+6 dB)
 *   FIT_STAGE <276-hex>                     -> 138-byte GATT 0x0004 WDRC table + CRC-16
 *   FIT_COMMIT <left|right> <table_id>      -> atomic lock-free commit
 *   FIT_READ <left|right>                   -> 138-byte GATT readback + CRC-16
 *   MPO_REQ [left|right|both] <db>          -> lower immediately or return 16-bit raise token
 *   MPO_CONFIRM <hex4>                      -> confirm two-step MPO raise (<= 110.0 dB SPL)
 *   CAL_SET <offset_db> | CAL_CLEAR         -> IEC 711 coupler calibration gate
 *   LOG | STOP                              -> onboard microSD raw WAV logging
 */
import {
  APP_ERRORS,
  decodeFittingTable,
  DEFAULT_COMFORT,
  DEFAULT_STREAM_BLEND,
  EAR_CODE,
  encodeFittingTable,
  FittingOp,
  PROTOCOL_VERSION,
  RAW_STREAM_SOURCE_SERIAL,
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
import {
  emptyTelemetry,
  type BenchTelemetry,
  type EarTelemetry,
  type LogEntry,
  type Telemetry,
  type Transport,
} from "./types";

export const TEENSY_BAUD = 115200;

export interface ParsedSerialStatus {
  bench: BenchTelemetry;
  armed: boolean;
  muted: boolean;
  calibrationValid: boolean;
  couplerOffsetDb: number;
  program: number;
  beamformerCardioid: boolean;
  feedbackSuppressor: boolean;
  volL: number;
  volR: number;
  mpoL: number;
  mpoR: number;
  rmsL: number;
  rmsR: number;
  ceilL: number;
  ceilR: number;
  clipCount: number;
  underruns: number;
  generation: number;
  blend?: Partial<StreamBlendWire>;
  comfort?: Partial<ComfortWire>;
  logSource?: RawStreamSourceCode;
}

function parseLogSourceName(s?: string): RawStreamSourceCode | undefined {
  if (!s) return undefined;
  const k = s.toLowerCase();
  if (k === "raw_front" || k === "0") return RawStreamSource.RawFront;
  if (k === "post_mpo" || k === "1") return RawStreamSource.PostMpo;
  if (k === "raw_post_mpo" || k === "2") return RawStreamSource.RawFrontAndPostMpo;
  if (k === "diag_3ch" || k === "3") return RawStreamSource.Diag3Ch;
  return undefined;
}

function parseKeyValues(text: string): Record<string, string> {
  const fields: Record<string, string> = {};
  for (const m of text.matchAll(/(\w+)=(\S+)/g)) fields[m[1]] = m[2];
  return fields;
}

/** Parse a full STATUS line from the upgraded Teensy 4.1 firmware. */
export function parseSerialStatus(line: string): ParsedSerialStatus | null {
  const text = line.trim();
  if (!/^STATUS\s+/.test(text)) return null;
  const f = parseKeyValues(text);
  if (!("armed" in f)) return null;
  const num = (k: string, fallback = 0) => {
    const v = parseFloat((f[k] ?? "").replace("%", ""));
    return Number.isFinite(v) ? v : fallback;
  };
  const armed = f.armed === "1" || f.armed === "true";
  const muted = f.mute === "1" || f.mute === "true" || !armed;
  const cal = f.cal === "1" || f.cal === "true";
  const ceilL = num("ceilL", num("ceil", 0));
  const ceilR = num("ceilR", ceilL);
  const rmsL = num("rmsL", -96);
  const rmsR = num("rmsR", -96);
  const clipCount = Math.round(num("clip", 0));
  const underruns = Math.round(num("underruns", 0));
  const generation = Math.round(num("gen", 0));
  return {
    bench: {
      outputArmed: armed && !muted,
      peakL: num("peakL"),
      peakR: num("peakR"),
      ceilingFraction: Math.max(ceilL, ceilR),
      logging: f.log ?? "off",
      logSource: parseLogSourceName(f.log_src),
      cpuPct: num("cpu"),
      memMax: Math.round(num("mem")),
      rmsLDbSpl: rmsL,
      rmsRDbSpl: rmsR,
      clipCount,
      underruns,
      generation,
      rawLine: text,
    },
    armed,
    muted,
    calibrationValid: cal,
    couplerOffsetDb: num("cal_off", 0),
    program: Math.max(0, Math.min(3, Math.round(num("prog", 0)))),
    beamformerCardioid: f.beam === "cardioid",
    feedbackSuppressor: f.fb !== "0",
    volL: num("volL", 0),
    volR: num("volR", 0),
    mpoL: num("mpoL", DEFAULT_MPO_DB_SPL),
    mpoR: num("mpoR", DEFAULT_MPO_DB_SPL),
    rmsL,
    rmsR,
    ceilL,
    ceilR,
    clipCount,
    underruns,
    generation,
    blend: "blend_mode" in f ? {
      mode: Math.max(0, Math.min(2, Math.round(num("blend_mode", 1)))),
      blendPct: Math.max(0, Math.min(100, Math.round(num("blend_pct", 50)))),
      autoDuck: f.duck !== "0",
      releaseMs: Math.max(100, Math.min(1000, Math.round(num("rel", 200)))),
    } : undefined,
    comfort: "wind" in f ? {
      windMode: f.wind === "1",
      ownVoice: f.ov === "1",
      maskerMode: Math.max(0, Math.min(2, Math.round(num("mask", 0)))),
      maskerLevel: Math.max(0, Math.min(100, Math.round(num("mlev", 20)))),
    } : undefined,
    logSource: parseLogSourceName(f.log_src),
  };
}

/** Parse one Teensy status line (supports both new STATUS and legacy out=armed formats). */
export function parseTeensyStatus(line: string): BenchTelemetry | null {
  const rich = parseSerialStatus(line);
  if (rich) return rich.bench;

  const text = line.trim();
  if (!/^out=(armed|muted)\b/.test(text)) return null;
  const fields = parseKeyValues(text);
  const num = (k: string) => {
    const v = parseFloat((fields[k] ?? "").replace("%", ""));
    return Number.isFinite(v) ? v : 0;
  };
  return {
    outputArmed: fields.out === "armed",
    peakL: num("peakL"),
    peakR: num("peakR"),
    ceilingFraction: num("ceil"),
    logging: fields.log ?? "off",
    cpuPct: num("cpu"),
    memMax: num("mem"),
    rawLine: text,
  };
}

function fromHex(hex: string): Uint8Array {
  const clean = hex.trim();
  if (clean.length % 2 !== 0) throw new Error("Invalid hex payload length");
  const out = new Uint8Array(clean.length / 2);
  for (let i = 0; i < out.length; i++) {
    const byte = parseInt(clean.slice(i * 2, i * 2 + 2), 16);
    if (!Number.isFinite(byte)) throw new Error("Invalid hex character in fitting readback");
    out[i] = byte;
  }
  return out;
}

export interface SerialPortLike {
  open(options: { baudRate: number }): Promise<void>;
  close(): Promise<void>;
  readable: ReadableStream<Uint8Array> | null;
  writable: WritableStream<Uint8Array> | null;
  addEventListener?(type: string, listener: () => void): void;
}

interface SerialLike {
  requestPort(): Promise<SerialPortLike>;
}

export function webSerialSupported(): boolean {
  return typeof navigator !== "undefined" && "serial" in navigator;
}

interface PendingCommand {
  expectStatus: boolean;
  resolve: (line: string) => void;
  reject: (err: Error) => void;
  timer: ReturnType<typeof setTimeout>;
}

export class SerialTransport implements Transport {
  readonly kind = "serial" as const;
  readonly capabilities = {
    fitting: true,
    presets: true,
    volume: true,
    recording: true,
    label: "Teensy 4.1 bench (USB serial)",
  };

  private port: SerialPortLike | null = null;
  private reader: ReadableStreamDefaultReader<Uint8Array> | null = null;
  private writer: WritableStreamDefaultWriter<Uint8Array> | null = null;
  private telemetry: Telemetry = emptyTelemetry("serial");
  private listeners = new Set<(t: Telemetry) => void>();
  private logListeners = new Set<(e: LogEntry) => void>();
  private closed = false;
  private pending: PendingCommand | null = null;
  private cmdChain: Promise<unknown> = Promise.resolve();
  private lastStatus: ParsedSerialStatus | null = null;

  async connect(injectedPort?: SerialPortLike): Promise<void> {
    if (!injectedPort && !webSerialSupported()) {
      throw new Error("Web Serial is not available in this browser. Use Chrome or Edge on desktop.");
    }
    this.set({ connection: "connecting", message: null });
    try {
      if (injectedPort) {
        this.port = injectedPort;
      } else {
        const serial = (navigator as unknown as { serial: SerialLike }).serial;
        this.port = await serial.requestPort();
      }
      await this.port.open({ baudRate: TEENSY_BAUD });
    } catch (e) {
      this.set({ connection: "error", message: (e as Error).message });
      throw e;
    }
    this.closed = false;
    if (this.port.writable) this.writer = this.port.writable.getWriter();
    this.set({
      connection: "connected",
      latencyMs: 2.9,
      message: "Teensy 4.1 bench connected at 115200 baud.",
    });
    this.log("info", "Serial port open at 115200 baud.");
    void this.readLoop();
    // Request initial status snapshot (non-fatal if bench is still booting)
    this.sendCommand("STATUS", 1500).catch(() => {});
  }

  async disconnect(): Promise<void> {
    this.closed = true;
    if (this.pending) {
      clearTimeout(this.pending.timer);
      this.pending.reject(new Error("Serial port disconnected."));
      this.pending = null;
    }
    try {
      await this.reader?.cancel();
    } catch {}
    try {
      this.writer?.releaseLock();
    } catch {}
    this.writer = null;
    try {
      await this.port?.close();
    } catch {}
    this.port = null;
    this.lastStatus = null;
    this.telemetry = emptyTelemetry("serial");
    this.emit();
  }

  private async readLoop() {
    if (!this.port?.readable) return;
    const decoder = new TextDecoder();
    let buffer = "";
    this.reader = this.port.readable.getReader();
    try {
      while (!this.closed) {
        const { value, done } = await this.reader.read();
        if (done) break;
        if (!value) continue;
        buffer += decoder.decode(value, { stream: true });
        let idx: number;
        while ((idx = buffer.indexOf("\n")) >= 0) {
          const line = buffer.slice(0, idx).replace(/\r$/, "");
          buffer = buffer.slice(idx + 1);
          this.handleLine(line);
        }
      }
    } catch (e) {
      if (!this.closed) this.log("error", "Serial read failed: " + (e as Error).message);
    } finally {
      try {
        this.reader?.releaseLock();
      } catch {}
      this.reader = null;
      if (!this.closed) this.set({ connection: "disconnected", message: "Serial port closed." });
    }
  }

  private applyParsedStatus(parsed: ParsedSerialStatus) {
    this.lastStatus = parsed;
    const makeEar = (side: EarSide): EarTelemetry => {
      const isLeft = side === "left";
      const outputState = parsed.armed && !parsed.muted ? 1 : parsed.calibrationValid ? 2 : 0;
      const status: DeviceStatus = {
        protocolVersion: PROTOCOL_VERSION,
        earSide: EAR_CODE[side],
        outputState,
        activePreset: parsed.program,
        flags: {
          rawRecording: parsed.bench.logging !== "off",
          beamformerCardioid: parsed.beamformerCardioid,
          feedbackSuppressor: parsed.feedbackSuppressor,
          calibrationValid: parsed.calibrationValid,
          peerInSync: true,
          leAudioStream: false,
          fittingLoaded: true,
        },
        sledType: 4, // no sled / bench supply
        battMv: 5000,
        batteryPct: null,
        runtimeMin: null,
        dspFaultFlags: parsed.underruns > 0 ? 1 : 0,
        mpoAppliedDbSpl: isLeft ? parsed.mpoL : parsed.mpoR,
        volumeTrimDb: isLeft ? parsed.volL : parsed.volR,
        syncSeq: parsed.generation & 0xffff,
      };
      const rms = isLeft ? parsed.rmsL : parsed.rmsR;
      return {
        side,
        status,
        levelDbSpl: rms <= -90 ? 0 : rms,
        inputDbSpl: rms <= -90 ? 0 : rms,
      };
    };

    const makeMpo = (side: EarSide): MpoRead => {
      const val = side === "left" ? parsed.mpoL : parsed.mpoR;
      return {
        ceilingRequestedDbSpl: val,
        ceilingAppliedDbSpl: val,
        couplerOffsetDb: parsed.couplerOffsetDb,
        calibrationValid: parsed.calibrationValid,
        lastWriteRejected: false,
        confirmToken: 0,
      };
    };

    this.set({
      bench: parsed.bench,
      blend: parsed.blend ? { ...(this.telemetry.blend ?? DEFAULT_STREAM_BLEND), ...parsed.blend } : this.telemetry.blend,
      comfort: parsed.comfort ? { ...(this.telemetry.comfort ?? DEFAULT_COMFORT), ...parsed.comfort } : this.telemetry.comfort,
      ears: { left: makeEar("left"), right: makeEar("right") },
      mpo: { left: makeMpo("left"), right: makeMpo("right") },
      latencyMs: 2.9,
    });
  }

  private handleLine(line: string) {
    const trimmed = line.trim();
    if (!trimmed) return;

    const rich = parseSerialStatus(trimmed);
    if (rich) {
      this.log("rx", trimmed);
      this.applyParsedStatus(rich);
      if (this.pending && this.pending.expectStatus) {
        const p = this.pending;
        this.pending = null;
        clearTimeout(p.timer);
        p.resolve(trimmed);
      }
      return;
    }

    const legacy = parseTeensyStatus(trimmed);
    if (legacy) {
      this.log("rx", legacy.rawLine);
      this.set({ bench: legacy });
      if (this.pending && this.pending.expectStatus) {
        const p = this.pending;
        this.pending = null;
        clearTimeout(p.timer);
        p.resolve(trimmed);
      }
      return;
    }

    this.log("rx", trimmed);

    if (this.pending && (trimmed.startsWith("OK ") || trimmed.startsWith("ERR "))) {
      const p = this.pending;
      this.pending = null;
      clearTimeout(p.timer);
      if (trimmed.startsWith("ERR ")) {
        const m = trimmed.match(/^ERR\s+0x([0-9A-Fa-f]{2})\s*(.*)$/);
        const code = m ? parseInt(m[1], 16) : 0;
        const reason = (m && APP_ERRORS[code]) || (m && m[2]) || trimmed;
        p.reject(new Error(reason));
      } else {
        p.resolve(trimmed);
      }
      return;
    }

    this.set({ message: trimmed });
  }

  async sendRaw(line: string): Promise<void> {
    if (!this.writer) throw new Error("Serial port is not open.");
    const cmd = line.trim();
    if (!cmd) return;
    await this.writer.write(new TextEncoder().encode(cmd + "\n"));
    this.log("tx", cmd);
  }

  private sendCommand(cmd: string, timeoutMs = 2500): Promise<string> {
    const run = async (): Promise<string> => {
      if (!this.writer) throw new Error("Serial port is not open.");
      const expectStatus = /^(STATUS|\?)$/i.test(cmd.trim());
      return new Promise<string>((resolve, reject) => {
        const timer = setTimeout(() => {
          if (this.pending) {
            this.pending = null;
            reject(new Error(`Teensy bench timed out waiting for response to: ${cmd}`));
          }
        }, timeoutMs);
        this.pending = { expectStatus, resolve, reject, timer };
        this.sendRaw(cmd).catch((err) => {
          if (this.pending) {
            clearTimeout(this.pending.timer);
            this.pending = null;
          }
          reject(err);
        });
      });
    };
    const next = this.cmdChain.then(run, run);
    this.cmdChain = next.catch(() => {});
    return next;
  }

  async setSafeMute(mute: boolean): Promise<void> {
    await this.sendCommand(mute ? "MUTE" : "ARM");
    await this.sendCommand("STATUS");
  }

  async arm(): Promise<void> {
    await this.sendCommand("ARM");
    await this.sendCommand("STATUS");
  }

  async setPreset(preset: number): Promise<void> {
    const p = Math.max(0, Math.min(3, Math.round(preset)));
    await this.sendCommand(`PROG ${p}`);
    await this.sendCommand("STATUS");
  }

  async setVolumeTrim(side: EarSide | "both", db: number): Promise<void> {
    const target = side === "both" ? "BOTH" : side === "left" ? "L" : "R";
    await this.sendCommand(`VOL ${target} ${db.toFixed(1)}`);
    await this.sendCommand("STATUS");
  }

  async setToneTilt(bass: number, speech: number, treble: number): Promise<void> {
    await this.sendCommand(`TONE ${bass.toFixed(1)} ${speech.toFixed(1)} ${treble.toFixed(1)}`);
  }

  async setLinked(linked: boolean): Promise<void> {
    this.set({ linked });
  }

  async setRecording(on: boolean, source: RawStreamSourceCode = RawStreamSource.Diag3Ch): Promise<void> {
    const srcName = RAW_STREAM_SOURCE_SERIAL[source] ?? "diag_3ch";
    await this.sendCommand(on ? `LOG ${srcName}` : "STOP");
    await this.sendCommand("STATUS");
  }

  async setStreamBlend(blend: StreamBlendWire): Promise<StreamBlendWire> {
    const cmd = `BLEND ${Math.round(blend.mode)} ${Math.round(blend.blendPct)} ${blend.autoDuck ? 1 : 0} ${Math.round(blend.duckDb)} ${Math.round(blend.releaseMs)} ${Math.round(blend.attackMs)} ${Math.round(blend.ruleCalls)} ${Math.round(blend.ruleMedia)} ${Math.round(blend.ruleNotifications)}`;
    await this.sendCommand(cmd);
    this.set({ blend: { ...blend } });
    await this.sendCommand("STATUS").catch(() => {});
    return this.telemetry.blend ?? blend;
  }

  async setComfort(comfort: ComfortWire): Promise<ComfortWire> {
    const cmd = `COMFORT ${comfort.windMode ? 1 : 0} ${comfort.ownVoice ? 1 : 0} ${Math.round(comfort.maskerMode)} ${Math.round(comfort.maskerLevel)} ${Math.round(comfort.tapDouble)} ${Math.round(comfort.tapTriple)}`;
    await this.sendCommand(cmd);
    this.set({ comfort: { ...comfort } });
    await this.sendCommand("STATUS").catch(() => {});
    return this.telemetry.comfort ?? comfort;
  }

  async setCalibration(offsetDb: number): Promise<void> {
    await this.sendCommand(`CAL_SET ${offsetDb.toFixed(1)}`);
    await this.sendCommand("STATUS");
  }

  async clearCalibration(): Promise<void> {
    await this.sendCommand("CAL_CLEAR");
    await this.sendCommand("STATUS");
  }

  async setMpo(side: EarSide, ceilingDbSpl: number, confirmed: boolean): Promise<MpoRead> {
    const check = checkMpo(ceilingDbSpl);
    if (!check.ok) throw new Error(check.reason);

    let resp = await this.sendCommand(`MPO_REQ ${side} ${ceilingDbSpl.toFixed(1)}`);
    let confirmToken = 0;

    if (resp.startsWith("OK MPO_PENDING")) {
      const f = parseKeyValues(resp);
      const tokenHex = f.token ?? "";
      if (!confirmed) {
        throw new Error("Two-step confirmation required to raise MPO ceiling.");
      }
      if (!tokenHex) {
        throw new Error("Teensy bench did not return a confirmation token.");
      }
      confirmToken = parseInt(tokenHex, 16) || 0;
      resp = await this.sendCommand(`MPO_CONFIRM ${tokenHex}`);
    }

    const f = parseKeyValues(resp);
    const applied = parseFloat(side === "left" ? f.mpoL ?? "" : f.mpoR ?? "");
    const appliedVal = Number.isFinite(applied) ? applied : ceilingDbSpl;
    await this.sendCommand("STATUS").catch(() => {});

    const read: MpoRead = {
      ceilingRequestedDbSpl: ceilingDbSpl,
      ceilingAppliedDbSpl: appliedVal,
      couplerOffsetDb: this.lastStatus?.couplerOffsetDb ?? 0,
      calibrationValid: this.lastStatus?.calibrationValid ?? false,
      lastWriteRejected: false,
      confirmToken,
    };
    this.set({ mpo: { ...this.telemetry.mpo, [side]: read } });
    return read;
  }

  async pushFitting(side: EarSide, table: FittingTableWire, _persist: boolean): Promise<FittingTableWire> {
    const stagedBytes = encodeFittingTable({
      ...table,
      ear: side,
      operation: FittingOp.Stage,
    });
    const hex = toHex(stagedBytes, "");
    await this.sendCommand(`FIT_STAGE ${hex}`);
    await this.sendCommand(`FIT_COMMIT ${side} ${table.tableId}`);
    const readResp = await this.sendCommand(`FIT_READ ${side}`);
    const f = parseKeyValues(readResp);
    if (!f.hex) throw new Error("Teensy bench FIT_READ response missing hex payload.");
    const readback = decodeFittingTable(fromHex(f.hex));
    return readback;
  }

  getTelemetry(): Telemetry {
    return this.telemetry;
  }
  subscribe(l: (t: Telemetry) => void): () => void {
    this.listeners.add(l);
    l(this.telemetry);
    return () => this.listeners.delete(l);
  }
  onLog(l: (e: LogEntry) => void): () => void {
    this.logListeners.add(l);
    return () => this.logListeners.delete(l);
  }
  private log(direction: LogEntry["direction"], text: string) {
    this.logListeners.forEach((l) => l({ at: Date.now(), direction, text }));
  }
  private set(patch: Partial<Telemetry>) {
    this.telemetry = { ...this.telemetry, ...patch };
    this.emit();
  }
  private emit() {
    this.listeners.forEach((l) => l(this.telemetry));
  }
}
