/**
 * Solisona Control Service codec, docs/ble-gatt-spec.md section 3.
 * All multi-byte integers are little-endian. All CRC fields are CRC-16/CCITT-FALSE.
 */
import { appendCrc, assertCrc } from "./crc16";

export const SOLISONA_UUID_BASE = "557397ea-XXXX-463c-8dcf-d3ef99a1577e";

export function solisonaUuid(id: number): string {
  return "557397ea-" + id.toString(16).padStart(4, "0") + "-463c-8dcf-d3ef99a1577e";
}

export const UUID = {
  service: solisonaUuid(0x0000),
  status: solisonaUuid(0x0001),
  control: solisonaUuid(0x0002),
  mpo: solisonaUuid(0x0003),
  fitting: solisonaUuid(0x0004),
  sync: solisonaUuid(0x0005),
  rawStream: solisonaUuid(0x0006),
} as const;

export const PROTOCOL_VERSION = 1;
export const BAND_COUNT = 8;
export const FITTING_PACKET_BYTES = 138;
export const STATUS_PACKET_BYTES = 20;

export type EarSide = "left" | "right";
export const EAR_CODE: Record<EarSide, number> = { left: 1, right: 2 };

export class PacketError extends Error {
  constructor(message: string) {
    super(message);
    this.name = "PacketError";
  }
}

function expectLength(value: Uint8Array, length: number, what: string): DataView {
  if (value.length !== length) {
    throw new PacketError(`${what}: expected ${length} bytes, got ${value.length}`);
  }
  assertCrc(value);
  return new DataView(value.buffer, value.byteOffset, value.byteLength);
}

// ---------------------------------------------------------------------------
// 0x0001 Device Status & Telemetry (20 bytes)
// ---------------------------------------------------------------------------

export const OUTPUT_STATES = [
  "boot muted",
  "armed",
  "SafeMute (user)",
  "SafeMute (fault)",
  "SafeMute (low battery)",
  "muted for OTA",
] as const;

export const SLED_TYPES = [
  "unknown",
  "zinc-air Size 13",
  "zinc-air Size 675",
  "Li-ion",
  "no sled / bench supply",
] as const;

export const PRESET_NAMES = ["Quiet", "Restaurant", "Music", "Calls/Stream"] as const;

export interface DeviceStatus {
  protocolVersion: number;
  earSide: number;
  outputState: number;
  activePreset: number;
  flags: {
    rawRecording: boolean;
    beamformerCardioid: boolean;
    feedbackSuppressor: boolean;
    calibrationValid: boolean;
    peerInSync: boolean;
    leAudioStream: boolean;
    fittingLoaded: boolean;
  };
  sledType: number;
  battMv: number;
  batteryPct: number | null;
  runtimeMin: number | null;
  dspFaultFlags: number;
  mpoAppliedDbSpl: number;
  volumeTrimDb: number;
  syncSeq: number;
}

export function encodeStatus(s: DeviceStatus): Uint8Array {
  const b = new Uint8Array(18);
  const v = new DataView(b.buffer);
  b[0] = s.protocolVersion;
  b[1] = s.earSide;
  b[2] = s.outputState;
  b[3] = s.activePreset;
  const f = s.flags;
  b[4] =
    (f.rawRecording ? 1 : 0) |
    (f.beamformerCardioid ? 2 : 0) |
    (f.feedbackSuppressor ? 4 : 0) |
    (f.calibrationValid ? 8 : 0) |
    (f.peerInSync ? 16 : 0) |
    (f.leAudioStream ? 32 : 0) |
    (f.fittingLoaded ? 64 : 0);
  b[5] = s.sledType;
  v.setUint16(6, Math.round(s.battMv), true);
  b[8] = s.batteryPct === null ? 255 : Math.max(0, Math.min(100, Math.round(s.batteryPct)));
  v.setUint16(9, s.runtimeMin === null ? 0xffff : Math.round(s.runtimeMin), true);
  v.setUint16(11, s.dspFaultFlags, true);
  v.setUint16(13, Math.round(s.mpoAppliedDbSpl * 10), true);
  v.setInt8(15, Math.round(s.volumeTrimDb));
  v.setUint16(16, s.syncSeq & 0xffff, true);
  return appendCrc(b);
}

