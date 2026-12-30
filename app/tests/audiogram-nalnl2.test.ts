import { describe, expect, it } from "vitest";
import {
  AUDIOGRAM_FREQS,
  AudiogramFormatError,
  checkInterauralAsymmetry,
  computePta4,
  parseAudiogramCsv,
  PRESETS,
  serializeAudiogram,
  serializeAudiogramCsv,
  whoHearingGrade,
} from "../src/dsp/audiogram";
import {
  DEFAULT_NAL_NL2_OPTIONS,
  fitAudiogram,
  fitEar,
  fittingToWire,
  UNILATERAL_GAIN_OFFSET_DB,
} from "../src/dsp/fitting";
import { MAX_MPO_DB_SPL } from "../src/dsp/mpo";
import {
  createProfile,
  importAudiogramOrProfileText,
  serializeProfile,
} from "../src/dsp/profile";
import { decodeFittingTable, encodeFittingTable, FITTING_PACKET_BYTES } from "../src/protocol/gatt";
import { dbToLin, mpoToLimiterDbfs, SAFE_START_MASTER_DB } from "../src/audio/previewEngine";

describe("Audiogram presets, PTA-4, WHO grading & asymmetry", () => {
  it("provides all 6 clinical presets with 8 valid standard thresholds", () => {
    const keys = Object.keys(PRESETS);
    expect(keys).toEqual(
      expect.arrayContaining([
        "mild-sloping-hf",
        "moderate-flat",
        "hf-noise-induced",
        "asymmetric",
        "moderate-cookie-bite",
        "flat-normal",
      ]),
    );
    for (const key of keys) {
      const p = PRESETS[key];
      expect(p.left).toHaveLength(AUDIOGRAM_FREQS.length);
      expect(p.right).toHaveLength(AUDIOGRAM_FREQS.length);
      for (const v of [...p.left, ...p.right]) {
        expect(v).toBeGreaterThanOrEqual(-10);
        expect(v).toBeLessThanOrEqual(120);
      }
    }
  });

  it("computes PTA-4 (500, 1k, 2k, 4k Hz) and WHO hearing grades accurately", () => {
    expect(computePta4(PRESETS["flat-normal"].left)).toBe(10);
    expect(whoHearingGrade(10).grade).toBe("Normal");

    const ptaSlope = computePta4(PRESETS["mild-sloping-hf"].left); // (20+25+35+55)/4 = 33.75 -> 33.8
    expect(ptaSlope).toBe(33.8);
    expect(whoHearingGrade(ptaSlope).grade).toBe("Mild");

    expect(whoHearingGrade(42).grade).toBe("Moderate");
    expect(whoHearingGrade(55).grade).toBe("Moderately severe");
    expect(whoHearingGrade(72).grade).toBe("Severe");
    expect(whoHearingGrade(85).grade).toBe("Profound");
  });

  it("flags AAA/ASHA interaural asymmetry (> 10 dB at >= 2 frequencies)", () => {
    expect(checkInterauralAsymmetry(PRESETS["moderate-flat"]).asymmetric).toBe(false);
    const asym = checkInterauralAsymmetry(PRESETS.asymmetric);
    expect(asym.asymmetric).toBe(true);
    expect(asym.frequenciesHz.length).toBeGreaterThanOrEqual(2);
    expect(asym.maxDiffDb).toBeGreaterThan(10);
  });
});

describe("Audiogram CSV & JSON import/export round-trip", () => {
  it("round-trips an audiogram through CSV cleanly", () => {
    const src = PRESETS["hf-noise-induced"];
    const csv = serializeAudiogramCsv(src);
    expect(csv.startsWith("frequency_hz,left_db_hl,right_db_hl\n")).toBe(true);
    const parsed = parseAudiogramCsv(csv, "hf-noise-induced.csv");
    expect(parsed.left).toEqual(src.left);
    expect(parsed.right).toEqual(src.right);
    expect(parsed.name).toBe("hf-noise-induced");
  });

  it("handles UTF-8 BOM, CRLF line endings, and comment lines in CSV import", () => {
    const csv =
      "\uFEFF# Clinical audiogram export\r\n" +
      "frequency_hz,left_db_hl,right_db_hl\r\n" +
      "250,15,20\r\n500,20,25\r\n1000,25,30\r\n2000,35,40\r\n" +
      "3000,45,50\r\n4000,55,60\r\n6000,60,65\r\n8000,65,70\r\n";
    const res = importAudiogramOrProfileText(csv, undefined, "clinic.csv");
    expect(res.kind).toBe("audiogram");
    expect(res.profile.audiogram.left).toEqual([15, 20, 25, 35, 45, 55, 60, 65]);
    expect(res.profile.audiogram.right).toEqual([20, 25, 30, 40, 50, 60, 65, 70]);
  });

  it("rejects CSV with missing frequencies or out-of-range thresholds", () => {
    expect(() => parseAudiogramCsv("250,10,10\n500,10,10\n")).toThrow(AudiogramFormatError);
    const badRange = serializeAudiogramCsv(PRESETS["flat-normal"]).replace("1000,10,10", "1000,130,10");
    expect(() => parseAudiogramCsv(badRange)).toThrow(AudiogramFormatError);
  });

  it("round-trips audiogram JSON and v2 profile with fitting_options", () => {
    const ag = PRESETS.asymmetric;
    const jsonText = serializeAudiogram(ag);
    const importedAg = importAudiogramOrProfileText(jsonText, undefined, "asym.json");
    expect(importedAg.kind).toBe("audiogram");
    expect(importedAg.profile.audiogram.right).toEqual(ag.right);

    const prof = createProfile(ag, "stefan-test");
    prof.fitting_options = { bilateral: false, experience: "new" };
    prof.fitting = fitAudiogram(ag, prof.fitting_options);
    const roundTripped = importAudiogramOrProfileText(serializeProfile(prof), undefined, "profile.json");
    expect(roundTripped.kind).toBe("profile");
    expect(roundTripped.profile.fitting_options).toEqual({ bilateral: false, experience: "new" });
    expect(roundTripped.profile.audiogram.left).toEqual(ag.left);
  });
});

