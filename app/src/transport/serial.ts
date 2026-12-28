/**
 * Web Serial transport for the Stage 1 Teensy 4.1 bench (firmware/teensy-bench).
 * Line commands at 115200 baud: arm, mute, log, stop, ?
 * Status line once a second: out= peakL= peakR= ceil= log= cpu= mem=
 * The sketch has no battery, preset, fitting or MPO commands yet, so those
 * controls are reported as unsupported rather than invented.
 */
import type { EarSide, FittingTableWire, MpoRead } from "../protocol/gatt";
import { emptyTelemetry, type BenchTelemetry, type LogEntry, type Telemetry, type Transport } from "./types";

export const TEENSY_BAUD = 115200;

/** Parse one Teensy status line. Returns null for any other line. */
export function parseTeensyStatus(line: string): BenchTelemetry | null {
  const text = line.trim();
  if (!/^out=(armed|muted)\b/.test(text)) return null;
  const fields: Record<string, string> = {};
  for (const m of text.matchAll(/(\w+)=(\S+)/g)) fields[m[1]] = m[2];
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

interface SerialPortLike {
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

export class SerialTransport implements Transport {
  readonly kind = "serial" as const;
  readonly capabilities = { fitting: false, presets: false, volume: false, recording: true, label: "Teensy 4.1 bench (USB serial)" };

  private port: SerialPortLike | null = null;
  private reader: ReadableStreamDefaultReader<Uint8Array> | null = null;
  private writer: WritableStreamDefaultWriter<Uint8Array> | null = null;
  private telemetry: Telemetry = emptyTelemetry("serial");
  private listeners = new Set<(t: Telemetry) => void>();
  private logListeners = new Set<(e: LogEntry) => void>();
  private closed = false;

  async connect(): Promise<void> {
    if (!webSerialSupported()) throw new Error("Web Serial is not available in this browser. Use Chrome or Edge on desktop.");
    const serial = (navigator as unknown as { serial: SerialLike }).serial;
    this.set({ connection: "connecting", message: null });
    try {
      this.port = await serial.requestPort();
      await this.port.open({ baudRate: TEENSY_BAUD });
    } catch (e) {
      this.set({ connection: "error", message: (e as Error).message });
      throw e;
    }
    this.closed = false;
    if (this.port.writable) this.writer = this.port.writable.getWriter();
    this.set({ connection: "connected", message: "Teensy bench connected at 115200 baud." });
    this.log("info", "Serial port open at 115200 baud.");
    void this.readLoop();
  }

  async disconnect(): Promise<void> {
    this.closed = true;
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

  private handleLine(line: string) {
    if (!line.trim()) return;
    const status = parseTeensyStatus(line);
    if (status) {
      this.log("rx", status.rawLine);
      this.set({ bench: status });
    } else {
      this.log("rx", line);
      this.set({ message: line.trim() });
    }
  }

  async sendRaw(line: string): Promise<void> {
    if (!this.writer) throw new Error("Serial port is not open.");
    const cmd = line.trim();
    if (!cmd) return;
    await this.writer.write(new TextEncoder().encode(cmd + "\n"));
    this.log("tx", cmd);
  }

  async setSafeMute(mute: boolean): Promise<void> {
    await this.sendRaw(mute ? "mute" : "arm");
  }
  async arm(): Promise<void> {
    await this.sendRaw("arm");
  }
  async setPreset(): Promise<void> {
    throw new Error("The Teensy bench sketch has no preset command yet.");
  }
  async setVolumeTrim(): Promise<void> {
    throw new Error("The Teensy bench sketch has no volume command yet.");
  }
  async setToneTilt(): Promise<void> {
    throw new Error("The Teensy bench sketch has no tone command yet.");
  }
  async setLinked(): Promise<void> {}
  async setRecording(on: boolean): Promise<void> {
    await this.sendRaw(on ? "log" : "stop");
  }
  async setMpo(_side: EarSide, _ceiling: number): Promise<MpoRead> {
    throw new Error("The Teensy bench sketch has no MPO command yet. Its limiter ceiling is a fixed digital value.");
  }
  async pushFitting(_side: EarSide, _table: FittingTableWire): Promise<FittingTableWire> {
    throw new Error("The Teensy bench sketch cannot receive fitting tables yet. Export the profile JSON for sim/dsp instead.");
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
