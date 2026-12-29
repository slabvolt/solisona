import { describe, expect, it } from "vitest";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { crc16CcittFalse, verifyCrc, appendCrc } from "../src/protocol/crc16";
import {
  decodeFittingTable,
  decodeMpoWrite,
  decodeStatus,
  encodeFittingTable,
  encodeMpoWrite,
  encodeStatus,
  BLEND_PACKET_BYTES,
  COMFORT_PACKET_BYTES,
  DEFAULT_COMFORT,
  DEFAULT_STREAM_BLEND,
  FITTING_PACKET_BYTES,
  RawStreamSource,
  channelsForRawSource,
  decodeComfort,
  decodeStreamBlend,
  encodeComfort,
  encodeComfortWrite,
  encodeStreamBlend,
  encodeStreamBlendWrite,
  solisonaUuid,
  UUID,
} from "../src/protocol/gatt";
import { checkMpo, clampMpo, confirmationsRequired } from "../src/dsp/mpo";
import { parseAudiogramObject, serializeAudiogram, PRESETS } from "../src/dsp/audiogram";
import { fitAudiogram, fittingToWire, wireToFitting } from "../src/dsp/fitting";
import { importJsonText, serializeProfile } from "../src/dsp/profile";
import { parseTeensyStatus } from "../src/transport/serial";
import { DemoTransport } from "../src/transport/demo";

const repo = resolve(__dirname, "../..");
const readJson = (p: string) => JSON.parse(readFileSync(resolve(repo, p), "utf8"));

describe("CRC-16/CCITT-FALSE", () => {
  it("matches the spec check value 0x29B1 for '123456789'", () => {
    expect(crc16CcittFalse(new TextEncoder().encode("123456789"))).toBe(0x29b1);
  });
  it("is stored little-endian and verified", () => {
    const framed = appendCrc(new TextEncoder().encode("123456789"));
    expect(framed[framed.length - 2]).toBe(0xb1);
    expect(framed[framed.length - 1]).toBe(0x29);
    expect(verifyCrc(framed)).toBe(true);
    framed[3] ^= 0x01;
    expect(verifyCrc(framed)).toBe(false);
  });
});

describe("UUIDs", () => {
  it("builds the Solisona Control Service UUIDs", () => {
    expect(UUID.service).toBe("557397ea-0000-463c-8dcf-d3ef99a1577e");
    expect(solisonaUuid(0x0004)).toBe("557397ea-0004-463c-8dcf-d3ef99a1577e");
    expect(UUID.rawStream).toBe("557397ea-0006-463c-8dcf-d3ef99a1577e");
  });
});