export function decodeStatus(value: Uint8Array): DeviceStatus {
  const v = expectLength(value, STATUS_PACKET_BYTES, "0x0001 status");
  const flags = v.getUint8(4);
  const pct = v.getUint8(8);
  const runtime = v.getUint16(9, true);
  return {
    protocolVersion: v.getUint8(0),
    earSide: v.getUint8(1),
    outputState: v.getUint8(2),
    activePreset: v.getUint8(3),
    flags: {
      rawRecording: (flags & 1) !== 0,
      beamformerCardioid: (flags & 2) !== 0,
      feedbackSuppressor: (flags & 4) !== 0,
      calibrationValid: (flags & 8) !== 0,
      peerInSync: (flags & 16) !== 0,
      leAudioStream: (flags & 32) !== 0,
      fittingLoaded: (flags & 64) !== 0,
    },
    sledType: v.getUint8(5),
    battMv: v.getUint16(6, true),
    batteryPct: pct === 255 ? null : pct,
    runtimeMin: runtime === 0xffff ? null : runtime,
    dspFaultFlags: v.getUint16(11, true),
    mpoAppliedDbSpl: v.getUint16(13, true) / 10,
    volumeTrimDb: v.getInt8(15),
    syncSeq: v.getUint16(16, true),
  };
}

// ---------------------------------------------------------------------------
// 0x0002 Control & Mode Command (6 bytes, no CRC in the spec)
// ---------------------------------------------------------------------------

export const Opcode = {
  SafeMute: 0x01,
  Arm: 0x02,
  Disarm: 0x03,
  SetPreset: 0x04,
  Beamformer: 0x05,
  FeedbackSuppressor: 0x06,
  BtBlend: 0x07,
  VolumeTrim: 0x08,
  ToneTilt: 0x09,
} as const;

export function encodeControl(opcode: number, arg0 = 0, arg1 = 0, arg2 = 0, txn = 0): Uint8Array {
  const b = new Uint8Array(6);
  const v = new DataView(b.buffer);
  b[0] = opcode & 0xff;
  v.setUint8(1, arg0 & 0xff);
  v.setInt8(2, arg1);
  v.setInt8(3, arg2);
  b[4] = txn & 0xff;
  b[5] = 0;
  return b;
}

export function decodeControl(value: Uint8Array) {
  if (value.length !== 6) throw new PacketError(`0x0002 command: expected 6 bytes, got ${value.length}`);
  const v = new DataView(value.buffer, value.byteOffset, value.byteLength);
  return { opcode: v.getUint8(0), arg0: v.getUint8(1), arg1: v.getInt8(2), arg2: v.getInt8(3), txn: v.getUint8(4) };
}

// ---------------------------------------------------------------------------
// 0x0003 MPO Safety Ceiling
// ---------------------------------------------------------------------------

export interface MpoWrite {
  ceilingDbSpl: number;
  couplerOffsetDb: number;
  confirmToken: number;
  userConfirmedIncrease: boolean;
  storeCouplerOffset: boolean;
}

export function encodeMpoWrite(w: MpoWrite): Uint8Array {
  const b = new Uint8Array(8);
  const v = new DataView(b.buffer);
  b[0] = PROTOCOL_VERSION;
  v.setUint16(1, Math.round(w.ceilingDbSpl * 10), true);
  v.setInt16(3, Math.round(w.couplerOffsetDb * 10), true);
  v.setUint16(5, w.confirmToken & 0xffff, true);
  b[7] = (w.userConfirmedIncrease ? 1 : 0) | (w.storeCouplerOffset ? 2 : 0);
  return appendCrc(b);
}

export function decodeMpoWrite(value: Uint8Array): MpoWrite {
  const v = expectLength(value, 10, "0x0003 write");
  const flags = v.getUint8(7);
  return {
    ceilingDbSpl: v.getUint16(1, true) / 10,
    couplerOffsetDb: v.getInt16(3, true) / 10,
    confirmToken: v.getUint16(5, true),
    userConfirmedIncrease: (flags & 1) !== 0,
    storeCouplerOffset: (flags & 2) !== 0,
  };
}

export interface MpoRead {
  ceilingRequestedDbSpl: number;
  ceilingAppliedDbSpl: number;
  couplerOffsetDb: number;
  calibrationValid: boolean;
  lastWriteRejected: boolean;
  confirmToken: number;
}