describe("NAL-NL2 8-band prescriptive fitting, safety clamps & 0x0004 bounds", () => {
  it("computes monotonic soft >= conv >= loud insertion gains and safe MPO <= 110 dB SPL (<= 118 dB SPL)", () => {
    const severe = [95, 100, 110, 115, 120, 120, 120, 120];
    const fit = fitEar(severe, "right", "severe-test", DEFAULT_NAL_NL2_OPTIONS);
    expect(fit.bands).toHaveLength(8);
    for (const b of fit.bands) {
      expect(b.gain_soft_db).toBeGreaterThanOrEqual(b.gain_conv_db);
      expect(b.gain_conv_db).toBeGreaterThanOrEqual(b.gain_loud_db);
      expect(b.gain_soft_db).toBeLessThanOrEqual(45.0);
      expect(b.gain_loud_db).toBeGreaterThanOrEqual(0.0);
      expect(b.compression_ratio).toBeGreaterThanOrEqual(1.0);
      expect(b.compression_ratio).toBeLessThanOrEqual(3.2);
      expect(b.mpo_db_spl).toBeLessThanOrEqual(MAX_MPO_DB_SPL);
      expect(b.mpo_db_spl).toBeLessThanOrEqual(118.0);
    }
  });

  it("applies binaural loudness summation (-3 dB bilateral vs unilateral)", () => {
    const hl = PRESETS["moderate-flat"].left;
    const bilateral = fitEar(hl, "left", "mod", { bilateral: true, experience: "experienced" });
    const unilateral = fitEar(hl, "left", "mod", { bilateral: false, experience: "experienced" });
    for (let i = 0; i < 8; i++) {
      expect(unilateral.bands[i].gain_conv_db - bilateral.bands[i].gain_conv_db).toBeCloseTo(
        UNILATERAL_GAIN_OFFSET_DB,
        1,
      );
    }
  });

  it("applies frequency-shaped acclimatization reduction for new users vs experienced users", () => {
    const hl = PRESETS["moderate-flat"].left;
    const expFit = fitEar(hl, "left", "mod", { bilateral: true, experience: "experienced" });
    const newFit = fitEar(hl, "left", "mod", { bilateral: true, experience: "new" });
    // New user gets less conversational gain, especially at high frequencies
    expect(newFit.bands[0].gain_conv_db).toBeLessThan(expFit.bands[0].gain_conv_db);
    expect(newFit.bands[5].gain_conv_db).toBeLessThan(expFit.bands[5].gain_conv_db);
    const diffLow = expFit.bands[0].gain_conv_db - newFit.bands[0].gain_conv_db;
    const diffHigh = expFit.bands[5].gain_conv_db - newFit.bands[5].gain_conv_db;
    expect(diffHigh).toBeGreaterThan(diffLow);
  });

  it("packs all presets and bilateral/new-user fittings cleanly into 138-byte 0x0004 GATT packets", () => {
    for (const [key, ag] of Object.entries(PRESETS)) {
      for (const opts of [
        { bilateral: true, experience: "experienced" as const },
        { bilateral: false, experience: "new" as const },
      ]) {
        const fitted = fitAudiogram(ag, opts);
        for (const ear of ["left", "right"] as const) {
          const wire = fittingToWire(fitted[ear], ear, 1, 42);
          const pkt = encodeFittingTable(wire);
          expect(pkt.byteLength).toBe(FITTING_PACKET_BYTES);
          const decoded = decodeFittingTable(pkt);
          expect(decoded.bands).toHaveLength(8);
          for (let i = 0; i < 8; i++) {
            expect(Math.abs(decoded.bands[i].gainConvDb - wire.bands[i].gainConvDb)).toBeLessThan(0.01);
          }
        }
      }
      void key;
    }
  });
});

describe("Web Audio preview safety math", () => {
  it("starts at -18 dB and maps MPO ceilings to conservative limiter thresholds <= -1 dBFS", () => {
    expect(SAFE_START_MASTER_DB).toBe(-18);
    expect(dbToLin(SAFE_START_MASTER_DB)).toBeCloseTo(0.12589, 4);
    expect(mpoToLimiterDbfs(110)).toBe(-1.0);
    expect(mpoToLimiterDbfs(130)).toBe(-1.0); // hard clamped to MAX_MPO_DB_SPL
    expect(mpoToLimiterDbfs(100)).toBe(-6.0);
    expect(mpoToLimiterDbfs(60)).toBe(-26.0);
  });
});
