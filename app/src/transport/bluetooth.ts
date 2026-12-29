/**
 * Web Bluetooth GATT transport for the Solisona Control Service
 * (docs/ble-gatt-spec.md section 3). One GATT connection per ear; connect the
 * left ear first, then optionally the right ear.
 *
 * Web Bluetooth cannot receive L2CAP channels, so raw recording is controlled
 * through 0x0006 but the PCM stream itself is not received here.
 */
import {
  channelsForRawSource,
  decodeComfort,
  decodeFittingTable,
  decodeMpoRead,
  decodeRawStream,
  decodeStatus,
  decodeStreamBlend,
  decodeSync,
  encodeComfortWrite,
  encodeControl,
  encodeFittingTable,
  encodeMpoWrite,
  encodeRawStream,
  encodeStreamBlendWrite,
  FittingOp,
  Opcode,
  RawStreamSource,
  UUID,
  type ComfortWire,
  type EarSide,
  type FittingTableWire,
  type MpoRead,
  type RawStreamSourceCode,
  type StreamBlendWire,
} from "../protocol/gatt";
import { toHex } from "../protocol/crc16";
import { checkMpo } from "../dsp/mpo";
import { DeviceError } from "./demo";
import { emptyTelemetry, type LogEntry, type Telemetry, type Transport } from "./types";

interface GattCharacteristicLike extends EventTarget {
  value?: DataView;
  readValue(): Promise<DataView>;
  writeValueWithResponse?(value: BufferSource): Promise<void>;
  writeValue(value: BufferSource): Promise<void>;
  startNotifications(): Promise<GattCharacteristicLike>;
  stopNotifications(): Promise<GattCharacteristicLike>;
}
interface GattServiceLike {
  getCharacteristic(uuid: string): Promise<GattCharacteristicLike>;
}
interface GattServerLike {
  connected: boolean;
  connect(): Promise<GattServerLike>;
  disconnect(): void;
  getPrimaryService(uuid: string): Promise<GattServiceLike>;
}
interface BluetoothDeviceLike extends EventTarget {
  name?: string;
  gatt?: GattServerLike;
}
interface BluetoothLike {
  requestDevice(options: { filters: { services: string[] }[]; optionalServices?: string[] }): Promise<BluetoothDeviceLike>;
}

export function webBluetoothSupported(): boolean {
  return typeof navigator !== "undefined" && "bluetooth" in navigator;
}

interface EarLink {
  side: EarSide;
  device: BluetoothDeviceLike;
  chars: Record<"status" | "control" | "mpo" | "fitting" | "sync" | "rawStream", GattCharacteristicLike> & {
    blend?: GattCharacteristicLike;
    comfort?: GattCharacteristicLike;
  };
}

const dv = (d: DataView) => new Uint8Array(d.buffer, d.byteOffset, d.byteLength);
const tag = (s: EarSide) => s[0].toUpperCase();

export class BluetoothTransport implements Transport {
  readonly kind = "bluetooth" as const;
  readonly capabilities = { fitting: true, presets: true, volume: true, recording: true, label: "Solisona ear (BLE GATT)" };

  private links: Partial<Record<EarSide, EarLink>> = {};
  private telemetry: Telemetry = emptyTelemetry("bluetooth");
  private listeners = new Set<(t: Telemetry) => void>();
  private logListeners = new Set<(e: LogEntry) => void>();
  private txn = 0;
  private linked = true;

  async connect(): Promise<void> {
    if (!webBluetoothSupported()) throw new Error("Web Bluetooth is not available in this browser. Use Chrome or Edge on desktop, or Chrome on Android.");
    this.set({ connection: "connecting", message: null });
    try {
      const link = await this.openEar();
      this.links[link.side] = link;
      this.set({ connection: "connected", message: "Connected to the " + link.side + " ear. Use Connect other ear to add the second." });
    } catch (e) {
      this.set({ connection: Object.keys(this.links).length ? "connected" : "error", message: (e as Error).message });
      throw e;
    }
  }

  /** Open a second picker for the other ear. */
  async connectOtherEar(): Promise<void> {
    const link = await this.openEar();
    this.links[link.side] = link;
    this.set({ connection: "connected", message: "Connected to the " + link.side + " ear." });
  }