export function encodeMpoRead(r: MpoRead): Uint8Array {
  const b = new Uint8Array(10);
  const v = new DataView(b.buffer);
  b[0] = PROTOCOL_VERSION;
  v.setUint16(1, Math.round(r.ceilingRequestedDbSpl * 10), true);
  v.setUint16(3, Math.round(r.ceilingAppliedDbSpl * 10), true);
  v.setInt16(5, Math.round(r.couplerOffsetDb * 10), true);
  b[7] = (r.calibrationValid ? 1 : 0) | (r.lastWriteRejected ? 2 : 0);
  v.setUint16(8, r.confirmToken & 0xffff, true);
  return appendCrc(b);
}

export function decodeMpoRead(value: Uint8Array): MpoRead {
  const v = expectLength(value, 12, "0x0003 read");
  const status = v.getUint8(7);
  return {
    ceilingRequestedDbSpl: v.getUint16(1, true) / 10,
    ceilingAppliedDbSpl: v.getUint16(3, true) / 10,
    couplerOffsetDb: v.getInt16(5, true) / 10,
    calibrationValid: (status & 1) !== 0,
    lastWriteRejected: (status & 2) !== 0,
    confirmToken: v.getUint16(8, true),
  };
}

// ---------------------------------------------------------------------------
// 0x0004 8-Band WDRC Fitting Table (138 bytes)
// ---------------------------------------------------------------------------

export const FittingOp = {
  Read: 0,
  Stage: 1,
  Commit: 2,
  CommitPersist: 3,
  Discard: 4,
} as const;

export interface FittingBandWire {
  gainSoftDb: number; // gain_50, 0.01 dB
  gainConvDb: number; // gain_65, 0.01 dB
  gainLoudDb: number; // gain_80, 0.01 dB
  kneepointDbSpl: number; // 0.1 dB SPL
  compressionRatio: number; // 0.01
  attackMs: number; // 0.1 ms
  releaseMs: number; // ms
  bandMpoDbSpl: number; // 0.1 dB SPL
}

export interface FittingTableWire {
  operation: number;
  ear: EarSide;
  tableId: number;
  bands: FittingBandWire[];
  expansionThresholdDbSpl: number;
}

export function encodeFittingTable(t: FittingTableWire): Uint8Array {
  if (t.bands.length !== BAND_COUNT) {
    throw new PacketError(`fitting table needs ${BAND_COUNT} bands, got ${t.bands.length}`);
  }
  const b = new Uint8Array(FITTING_PACKET_BYTES - 2);
  const v = new DataView(b.buffer);
  b[0] = PROTOCOL_VERSION;
  b[1] = t.operation & 0xff;
  b[2] = EAR_CODE[t.ear];
  b[3] = BAND_COUNT;
  v.setUint16(4, t.tableId & 0xffff, true);
  t.bands.forEach((band, i) => {
    const o = 6 + i * 16;
    v.setInt16(o + 0, Math.round(band.gainSoftDb * 100), true);
    v.setInt16(o + 2, Math.round(band.gainConvDb * 100), true);
    v.setInt16(o + 4, Math.round(band.gainLoudDb * 100), true);
    v.setUint16(o + 6, Math.round(band.kneepointDbSpl * 10), true);
    v.setUint16(o + 8, Math.round(band.compressionRatio * 100), true);
    v.setUint16(o + 10, Math.round(band.attackMs * 10), true);
    v.setUint16(o + 12, Math.round(band.releaseMs), true);
    v.setUint16(o + 14, Math.round(band.bandMpoDbSpl * 10), true);
  });
  v.setUint16(134, Math.round(t.expansionThresholdDbSpl * 10), true);
  const out = appendCrc(b);
  if (out.length !== FITTING_PACKET_BYTES) throw new PacketError("internal: fitting packet length");
  return out;
}