describe("138-byte 8-band WDRC fitting packet", () => {
  const fitting = fitAudiogram(parseAudiogramObject(readJson("sim/dsp/presets/mild-sloping-hf.json")));

  it("packs to exactly 138 bytes with the documented header layout", () => {
    const wire = fittingToWire(fitting.right, "right", 1, 0x1234);
    const bytes = encodeFittingTable(wire);
    expect(bytes.length).toBe(FITTING_PACKET_BYTES);
    expect(bytes.length).toBe(138);
    expect(bytes[0]).toBe(1); // version
    expect(bytes[1]).toBe(1); // stage
    expect(bytes[2]).toBe(2); // right
    expect(bytes[3]).toBe(8); // band_count
    expect(bytes[4] | (bytes[5] << 8)).toBe(0x1234);
    // expansion threshold 40.0 dB SPL = 400 = 0x0190 LE at offset 134
    expect(bytes[134]).toBe(0x90);
    expect(bytes[135]).toBe(0x01);
    expect(verifyCrc(bytes)).toBe(true);
  });

  it("round-trips every band field at the documented scale", () => {
    for (const ear of ["left", "right"] as const) {
      const wire = fittingToWire(fitting[ear], ear, 3, 7, 5.0, 80);
      const back = decodeFittingTable(encodeFittingTable(wire));
      expect(back.ear).toBe(ear);
      expect(back.operation).toBe(3);
      expect(back.tableId).toBe(7);
      expect(back.expansionThresholdDbSpl).toBe(40);
      back.bands.forEach((b, i) => {
        const src = fitting[ear].bands[i];
        expect(b.gainSoftDb).toBeCloseTo(src.gain_soft_db, 2);
        expect(b.gainConvDb).toBeCloseTo(src.gain_conv_db, 2);
        expect(b.gainLoudDb).toBeCloseTo(src.gain_loud_db, 2);
        expect(b.kneepointDbSpl).toBe(50);
        expect(b.compressionRatio).toBeCloseTo(src.compression_ratio, 2);
        expect(b.attackMs).toBe(5);
        expect(b.releaseMs).toBe(80);
        expect(b.bandMpoDbSpl).toBeCloseTo(src.mpo_db_spl, 1);
      });
      const merged = wireToFitting(back, fitting[ear]);
      expect(merged.bands.map((b) => b.gain_conv_db)).toEqual(fitting[ear].bands.map((b) => b.gain_conv_db));
    }
  });

  it("encodes negative gains as int16 little-endian", () => {
    const wire = fittingToWire(fitting.left, "left", 1, 1);
    wire.bands[0].gainLoudDb = -3.25;
    const bytes = encodeFittingTable(wire);
    const raw = bytes[6 + 4] | (bytes[6 + 5] << 8);
    expect(raw).toBe(0x10000 - 325);
    expect(decodeFittingTable(bytes).bands[0].gainLoudDb).toBe(-3.25);
  });

  it("rejects a corrupted CRC, wrong length, and wrong band count", () => {
    const bytes = encodeFittingTable(fittingToWire(fitting.left, "left", 1, 1));
    const bad = bytes.slice();
    bad[20] ^= 0xff;
    expect(() => decodeFittingTable(bad)).toThrow(/CRC/);
    expect(() => decodeFittingTable(bytes.slice(0, 137))).toThrow(/138 bytes/);
    const bc = bytes.slice();
    bc[3] = 7;
    const fixed = appendCrc(bc.slice(0, 136));
    expect(() => decodeFittingTable(fixed)).toThrow(/band_count/);
  });
});

describe("status and MPO packets", () => {
  it("round-trips 0x0001 status", () => {
    const s = {
      protocolVersion: 1,
      earSide: 1,
      outputState: 0,
      activePreset: 1,
      flags: { rawRecording: false, beamformerCardioid: true, feedbackSuppressor: true, calibrationValid: false, peerInSync: true, leAudioStream: false, fittingLoaded: true },
      sledType: 1,
      battMv: 1318,
      batteryPct: 86,
      runtimeMin: 612,
      dspFaultFlags: 0,
      mpoAppliedDbSpl: 100,
      volumeTrimDb: -4,
      syncSeq: 12,
    };
    const bytes = encodeStatus(s);
    expect(bytes.length).toBe(20);
    expect(decodeStatus(bytes)).toEqual(s);
  });

  it("encodes the 10-byte MPO write", () => {
    const bytes = encodeMpoWrite({ ceilingDbSpl: 104.5, couplerOffsetDb: -1.2, confirmToken: 0xbeef, userConfirmedIncrease: true, storeCouplerOffset: false });
    expect(bytes.length).toBe(10);
    const d = decodeMpoWrite(bytes);
    expect(d.ceilingDbSpl).toBe(104.5);
    expect(d.couplerOffsetDb).toBe(-1.2);
    expect(d.confirmToken).toBe(0xbeef);
    expect(d.userConfirmedIncrease).toBe(true);
  });
});

describe("MPO hard clamp", () => {
  it("clamps anything above 110.0 dB SPL to 110.0 and below 60 to 60", () => {
    expect(clampMpo(110.1)).toBe(110);
    expect(clampMpo(125)).toBe(110);
    expect(clampMpo(59)).toBe(60);
    expect(clampMpo(100)).toBe(100);
    expect(clampMpo(Number.NaN)).toBe(100);
  });
  it("rejects writes above 110.0 and below 60.0 with the firmware error codes", () => {
    expect(checkMpo(110)).toMatchObject({ ok: true });
    expect(checkMpo(110.1)).toMatchObject({ ok: false, code: 0x80 });
    expect(checkMpo(111)).toMatchObject({ ok: false, code: 0x80 });
    expect(checkMpo(59.9)).toMatchObject({ ok: false, code: 0x84 });
  });
  it("requires double confirmation when raising or going above 100", () => {
    expect(confirmationsRequired(100, 95)).toBe(1);
    expect(confirmationsRequired(95, 98)).toBe(2);
    expect(confirmationsRequired(105, 102)).toBe(2);
  });
  it("the simulated ear rejects a ceiling above 110 and leaves the old value", async () => {
    const t = new DemoTransport();
    await t.connect();
    await expect(t.setMpo("left", 112, true)).rejects.toThrow(/110/);
    expect(t.getTelemetry().mpo.left?.ceilingRequestedDbSpl).toBe(100);
    const rb = await t.setMpo("left", 96, false);
    expect(rb.ceilingRequestedDbSpl).toBe(96);
    await expect(t.setMpo("left", 104, false)).rejects.toThrow(/token/);
    const up = await t.setMpo("left", 104, true);
    expect(up.ceilingRequestedDbSpl).toBe(104);
    await t.disconnect();
  });
});

