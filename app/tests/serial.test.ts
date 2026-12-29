import { describe, expect, it } from "vitest";
import {
  parseSerialStatus,
  parseTeensyStatus,
  SerialTransport,
  type SerialPortLike,
} from "../src/transport/serial";
import {
  decodeFittingTable,
  encodeFittingTable,
  DEFAULT_COMFORT,
  DEFAULT_STREAM_BLEND,
  FittingOp,
  RawStreamSource,
  type FittingTableWire,
} from "../src/protocol/gatt";
import { toHex } from "../src/protocol/crc16";

/** Minimal in-memory mock Teensy 4.1 speaking the upgraded Web Serial protocol. */
function createMockTeensyPort() {
  const state = {
    armed: false,
    muted: true,
    cal: false,
    calOff: 0,
    prog: 0,
    beam: "omni",
    fb: 1,
    volL: 0,
    volR: 0,
    mpoL: 100.0,
    mpoR: 100.0,
    log: "off",
    gen: 1,
    pendingToken: "",
    pendingTarget: "left" as "left" | "right" | "both",
    pendingMpo: 100.0,
    staged: {} as Record<string, FittingTableWire>,
    active: {} as Record<string, FittingTableWire>,
  };

  let controller!: ReadableStreamDefaultController<Uint8Array>;
  const encoder = new TextEncoder();
  const decoder = new TextDecoder();
  let rxBuf = "";
  const txLog: string[] = [];

  const emit = (line: string) => {
    controller.enqueue(encoder.encode(line + "\n"));
  };

  const statusLine = () =>
    `STATUS armed=${state.armed ? 1 : 0} mute=${state.muted ? 1 : 0} cal=${state.cal ? 1 : 0} ` +
    `cal_off=${state.calOff.toFixed(1)} prog=${state.prog} beam=${state.beam} fb=${state.fb} ` +
    `volL=${state.volL.toFixed(1)} volR=${state.volR.toFixed(1)} ` +
    `mpoL=${state.mpoL.toFixed(1)} mpoR=${state.mpoR.toFixed(1)} ` +
    `rmsL=62.5 rmsR=61.0 peakL=0.120 peakR=0.115 ceilL=0.126 ceilR=0.126 ` +
    `clip=0 log=${state.log} cpu=3.8 mem=14 underruns=0 gen=${state.gen}`;

  const handleCmd = (raw: string) => {
    const line = raw.trim();
    if (!line) return;
    txLog.push(line);
    const parts = line.split(/\s+/);
    const cmd = parts[0].toUpperCase();

    if (cmd === "STATUS" || cmd === "?") {
      emit(statusLine());
      return;
    }
    if (cmd === "CAL_SET") {
      state.cal = true;
      state.calOff = parseFloat(parts[1] ?? "0");
      state.gen++;
      emit(`OK CAL_SET cal=1 offset=${state.calOff.toFixed(1)}`);
      return;
    }
    if (cmd === "CAL_CLEAR") {
      state.cal = false;
      state.armed = false;
      state.muted = true;
      state.gen++;
      emit("OK CAL_CLEAR cal=0 armed=0 mute=1");
      return;
    }
    if (cmd === "ARM") {
      if (!state.cal) {
        emit("ERR 0x83 calibration_required");
        return;
      }
      state.armed = true;
      state.muted = false;
      state.gen++;
      emit("OK ARM armed=1 mute=0");
      return;
    }
    if (cmd === "MUTE") {
      state.armed = false;
      state.muted = true;
      state.gen++;
      emit("OK MUTE armed=0 mute=1");
      return;
    }
    if (cmd === "PROG") {
      state.prog = parseInt(parts[1], 10);
      state.beam = state.prog === 1 || state.prog === 3 ? "cardioid" : "omni";
      state.fb = state.prog === 2 ? 0 : 1;
      state.gen++;
      emit(`OK PROG prog=${state.prog} beam=${state.beam} fb=${state.fb}`);
      return;
    }
    if (cmd === "VOL") {
      const target = parts[1].toUpperCase();
      const db = parseFloat(parts[2]);
      if (target === "L" || target === "BOTH") state.volL = db;
      if (target === "R" || target === "BOTH") state.volR = db;
      state.gen++;
      emit(`OK VOL volL=${state.volL.toFixed(1)} volR=${state.volR.toFixed(1)}`);
      return;
    }
    if (cmd === "TONE") {
      emit(`OK TONE bass=${parts[1]} speech=${parts[2]} treble=${parts[3]}`);
      return;
    }
    if (cmd === "MPO_REQ") {
      const side = parts[1].toLowerCase() as "left" | "right" | "both";
      const req = parseFloat(parts[2]);
      if (req > 110.0) {
        emit("ERR 0x80 mpo_above_110");
        return;
      }
      const cur = side === "right" ? state.mpoR : state.mpoL;
      if (req > cur) {
        state.pendingToken = "7B3E";
        state.pendingTarget = side;
        state.pendingMpo = req;
        emit(`OK MPO_PENDING ear=${side} req=${req.toFixed(1)} token=7B3E`);
        return;
      }
      if (side === "left" || side === "both") state.mpoL = req;
      if (side === "right" || side === "both") state.mpoR = req;
      state.gen++;
      emit(`OK MPO_APPLIED ear=${side} mpoL=${state.mpoL.toFixed(1)} mpoR=${state.mpoR.toFixed(1)} token=0000`);
      return;
    }
    if (cmd === "MPO_CONFIRM") {
      if (parts[1].toUpperCase() !== state.pendingToken) {
        emit("ERR 0x82 bad_confirm_token");
        return;
      }
      if (state.pendingTarget === "left" || state.pendingTarget === "both") state.mpoL = state.pendingMpo;
      if (state.pendingTarget === "right" || state.pendingTarget === "both") state.mpoR = state.pendingMpo;
      const tok = state.pendingToken;
      state.pendingToken = "";
      state.gen++;
      emit(`OK MPO_APPLIED ear=${state.pendingTarget} mpoL=${state.mpoL.toFixed(1)} mpoR=${state.mpoR.toFixed(1)} token=${tok}`);
      return;
    }
    if (cmd === "FIT_STAGE") {
      const hex = parts[1];
      const bytes = new Uint8Array(hex.length / 2);
      for (let i = 0; i < bytes.length; i++) bytes[i] = parseInt(hex.slice(i * 2, i * 2 + 2), 16);
      const table = decodeFittingTable(bytes);
      state.staged[table.ear] = table;
      emit(`OK FIT_STAGE ear=${table.ear} table_id=${table.tableId}`);
      return;
    }
    if (cmd === "FIT_COMMIT") {
      const side = parts[1];
      const tid = parseInt(parts[2], 10);
      const staged = state.staged[side];
      if (!staged || staged.tableId !== tid) {
        emit("ERR 0x86 nothing_staged");
        return;
      }
      state.active[side] = staged;
      delete state.staged[side];
      state.gen++;
      emit(`OK FIT_COMMIT ear=${side} table_id=${tid}`);
      return;
    }
    if (cmd === "FIT_READ") {
      const side = parts[1] as "left" | "right";
      const table = state.active[side];
      if (!table) {
        emit("ERR 0x86 nothing_staged");
        return;
      }
      const pkt = encodeFittingTable({ ...table, operation: FittingOp.Read });
      emit(`OK FIT_READ ear=${side} hex=${toHex(pkt, "")}`);
      return;
    }
    if (cmd === "BLEND") {
      emit(`OK BLEND mode=${parts[1]} pct=${parts[2]} duck=${parts[3]} duck_db=${parts[4]} rel=${parts[5]} att=${parts[6]} rc=${parts[7]} rm=${parts[8]} rn=${parts[9]}`);
      return;
    }
    if (cmd === "COMFORT") {
      emit(`OK COMFORT wind=${parts[1]} ov=${parts[2]} mask=${parts[3]} mlev=${parts[4]} td=${parts[5] ?? 1} tt=${parts[6] ?? 1}`);
      return;
    }
    if (cmd === "LOG") {
      const src = parts[1] ?? "diag_3ch";
      state.log = src === "post_mpo" ? "MPO_001.WAV" : "DIAG_001.WAV";
      emit(`OK LOG log=on src=${src} ch=${src === "diag_3ch" ? 3 : 1}`);
      return;
    }
    if (cmd === "STOP") {
      state.log = "off";
      emit("OK STOP log=off");
      return;
    }
    emit("ERR 0x85 unknown_command");
  };

  const readable = new ReadableStream<Uint8Array>({
    start(c) {
      controller = c;
    },
  });

  const writable = new WritableStream<Uint8Array>({
    write(chunk) {
      rxBuf += decoder.decode(chunk, { stream: true });
      let idx: number;
      while ((idx = rxBuf.indexOf("\n")) >= 0) {
        const line = rxBuf.slice(0, idx).replace(/\r$/, "");
        rxBuf = rxBuf.slice(idx + 1);
        handleCmd(line);
      }
    },
  });

  const port: SerialPortLike = {
    async open() {},
    async close() {
      try {
        controller.close();
      } catch {}
    },
    readable,
    writable,
  };

  return { port, state, txLog };
}