  private async openEar(): Promise<EarLink> {
    const bt = (navigator as unknown as { bluetooth: BluetoothLike }).bluetooth;
    const device = await bt.requestDevice({ filters: [{ services: [UUID.service] }] });
    if (!device.gatt) throw new Error("The selected device has no GATT server.");
    const server = await device.gatt.connect();
    const service = await server.getPrimaryService(UUID.service);
    const chars = {
      status: await service.getCharacteristic(UUID.status),
      control: await service.getCharacteristic(UUID.control),
      mpo: await service.getCharacteristic(UUID.mpo),
      fitting: await service.getCharacteristic(UUID.fitting),
      sync: await service.getCharacteristic(UUID.sync),
      rawStream: await service.getCharacteristic(UUID.rawStream),
      blend: await service.getCharacteristic(UUID.blend).catch(() => undefined),
      comfort: await service.getCharacteristic(UUID.comfort).catch(() => undefined),
    };
    const status = decodeStatus(dv(await chars.status.readValue()));
    const side: EarSide = status.earSide === 2 ? "right" : "left";
    const link: EarLink = { side, device, chars };
    this.log("info", (device.name ?? "Solisona") + " connected as " + side + " ear.");
    this.applyStatus(side, status);

    const listen = async (ch: GattCharacteristicLike, handler: (bytes: Uint8Array) => void) => {
      ch.addEventListener("characteristicvaluechanged", (ev) => {
        const value = (ev.target as GattCharacteristicLike).value;
        if (!value) return;
        try {
          handler(dv(value));
        } catch (e) {
          this.log("error", tag(side) + " notify rejected: " + (e as Error).message);
        }
      });
      await ch.startNotifications();
    };
    await listen(chars.status, (b) => {
      this.log("rx", tag(side) + " 0x0001 notify " + toHex(b));
      this.applyStatus(side, decodeStatus(b));
    });
    await listen(chars.sync, (b) => {
      this.log("rx", tag(side) + " 0x0005 notify " + toHex(b));
      const sync = decodeSync(b);
      this.set({ sync, linked: sync.linkedVolume });
    });
    await listen(chars.rawStream, (b) => {
      this.log("rx", tag(side) + " 0x0006 notify " + toHex(b));
      this.set({ raw: { ...this.telemetry.raw, [side]: decodeRawStream(b) } });
    });
    if (chars.blend) {
      await listen(chars.blend, (b) => {
        this.log("rx", tag(side) + " 0x0007 notify " + toHex(b));
        this.set({ blend: decodeStreamBlend(b) });
      });
    }
    if (chars.comfort) {
      await listen(chars.comfort, (b) => {
        this.log("rx", tag(side) + " 0x0008 notify " + toHex(b));
        this.set({ comfort: decodeComfort(b) });
      });
    }

    device.addEventListener("gattserverdisconnected", () => {
      this.log("info", tag(side) + " ear disconnected.");
      delete this.links[side];
      const ears = { ...this.telemetry.ears };
      delete ears[side];
      this.set({ ears, connection: Object.keys(this.links).length ? "connected" : "disconnected" });
    });

    await this.readMpo(link);
    try {
      this.set({ raw: { ...this.telemetry.raw, [side]: decodeRawStream(dv(await chars.rawStream.readValue())) } });
      const sync = decodeSync(dv(await chars.sync.readValue()));
      this.set({ sync, linked: sync.linkedVolume });
    } catch (e) {
      this.log("error", "Initial read failed: " + (e as Error).message);
    }
    return link;
  }

  private applyStatus(side: EarSide, status: ReturnType<typeof decodeStatus>) {
    const prev = this.telemetry.ears[side];
    this.set({ ears: { ...this.telemetry.ears, [side]: { side, status, levelDbSpl: prev?.levelDbSpl ?? 0, inputDbSpl: prev?.inputDbSpl ?? 0 } } });
  }

  async disconnect(): Promise<void> {
    for (const link of Object.values(this.links)) {
      try {
        link?.device.gatt?.disconnect();
      } catch {}
    }
    this.links = {};
    this.telemetry = emptyTelemetry("bluetooth");
    this.emit();
  }

  private targets(side?: EarSide | "both"): EarLink[] {
    if (side && side !== "both" && this.links[side]) return [this.links[side]!];
    return Object.values(this.links).filter((l): l is EarLink => !!l);
  }

  private async write(link: EarLink, key: keyof EarLink["chars"], id: string, bytes: Uint8Array) {
    const ch = link.chars[key];
    if (!ch) throw new Error(`Characteristic ${id} not supported by this firmware.`);
    this.log("tx", tag(link.side) + " " + id + " <- " + toHex(bytes));
    const copy = new Uint8Array(bytes);
    if (ch.writeValueWithResponse) await ch.writeValueWithResponse(copy);
    else await ch.writeValue(copy);
  }

  private async command(opcode: number, arg0 = 0, arg1 = 0, arg2 = 0, side?: EarSide | "both") {
    const bytes = encodeControl(opcode, arg0, arg1, arg2, this.txn++ & 0xff);
    for (const link of this.targets(side)) await this.write(link, "control", "0x0002", bytes);
  }

