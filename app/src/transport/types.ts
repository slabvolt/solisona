import type { ComfortWire, DeviceStatus, EarSide, FittingTableWire, MpoRead, RawStreamSourceCode, RawStreamState, StreamBlendWire, SyncState } from "../protocol/gatt";

export type TransportKind = "demo" | "serial" | "bluetooth";

export type ConnectionState = "disconnected" | "connecting" | "connected" | "error";

export interface EarTelemetry {
  side: EarSide;
  status: DeviceStatus;
  /** Live output level estimate in dB SPL, for the meters. */
  levelDbSpl: number;
  /** Live input level estimate in dB SPL. */
  inputDbSpl: number;
}

export interface BenchTelemetry {
  outputArmed: boolean;
  peakL: number;
  peakR: number;
  ceilingFraction: number;
  logging: string;
  logSource?: RawStreamSourceCode;
  cpuPct: number;
  memMax: number;
  rmsLDbSpl?: number;
  rmsRDbSpl?: number;
  clipCount?: number;
  underruns?: number;
  generation?: number;
  rawLine: string;
}

export interface Telemetry {
  kind: TransportKind;
  connection: ConnectionState;
  ears: Partial<Record<EarSide, EarTelemetry>>;
  sync: SyncState | null;
  raw: Partial<Record<EarSide, RawStreamState>>;
  mpo: Partial<Record<EarSide, MpoRead>>;
  blend: StreamBlendWire | null;
  comfort: ComfortWire | null;
  bench: BenchTelemetry | null;
  /** Estimated processing latency in ms (simulated on the demo transport). */
  latencyMs: number | null;
  linked: boolean;
  message: string | null;
}

export interface LogEntry {
  at: number;
  direction: "tx" | "rx" | "info" | "error";
  text: string;
}

export interface TransportCapabilities {
  /** Can push 8-band fitting tables and MPO ceilings (GATT 0x0004 / 0x0003). */
  fitting: boolean;
  presets: boolean;
  volume: boolean;
  /** Raw recording control. */
  recording: boolean;
  label: string;
}

export interface Transport {
  readonly kind: TransportKind;
  readonly capabilities: TransportCapabilities;
  connect(): Promise<void>;
  disconnect(): Promise<void>;
  getTelemetry(): Telemetry;
  subscribe(listener: (t: Telemetry) => void): () => void;
  onLog(listener: (e: LogEntry) => void): () => void;

  setSafeMute(mute: boolean): Promise<void>;
  arm(): Promise<void>;
  setPreset(preset: number): Promise<void>;
  setVolumeTrim(side: EarSide | "both", db: number): Promise<void>;
  setToneTilt(bass: number, speech: number, treble: number): Promise<void>;
  setLinked(linked: boolean): Promise<void>;
  setRecording(on: boolean, source?: RawStreamSourceCode): Promise<void>;
  setStreamBlend(blend: StreamBlendWire): Promise<StreamBlendWire>;
  setComfort(comfort: ComfortWire): Promise<ComfortWire>;
  /** Write a user ceiling. Rejects values outside 60..110 dB SPL. Returns readback. */
  setMpo(side: EarSide, ceilingDbSpl: number, confirmed: boolean): Promise<MpoRead>;
  /** Stage, commit and read back a fitting table. Returns the readback. */
  pushFitting(side: EarSide, table: FittingTableWire, persist: boolean): Promise<FittingTableWire>;
  /** Send a raw line (serial bench only). */
  sendRaw?(line: string): Promise<void>;
  /** Confirm IEC 711 coupler calibration offset in dB (serial bench). */
  setCalibration?(offsetDb: number): Promise<void>;
  /** Clear calibration and force SafeMute (serial bench). */
  clearCalibration?(): Promise<void>;
  /** Demo only. */
  setDemoCalibration?(valid: boolean): void;
}

export function emptyTelemetry(kind: TransportKind): Telemetry {
  return {
    kind,
    connection: "disconnected",
    ears: {},
    sync: null,
    raw: {},
    mpo: {},
    blend: null,
    comfort: null,
    bench: null,
    latencyMs: null,
    linked: true,
    message: null,
  };
}