function makeSampleFitting(ear: "left" | "right", tableId: number): FittingTableWire {
  return {
    operation: FittingOp.Stage,
    ear,
    tableId,
    expansionThresholdDbSpl: 40.0,
    bands: [
      { gainSoftDb: 2, gainConvDb: 1, gainLoudDb: 0, kneepointDbSpl: 50, compressionRatio: 1.1, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 100 },
      { gainSoftDb: 4, gainConvDb: 2.5, gainLoudDb: 1, kneepointDbSpl: 50, compressionRatio: 1.2, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 100 },
      { gainSoftDb: 8, gainConvDb: 5, gainLoudDb: 2, kneepointDbSpl: 50, compressionRatio: 1.3, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 100 },
      { gainSoftDb: 16.5, gainConvDb: 11.25, gainLoudDb: 6, kneepointDbSpl: 50, compressionRatio: 1.6, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 104 },
      { gainSoftDb: 18, gainConvDb: 13, gainLoudDb: 8, kneepointDbSpl: 50, compressionRatio: 1.8, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 104 },
      { gainSoftDb: 22, gainConvDb: 16, gainLoudDb: 10, kneepointDbSpl: 50, compressionRatio: 2.0, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 104 },
      { gainSoftDb: 24, gainConvDb: 17.5, gainLoudDb: 11, kneepointDbSpl: 50, compressionRatio: 2.1, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 104 },
      { gainSoftDb: 22, gainConvDb: 16, gainLoudDb: 10, kneepointDbSpl: 50, compressionRatio: 2.0, attackMs: 5, releaseMs: 80, bandMpoDbSpl: 104 },
    ],
  };
}