export function decodeFittingTable(value: Uint8Array): FittingTableWire {
  const v = expectLength(value, FITTING_PACKET_BYTES, "0x0004 fitting table");
  if (v.getUint8(0) !== PROTOCOL_VERSION) throw new PacketError(`unsupported fitting version ${v.getUint8(0)}`);
  if (v.getUint8(3) !== BAND_COUNT) throw new PacketError(`band_count must be 8, got ${v.getUint8(3)}`);
  const earCode = v.getUint8(2);
  if (earCode !== 1 && earCode !== 2) throw new PacketError(`ear must be 1 or 2, got ${earCode}`);
  const bands: FittingBandWire[] = [];
  for (let i = 0; i < BAND_COUNT; i++) {
    const o = 6 + i * 16;
    bands.push({
      gainSoftDb: v.getInt16(o + 0, true) / 100,
      gainConvDb: v.getInt16(o + 2, true) / 100,
      gainLoudDb: v.getInt16(o + 4, true) / 100,
      kneepointDbSpl: v.getUint16(o + 6, true) / 10,
      compressionRatio: v.getUint16(o + 8, true) / 100,
      attackMs: v.getUint16(o + 10, true) / 10,
      releaseMs: v.getUint16(o + 12, true),
      bandMpoDbSpl: v.getUint16(o + 14, true) / 10,
    });
  }
  return {
    operation: v.getUint8(1),
    ear: earCode === 1 ? "left" : "right",
    tableId: v.getUint16(4, true),
    bands,
    expansionThresholdDbSpl: v.getUint16(134, true) / 10,
  };
}

// ---------------------------------------------------------------------------
// 0x0005 Binaural Sync Peer State (12 bytes)
// ---------------------------------------------------------------------------

export interface SyncState {
  syncSeq: number;
  origin: number;
  preset: number;
  volumeTrimL: number;
  volumeTrimR: number;
  muteState: number;
  linkedVolume: boolean;
  ageMs: number;
}

export function encodeSync(s: SyncState): Uint8Array {
  const b = new Uint8Array(10);
  const v = new DataView(b.buffer);
  v.setUint16(0, s.syncSeq & 0xffff, true);
  b[2] = s.origin;
  b[3] = s.preset;
  v.setInt8(4, s.volumeTrimL);
  v.setInt8(5, s.volumeTrimR);
  b[6] = s.muteState;
  b[7] = s.linkedVolume ? 1 : 0;
  v.setUint16(8, Math.min(0xffff, Math.max(0, Math.round(s.ageMs))), true);
  return appendCrc(b);
}

export function decodeSync(value: Uint8Array): SyncState {
  const v = expectLength(value, 12, "0x0005 sync");
  return {
    syncSeq: v.getUint16(0, true),
    origin: v.getUint8(2),
    preset: v.getUint8(3),
    volumeTrimL: v.getInt8(4),
    volumeTrimR: v.getInt8(5),
    muteState: v.getUint8(6),
    linkedVolume: (v.getUint8(7) & 1) !== 0,
    ageMs: v.getUint16(8, true),
  };
}

// ---------------------------------------------------------------------------
// 0x0006 Raw Audio Stream Control (16 bytes)
// ---------------------------------------------------------------------------

export interface RawStreamState {
  command: number;
  state: number;
  codec: number;
  sampleRateHz: number;
  channels: number;
  source: number;
  lc3BitrateKbps: number;
  psm: number;
  droppedFrames: number;
}

export function encodeRawStream(s: RawStreamState): Uint8Array {
  const b = new Uint8Array(14);
  const v = new DataView(b.buffer);
  b[0] = PROTOCOL_VERSION;
  b[1] = s.command;
  b[2] = s.state;
  b[3] = s.codec;
  v.setUint16(4, s.sampleRateHz, true);
  b[6] = s.channels;
  b[7] = s.source;
  v.setUint16(8, s.lc3BitrateKbps, true);
  v.setUint16(10, s.psm, true);
  v.setUint16(12, Math.min(0xffff, s.droppedFrames), true);
  return appendCrc(b);
}

export function decodeRawStream(value: Uint8Array): RawStreamState {
  const v = expectLength(value, 16, "0x0006 raw stream");
  return {
    command: v.getUint8(1),
    state: v.getUint8(2),
    codec: v.getUint8(3),
    sampleRateHz: v.getUint16(4, true),
    channels: v.getUint8(6),
    source: v.getUint8(7),
    lc3BitrateKbps: v.getUint16(8, true),
    psm: v.getUint16(10, true),
    droppedFrames: v.getUint16(12, true),
  };
}

export const APP_ERRORS: Record<number, string> = {
  0x80: "MPO ceiling above 110.0 dB SPL",
  0x81: "CRC mismatch",
  0x82: "Confirmation token missing or wrong for a ceiling increase",
  0x83: "Arm refused: no valid coupler calibration, or fault active",
  0x84: "Value out of range",
  0x85: "Wrong ear, unsupported version, or bad length",
  0x86: "Nothing staged, or table_id does not match the staged table",
  0x87: "Busy (OTA in progress, or LE Audio stream prevents the request)",
};