describe("sim/dsp JSON compatibility", () => {
  for (const name of ["mild-sloping-hf", "moderate-cookie-bite"]) {
    it("round-trips sim/dsp/presets/" + name + ".json byte for byte", () => {
      const text = readFileSync(resolve(repo, "sim/dsp/presets/" + name + ".json"), "utf8");
      const parsed = parseAudiogramObject(JSON.parse(text));
      expect(serializeAudiogram(parsed)).toBe(text.endsWith("\n") ? text : text + "\n");
    });
  }

  it("computes the same fitting as sim/dsp/output/fitting.json", () => {
    const ag = parseAudiogramObject(readJson("sim/dsp/output/audiogram_used.json"));
    const expected = readJson("sim/dsp/output/fitting.json");
    const got = fitAudiogram(ag);
    for (const ear of ["left", "right"] as const) {
      expect(got[ear].method).toBe(expected[ear].method);
      expect(got[ear].bands).toEqual(expected[ear].bands);
    }
  });

  it("imports a bare preset, a full profile, and a bare fitting.json", () => {
    const preset = readFileSync(resolve(repo, "sim/dsp/presets/moderate-cookie-bite.json"), "utf8");
    const a = importJsonText(preset);
    expect(a.kind).toBe("audiogram");
    expect(a.profile.audiogram.left[3]).toBe(60);

    const profileText = serializeProfile(a.profile);
    const b = importJsonText(profileText);
    expect(b.kind).toBe("profile");
    expect(serializeProfile(b.profile)).toBe(profileText);
    expect(JSON.parse(profileText).audiogram).toEqual(JSON.parse(preset));

    const fit = readFileSync(resolve(repo, "sim/dsp/output/fitting.json"), "utf8");
    const c = importJsonText(fit, a.profile);
    expect(c.kind).toBe("fitting");
    expect(c.profile.fitting.right.bands[7].gain_conv_db).toBe(readJson("sim/dsp/output/fitting.json").right.bands[7].gain_conv_db);
  });

  it("rejects wrong frequencies, out-of-range thresholds, and ceilings above 110", () => {
    expect(() => parseAudiogramObject({ frequencies_hz: [250, 500], left_db_hl: [], right_db_hl: [] })).toThrow(/frequencies_hz/);
    expect(() => parseAudiogramObject({ left_db_hl: [0, 0, 0, 0, 0, 0, 0, 130], right_db_hl: [0, 0, 0, 0, 0, 0, 0, 0] })).toThrow(/outside/);
    const p = JSON.parse(serializeProfile(importJsonText(readFileSync(resolve(repo, "sim/dsp/presets/mild-sloping-hf.json"), "utf8")).profile));
    p.mpo.left.user_ceiling_db_spl = 111;
    expect(() => importJsonText(JSON.stringify(p))).toThrow(/110/);
    p.mpo.left.user_ceiling_db_spl = 100;
    p.schema_version = 99;
    expect(() => importJsonText(JSON.stringify(p))).toThrow(/schema_version/);
  });

  it("keeps unknown profile fields through a round trip", () => {
    const p = JSON.parse(serializeProfile(importJsonText(readFileSync(resolve(repo, "sim/dsp/presets/mild-sloping-hf.json"), "utf8")).profile));
    p.future_field = { x: 1 };
    const back = JSON.parse(serializeProfile(importJsonText(JSON.stringify(p)).profile));
    expect(back.future_field).toEqual({ x: 1 });
  });

  it("exports flat-normal preset shape", () => {
    const j = JSON.parse(serializeAudiogram(PRESETS["flat-normal"]));
    expect(j.frequencies_hz).toEqual([250, 500, 1000, 2000, 3000, 4000, 6000, 8000]);
  });
});