describe("Web Serial status parsing", () => {
  it("parses the full Teensy 4.1 STATUS line", () => {
    const line =
      "STATUS armed=1 mute=0 cal=1 cal_off=-1.5 prog=1 beam=cardioid fb=1 " +
      "volL=2.5 volR=-1.0 mpoL=104.0 mpoR=100.0 rmsL=64.2 rmsR=62.8 " +
      "peakL=0.145 peakR=0.130 ceilL=0.199 ceilR=0.126 clip=3 log=RAW_001.WAV " +
      "cpu=4.1 mem=16 underruns=0 gen=27";
    const parsed = parseSerialStatus(line);
    expect(parsed).not.toBeNull();
    expect(parsed!.armed).toBe(true);
    expect(parsed!.calibrationValid).toBe(true);
    expect(parsed!.couplerOffsetDb).toBe(-1.5);
    expect(parsed!.program).toBe(1);
    expect(parsed!.beamformerCardioid).toBe(true);
    expect(parsed!.volL).toBe(2.5);
    expect(parsed!.mpoL).toBe(104.0);
    expect(parsed!.bench.cpuPct).toBe(4.1);
    expect(parsed!.bench.logging).toBe("RAW_001.WAV");
    expect(parsed!.bench.clipCount).toBe(3);
  });

  it("keeps backwards compatibility with legacy out=armed lines", () => {
    const legacy = parseTeensyStatus("out=armed peakL=0.12 peakR=0.11 ceil=0.25 log=off cpu=2.4% mem=10");
    expect(legacy).not.toBeNull();
    expect(legacy!.outputArmed).toBe(true);
    expect(legacy!.cpuPct).toBe(2.4);
  });
});