  async setSafeMute(mute: boolean): Promise<void> {
    await this.command(Opcode.SafeMute, mute ? 1 : 0);
  }
  async arm(): Promise<void> {
    await this.command(Opcode.Arm);
  }
  async setPreset(preset: number): Promise<void> {
    await this.command(Opcode.SetPreset, preset);
  }
  async setVolumeTrim(side: EarSide | "both", db: number): Promise<void> {
    await this.command(Opcode.VolumeTrim, Math.round(db) & 0xff, 0, 0, this.linked ? "both" : side);
  }
  async setToneTilt(bass: number, speech: number, treble: number): Promise<void> {
    await this.command(Opcode.ToneTilt, bass & 0xff, speech, treble);
  }
  async setLinked(linked: boolean): Promise<void> {
    // Link state is owned by the ears' sync flags; the app remembers its preference.
    this.linked = linked;
    this.set({ linked });
  }
  async setRecording(on: boolean, source: RawStreamSourceCode = RawStreamSource.Diag3Ch): Promise<void> {
    const bytes = encodeRawStream({ command: on ? 1 : 0, state: 0, codec: 0, sampleRateHz: 16000, channels: channelsForRawSource(source), source, lc3BitrateKbps: 0, psm: 0, droppedFrames: 0 });
    for (const link of this.targets()) {
      await this.write(link, "rawStream", "0x0006", bytes);
      this.set({ raw: { ...this.telemetry.raw, [link.side]: decodeRawStream(dv(await link.chars.rawStream.readValue())) } });
    }
  }

  async setStreamBlend(blend: StreamBlendWire): Promise<StreamBlendWire> {
    const bytes = encodeStreamBlendWrite(blend);
    let readback = blend;
    for (const link of this.targets()) {
      await this.write(link, "blend", "0x0007", bytes);
      if (link.chars.blend) {
        readback = decodeStreamBlend(dv(await link.chars.blend.readValue()));
        this.set({ blend: readback });
      }
    }
    return readback;
  }

  async setComfort(comfort: ComfortWire): Promise<ComfortWire> {
    const bytes = encodeComfortWrite(comfort);
    let readback = comfort;
    for (const link of this.targets()) {
      await this.write(link, "comfort", "0x0008", bytes);
      if (link.chars.comfort) {
        readback = decodeComfort(dv(await link.chars.comfort.readValue()));
        this.set({ comfort: readback });
      }
    }
    return readback;
  }

  private async readMpo(link: EarLink): Promise<MpoRead> {
    const bytes = dv(await link.chars.mpo.readValue());
    this.log("rx", tag(link.side) + " 0x0003 -> " + toHex(bytes));
    const read = decodeMpoRead(bytes);
    this.set({ mpo: { ...this.telemetry.mpo, [link.side]: read } });
    return read;
  }

  async setMpo(side: EarSide, ceilingDbSpl: number, confirmed: boolean): Promise<MpoRead> {
    const link = this.links[side];
    if (!link) throw new Error("The " + side + " ear is not connected.");
    const chk = checkMpo(ceilingDbSpl);
    if (!chk.ok) {
      this.log("error", tag(side) + " MPO write blocked in app: " + chk.reason);
      throw new DeviceError(chk.code, chk.reason);
    }
    const before = await this.readMpo(link);
    const raising = chk.value > before.ceilingRequestedDbSpl;
    if (raising && !confirmed) throw new DeviceError(0x82, "Raising the ceiling needs confirmation.");
    const bytes = encodeMpoWrite({
      ceilingDbSpl: chk.value,
      couplerOffsetDb: before.couplerOffsetDb,
      confirmToken: raising ? before.confirmToken : 0,
      userConfirmedIncrease: raising,
      storeCouplerOffset: false,
    });
    await this.write(link, "mpo", "0x0003", bytes);
    const after = await this.readMpo(link);
    if (after.lastWriteRejected) throw new DeviceError(0x84, "The ear rejected the ceiling write.");
    return after;
  }

  async pushFitting(side: EarSide, table: FittingTableWire, persist: boolean): Promise<FittingTableWire> {
    const link = this.links[side];
    if (!link) throw new Error("The " + side + " ear is not connected.");
    for (const b of table.bands) {
      if (b.bandMpoDbSpl > 110) throw new DeviceError(0x80, "band_mpo above 110.0 dB SPL");
    }
    await this.write(link, "fitting", "0x0004", encodeFittingTable({ ...table, operation: FittingOp.Stage, ear: side }));
    await this.write(link, "fitting", "0x0004", encodeFittingTable({ ...table, operation: persist ? FittingOp.CommitPersist : FittingOp.Commit, ear: side }));
    const back = dv(await link.chars.fitting.readValue());
    this.log("rx", tag(side) + " 0x0004 -> readback " + back.length + " B");
    return decodeFittingTable(back);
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