describe("Teensy bench status line", () => {
  it("parses the once-a-second status line", () => {
    const s = parseTeensyStatus("out=muted peakL=0.012 peakR=0.034 ceil=0.25 log=off cpu=12.3% mem=20");
    expect(s).toMatchObject({ outputArmed: false, peakL: 0.012, peakR: 0.034, ceilingFraction: 0.25, logging: "off", cpuPct: 12.3, memMax: 20 });
    expect(parseTeensyStatus("Output ARMED. Receivers are live.")).toBeNull();
  });
});

describe("demo fitting push", () => {
  it("stages, commits and reads back an identical table", async () => {
    const t = new DemoTransport();
    await t.connect();
    const fitting = fitAudiogram(PRESETS["moderate-cookie-bite"]);
    const wire = fittingToWire(fitting.left, "left", 1, 42);
    const back = await t.pushFitting("left", wire, true);
    expect(back.tableId).toBe(42);
    expect(back.bands).toEqual(decodeFittingTable(encodeFittingTable({ ...wire, operation: 0 })).bands);
    expect(t.getTelemetry().ears.left?.status.flags.fittingLoaded).toBe(true);
    await t.disconnect();
  });
});

describe("0x0007 Mic/Stream Blend Mixer (20 B) and 0x0008 Comfort Features (12 B)", () => {
  it("round-trips 20-byte 0x0007 with CRC-16 and rejects out-of-range fields", () => {
    const pkt = encodeStreamBlend({
      ...DEFAULT_STREAM_BLEND,
      mode: 1,
      blendPct: 65,
      autoDuck: true,
      duckDb: 8,
      releaseMs: 250,
      attackMs: 40,
      ruleCalls: 0,
      ruleMedia: 2,
      ruleNotifications: 4,
      shortSoundMs: 1200,
      streamDetected: true,
      micsDucked: true,
      activeType: 2,
      appliedStreamPct: 65,
    });
    expect(pkt.length).toBe(BLEND_PACKET_BYTES);
    const back = decodeStreamBlend(pkt);
    expect(back).toMatchObject({
      mode: 1,
      blendPct: 65,
      autoDuck: true,
      duckDb: 8,
      releaseMs: 250,
      attackMs: 40,
      ruleCalls: 0,
      ruleMedia: 2,
      ruleNotifications: 4,
      shortSoundMs: 1200,
      streamDetected: true,
      micsDucked: true,
      activeType: 2,
      appliedStreamPct: 65,
    });

    const badCrc = pkt.slice();
    badCrc[5] ^= 0xff;
    expect(() => decodeStreamBlend(badCrc)).toThrow(/CRC/i);
    expect(() => encodeStreamBlend({ ...DEFAULT_STREAM_BLEND, releaseMs: 50 })).toThrow(/out of range/i);
    expect(() => encodeStreamBlend({ ...DEFAULT_STREAM_BLEND, duckDb: 15 })).toThrow(/out of range/i);
  });

  it("round-trips 12-byte 0x0008 with CRC-16 and rejects out-of-range fields", () => {
    const pkt = encodeComfort({
      ...DEFAULT_COMFORT,
      windMode: true,
      ownVoice: true,
      maskerMode: 1,
      maskerLevel: 45,
      tapDouble: 1,
      tapTriple: 2,
      windDetected: true,
      maskerPlaying: true,
      diagRecordingActive: true,
    });
    expect(pkt.length).toBe(COMFORT_PACKET_BYTES);
    const back = decodeComfort(pkt);
    expect(back).toMatchObject({
      windMode: true,
      ownVoice: true,
      maskerMode: 1,
      maskerLevel: 45,
      tapDouble: 1,
      tapTriple: 2,
      windDetected: true,
      maskerPlaying: true,
      diagRecordingActive: true,
    });

    const badCrc = pkt.slice();
    badCrc[3] ^= 0x01;
    expect(() => decodeComfort(badCrc)).toThrow(/CRC/i);
    expect(() => encodeComfort({ ...DEFAULT_COMFORT, maskerLevel: 105 })).toThrow(/out of range/i);
  });

  it("zeroes Write: 0 telemetry bits on BLE write encoders for 0x0007 and 0x0008", () => {
    const blendWrite = encodeStreamBlendWrite({
      ...DEFAULT_STREAM_BLEND,
      mode: 1,
      blendPct: 60,
      autoDuck: true,
      streamDetected: true,
      micsDucked: true,
      activeType: 2,
      appliedStreamPct: 60,
    });
    expect(blendWrite[3]).toBe(1); // only bit 0 (autoDuck) set; bits 1-2 masked to 0
    expect(blendWrite[14]).toBe(0); // active_type Write: 0
    expect(blendWrite[15]).toBe(0); // applied_stream_pct Write: 0
    const decodedBlend = decodeStreamBlend(blendWrite);
    expect(decodedBlend.autoDuck).toBe(true);
    expect(decodedBlend.streamDetected).toBe(false);
    expect(decodedBlend.micsDucked).toBe(false);
    expect(decodedBlend.activeType).toBe(0);
    expect(decodedBlend.appliedStreamPct).toBe(0);

    const comfortWrite = encodeComfortWrite({
      ...DEFAULT_COMFORT,
      windMode: true,
      ownVoice: true,
      maskerMode: 2,
      maskerLevel: 35,
      windDetected: true,
      ownVoiceDetected: true,
      maskerPlaying: true,
      diagRecordingActive: true,
    });
    expect(comfortWrite[7]).toBe(0); // status byte Write: 0
    const decodedComfort = decodeComfort(comfortWrite);
    expect(decodedComfort.windMode).toBe(true);
    expect(decodedComfort.windDetected).toBe(false);
    expect(decodedComfort.ownVoiceDetected).toBe(false);
    expect(decodedComfort.maskerPlaying).toBe(false);
    expect(decodedComfort.diagRecordingActive).toBe(false);
  });

  it("maps 0x0006 §3.11 diagnostic recording sources to 1/2/3 channels", () => {
    expect(channelsForRawSource(RawStreamSource.RawFront)).toBe(1);
    expect(channelsForRawSource(RawStreamSource.PostMpo)).toBe(1);
    expect(channelsForRawSource(RawStreamSource.RawFrontAndPostMpo)).toBe(2);
    expect(channelsForRawSource(RawStreamSource.Diag3Ch)).toBe(3);
  });

  it("exports v2 offline JSON backup and stays backwards-compatible with v1 profiles & sim/dsp audiograms", () => {
    const v1AudiogramText = readFileSync(resolve(repo, "sim/dsp/presets/mild-sloping-hf.json"), "utf8");
    const importedV1 = importJsonText(v1AudiogramText);
    expect(importedV1.kind).toBe("audiogram");
    expect(importedV1.profile.schema_version).toBe(2);
    expect(importedV1.profile.stream_blend.release_ms).toBe(200);
    expect(importedV1.profile.stream_blend.rule_notifications).toBe(4);
    expect(importedV1.profile.comfort.masker_mode).toBe(0);

    // Customize v2 fields, export, and re-import
    importedV1.profile.stream_blend = {
      ...importedV1.profile.stream_blend,
      mode: 2,
      blend_pct: 75,
      release_ms: 300,
    };
    importedV1.profile.comfort = {
      ...importedV1.profile.comfort,
      wind_mode: true,
      own_voice: true,
      masker_mode: 2,
      masker_level: 30,
    };
    const v2Json = serializeProfile(importedV1.profile);
    const parsedV2 = JSON.parse(v2Json);
    expect(parsedV2.schema_version).toBe(2);
    const reimported = importJsonText(v2Json);
    expect(reimported.profile.stream_blend.mode).toBe(2);
    expect(reimported.profile.stream_blend.release_ms).toBe(300);
    expect(reimported.profile.comfort.wind_mode).toBe(true);
    expect(reimported.profile.comfort.masker_mode).toBe(2);

    // Simulate a legacy v1 profile (no stream_blend or comfort keys)
    const legacyV1 = { ...parsedV2, schema_version: 1 };
    delete legacyV1.stream_blend;
    delete legacyV1.comfort;
    const fromLegacy = importJsonText(JSON.stringify(legacyV1));
    expect(fromLegacy.kind).toBe("profile");
    expect(fromLegacy.profile.stream_blend.release_ms).toBe(200);
    expect(fromLegacy.profile.comfort.wind_mode).toBe(false);
  });
});