describe("SerialTransport full live controls", () => {
  it("advertises all live capabilities unlocked", () => {
    const t = new SerialTransport();
    expect(t.capabilities.fitting).toBe(true);
    expect(t.capabilities.presets).toBe(true);
    expect(t.capabilities.volume).toBe(true);
    expect(t.capabilities.recording).toBe(true);
  });

  it("enforces calibration gate, arms/mutes, switches programs, volume, tone, and recording", async () => {
    const { port } = createMockTeensyPort();
    const transport = new SerialTransport();
    await transport.connect(port);

    // ARM refused before IEC 711 calibration
    await expect(transport.arm()).rejects.toThrow(/calibration/i);

    // Confirm calibration -> ARM succeeds
    await transport.setCalibration(-1.0);
    expect(transport.getTelemetry().ears.left?.status.flags.calibrationValid).toBe(true);
    await transport.arm();
    expect(transport.getTelemetry().bench?.outputArmed).toBe(true);

    // Program 1 (Restaurant -> Cardioid)
    await transport.setPreset(1);
    expect(transport.getTelemetry().ears.left?.status.activePreset).toBe(1);
    expect(transport.getTelemetry().ears.left?.status.flags.beamformerCardioid).toBe(true);

    // Volume & tone
    await transport.setVolumeTrim("left", 3.5);
    expect(transport.getTelemetry().ears.left?.status.volumeTrimDb).toBe(3.5);
    await transport.setToneTilt(1.5, 0.0, 2.5);

    // Recording
    await transport.setRecording(true);
    expect(transport.getTelemetry().bench?.logging).toBe("DIAG_001.WAV");
    await transport.setRecording(false);
    expect(transport.getTelemetry().bench?.logging).toBe("off");

    // SafeMute
    await transport.setSafeMute(true);
    expect(transport.getTelemetry().bench?.outputArmed).toBe(false);

    await transport.disconnect();
  });

  it("performs two-step MPO raise, immediate MPO lower, and rejects > 110 dB SPL", async () => {
    const { port } = createMockTeensyPort();
    const transport = new SerialTransport();
    await transport.connect(port);

    await expect(transport.setMpo("left", 112.0, true)).rejects.toThrow(/110/);
    await expect(transport.setMpo("left", 106.0, false)).rejects.toThrow(/confirmation/i);

    const raised = await transport.setMpo("left", 106.0, true);
    expect(raised.ceilingAppliedDbSpl).toBe(106.0);
    expect(raised.confirmToken).toBe(0x7b3e);

    const lowered = await transport.setMpo("left", 96.0, false);
    expect(lowered.ceilingAppliedDbSpl).toBe(96.0);
    expect(lowered.confirmToken).toBe(0);

    await transport.disconnect();
  });

  it("stages, commits, and reads back a 138-byte CRC-16 8-band WDRC fitting table", async () => {
    const { port } = createMockTeensyPort();
    const transport = new SerialTransport();
    await transport.connect(port);

    const table = makeSampleFitting("right", 77);
    const readback = await transport.pushFitting("right", table, false);
    expect(readback.ear).toBe("right");
    expect(readback.tableId).toBe(77);
    expect(readback.bands).toHaveLength(8);
    expect(readback.bands[3].gainSoftDb).toBe(16.5);
    expect(readback.bands[3].gainConvDb).toBe(11.25);
    expect(readback.bands[3].bandMpoDbSpl).toBe(104);

    await transport.disconnect();
  });

  it("sends BLEND, COMFORT, and source-selectable LOG commands to Teensy bench", async () => {
    const { port, txLog } = createMockTeensyPort();
    const transport = new SerialTransport();
    await transport.connect(port);

    await transport.setStreamBlend({
      ...DEFAULT_STREAM_BLEND,
      mode: 1,
      blendPct: 60,
      autoDuck: true,
      duckDb: 6,
      releaseMs: 225,
      attackMs: 50,
      ruleCalls: 0,
      ruleMedia: 0,
      ruleNotifications: 4,
    });
    expect(txLog).toContain("BLEND 1 60 1 6 225 50 0 0 4");

    await transport.setComfort({
      ...DEFAULT_COMFORT,
      windMode: true,
      ownVoice: true,
      maskerMode: 1,
      maskerLevel: 30,
      tapDouble: 1,
      tapTriple: 2,
    });
    expect(txLog).toContain("COMFORT 1 1 1 30 1 2");

    await transport.setRecording(true, RawStreamSource.Diag3Ch);
    expect(txLog).toContain("LOG diag_3ch");
    await transport.setRecording(false);
    expect(txLog).toContain("STOP");

    await transport.disconnect();
  });
});
