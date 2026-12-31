import { describe, expect, it } from "vitest";
import { AUDIOGRAM_FREQS, cloneAudiogram, PRESETS } from "../src/dsp/audiogram";
import { fitAudiogram } from "../src/dsp/fitting";
import {
  activeRedFlags,
  applyAcclimatisationAndFineTune,
  bandFineTuneOffsetDb,
  clampHoursPerStep,
  clampLdlMpoCap,
  computeAcclimatisationProgress,
  computeFullFitting,
  createDefaultSafetyState,
  DEFAULT_ACCLIMATISATION_STATE,
  DEFAULT_FINE_TUNE_STATE,
  FDA_RED_FLAGS,
  hasUrgentRedFlag,
  highShelfOffsetDb,
  INITIAL_HIGH_SHELF_DB,
  isSafetyEligible,
  parseAcclimatisationState,
  parseFineTuneState,
  parseSafetyState,
  spectralTiltWeight,
  type AcclimatisationState,
  type FineTune2DState,
} from "../src/dsp/acclimatisation";
import { createProfile, importJsonText, serializeProfile } from "../src/dsp/profile";

describe("Wear-hour acclimatisation engine", () => {
  it("steps from 75% to 100% in 5% increments gated on wear hours (default 60 h/step)", () => {
    const cases: [number, number, number][] = [
      [0, 75, 0],
      [59.9, 75, 0],
      [60, 80, 1],
      [120, 85, 2],
      [180, 90, 3],
      [240, 95, 4],
      [300, 100, 5],
      [600, 100, 5],
    ];
    for (const [hours, expectedPct, expectedStep] of cases) {
      const prog = computeAcclimatisationProgress({
        ...DEFAULT_ACCLIMATISATION_STATE,
        enabled: true,
        wear_hours: hours,
        hours_per_step: 60,
      });
      expect(prog.effectivePct).toBe(expectedPct);
      expect(prog.stepIndex).toBe(expectedStep);
    }
  });

  it("supports configurable 50-70 h per step and clamps out-of-range values", () => {
    expect(clampHoursPerStep(40)).toBe(50);
    expect(clampHoursPerStep(50)).toBe(50);
    expect(clampHoursPerStep(70)).toBe(70);
    expect(clampHoursPerStep(95)).toBe(70);
    expect(clampHoursPerStep(Number.NaN)).toBe(60);

    const fast = computeAcclimatisationProgress({
      ...DEFAULT_ACCLIMATISATION_STATE,
      enabled: true,
      wear_hours: 100,
      hours_per_step: 50,
    });
    expect(fast.effectivePct).toBe(85);
    expect(fast.hoursToNextStep).toBe(50);

    const slow = computeAcclimatisationProgress({
      ...DEFAULT_ACCLIMATISATION_STATE,
      enabled: true,
      wear_hours: 100,
      hours_per_step: 70,
    });
    expect(slow.effectivePct).toBe(80);
    expect(slow.hoursToNextStep).toBe(40);
  });

  it("freezes gain scaling when Pause / Hold is active even as wear hours increase", () => {
    const paused: AcclimatisationState = {
      ...DEFAULT_ACCLIMATISATION_STATE,
      enabled: true,
      wear_hours: 240, // raw would be 95%
      hours_per_step: 60,
      paused: true,
      held_pct: 80,
    };
    const prog = computeAcclimatisationProgress(paused);
    expect(prog.rawPct).toBe(95);
    expect(prog.effectivePct).toBe(80);
    expect(prog.paused).toBe(true);
    expect(prog.stepIndex).toBe(1);

    // Unpausing immediately tracks logged wear hours again
    const resumed = computeAcclimatisationProgress({ ...paused, paused: false, held_pct: null });
    expect(resumed.effectivePct).toBe(95);
    expect(resumed.paused).toBe(false);
  });

  it("applies >2 kHz high-shelf roll-off at 75% and converges strictly to 0 dB at 100%", () => {
    for (let i = 0; i < AUDIOGRAM_FREQS.length; i++) {
      // At 75%, matches INITIAL_HIGH_SHELF_DB (0 dB for <=2 kHz, negative for >2 kHz)
      expect(highShelfOffsetDb(i, 75)).toBe(INITIAL_HIGH_SHELF_DB[i]);
      if (AUDIOGRAM_FREQS[i] <= 2000) {
        expect(highShelfOffsetDb(i, 75)).toBe(0);
      } else {
        expect(highShelfOffsetDb(i, 75)).toBeLessThan(0);
      }
      // Midpoint 87.5% is half
      expect(highShelfOffsetDb(i, 87.5)).toBeCloseTo(INITIAL_HIGH_SHELF_DB[i] * 0.5, 1);
      // At 100%, every band is strictly 0.0 dB
      expect(highShelfOffsetDb(i, 100)).toBe(0);
    }
  });

  it("strictly clamps LDL / MPO comfort cap to [90, 110] dB SPL and applies it per band", () => {
    expect(clampLdlMpoCap(75)).toBe(90);
    expect(clampLdlMpoCap(98.4)).toBe(98.4);
    expect(clampLdlMpoCap(111)).toBe(110);
    expect(clampLdlMpoCap(130)).toBe(110);
    expect(clampLdlMpoCap(Number.NaN)).toBe(105);

    const ag = cloneAudiogram(PRESETS["moderate-flat"]);
    const capped = computeFullFitting(
      ag,
      { bilateral: true, experience: "experienced" },
      { ...DEFAULT_ACCLIMATISATION_STATE, ldl_mpo_cap_db_spl: 95 },
      DEFAULT_FINE_TUNE_STATE,
    );
    for (const b of [...capped.left.bands, ...capped.right.bands]) {
      expect(b.mpo_db_spl).toBeLessThanOrEqual(95);
    }
  });

  it("computes 100% NAL-NL2 target first before scaling (no double experience cut)", () => {
    const ag = cloneAudiogram(PRESETS["mild-sloping-hf"]);
    const fullTarget = fitAudiogram(ag, { bilateral: true, experience: "experienced" });

    // At 100% acclimatisation (300 h), matches 100% target even if nalOpts.experience === "new"
    const at100 = computeFullFitting(
      ag,
      { bilateral: true, experience: "new" },
      { ...DEFAULT_ACCLIMATISATION_STATE, enabled: true, wear_hours: 300, hours_per_step: 60, ldl_mpo_cap_db_spl: 110 },
      DEFAULT_FINE_TUNE_STATE,
    );
    expect(at100.left.bands.map((b) => b.gain_conv_db)).toEqual(fullTarget.left.bands.map((b) => b.gain_conv_db));

    // At 75% acclimatisation (0 h), every active band is <= 100% target and >2 kHz has extra shelf roll-off
    const at75 = computeFullFitting(
      ag,
      { bilateral: true, experience: "new" },
      { ...DEFAULT_ACCLIMATISATION_STATE, enabled: true, wear_hours: 0, hours_per_step: 60, ldl_mpo_cap_db_spl: 110 },
      DEFAULT_FINE_TUNE_STATE,
    );
    for (let i = 0; i < 8; i++) {
      expect(at75.left.bands[i].gain_conv_db).toBeLessThanOrEqual(fullTarget.left.bands[i].gain_conv_db);
    }
    expect(at75.left.bands[7].gain_conv_db).toBeLessThan(fullTarget.left.bands[7].gain_conv_db * 0.75 + 0.05);
  });
});

describe("2D Gain x Brightness self-adjustment pad", () => {
  it("is strictly transparent (0 dB across all bands) at neutral (0, 0)", () => {
    for (const f of AUDIOGRAM_FREQS) {
      expect(bandFineTuneOffsetDb(f, DEFAULT_FINE_TUNE_STATE)).toBe(0);
    }
    const ag = cloneAudiogram(PRESETS["mild-sloping-hf"]);
    const base = fitAudiogram(ag);
    const out = applyAcclimatisationAndFineTune(
      base.left,
      { ...DEFAULT_ACCLIMATISATION_STATE, enabled: false, ldl_mpo_cap_db_spl: 110 },
      DEFAULT_FINE_TUNE_STATE,
    );
    expect(out.bands).toEqual(base.left.bands);
  });

  it("produces monotonic spectral tilt from -brightness at 250 Hz to +brightness at 8 kHz", () => {
    expect(spectralTiltWeight(250)).toBeCloseTo(-1.0, 6);
    expect(spectralTiltWeight(8000)).toBeCloseTo(1.0, 6);

    const brighter: FineTune2DState = { gain_db: 0, brightness_db: 4.0 };
    const deltas = AUDIOGRAM_FREQS.map((f) => bandFineTuneOffsetDb(f, brighter));
    expect(deltas[0]).toBe(-4.0);
    expect(deltas[7]).toBe(4.0);
    for (let i = 1; i < deltas.length; i++) {
      expect(deltas[i]).toBeGreaterThan(deltas[i - 1]);
    }
  });

  it("shifts all bands uniformly with pure overall gain and clamps to [-6, +6] dB", () => {
    const louder: FineTune2DState = { gain_db: 3.5, brightness_db: 0 };
    for (const f of AUDIOGRAM_FREQS) {
      expect(bandFineTuneOffsetDb(f, louder)).toBe(3.5);
    }
    // Extreme inputs clamped to +-6 dB
    expect(bandFineTuneOffsetDb(8000, { gain_db: 20, brightness_db: 20 })).toBe(12);
    expect(bandFineTuneOffsetDb(250, { gain_db: -20, brightness_db: 20 })).toBe(-12);
  });
});

describe("FDA 21 CFR 800.30(c) safety & eligibility check + v2 profile persistence", () => {
  it("lists all 8 FDA 21 CFR 800.30(c) red-flag conditions with urgent triage flags", () => {
    expect(FDA_RED_FLAGS).toHaveLength(8);
    expect(FDA_RED_FLAGS.filter((f) => f.urgent)).toHaveLength(4);
  });

  it("requires age >= 18, experimental ack, and zero red flags for eligibility", () => {
    const s = createDefaultSafetyState();
    expect(isSafetyEligible(s)).toBe(false);

    const ok = { ...s, age_18_confirmed: true, experimental_ack: true };
    expect(isSafetyEligible(ok)).toBe(true);
    expect(activeRedFlags(ok)).toHaveLength(0);
    expect(hasUrgentRedFlag(ok)).toBe(false);

    const withPain = { ...ok, red_flags: { ...ok.red_flags, pain: true } };
    expect(isSafetyEligible(withPain)).toBe(false);
    expect(activeRedFlags(withPain)).toHaveLength(1);
    expect(hasUrgentRedFlag(withPain)).toBe(false);

    const withSudden = { ...ok, red_flags: { ...ok.red_flags, sudden_loss: true } };
    expect(isSafetyEligible(withSudden)).toBe(false);
    expect(hasUrgentRedFlag(withSudden)).toBe(true);
  });

  it("round-trips safety, acclimatisation, and 2D fine-tune cleanly in v2 profile JSON", () => {
    const ag = cloneAudiogram(PRESETS["mild-sloping-hf"]);
    const p = createProfile(ag, "acclim-test");
    p.safety = {
      age_18_confirmed: true,
      experimental_ack: true,
      red_flags: { ...createDefaultSafetyState().red_flags, cerumen: true },
      acknowledged_at: "2026-12-31T09:30:00+02:00",
    };
    p.acclimatisation = {
      enabled: true,
      wear_hours: 125,
      hours_per_step: 55,
      paused: true,
      held_pct: 85,
      ldl_mpo_cap_db_spl: 102,
    };
    p.fine_tune = { gain_db: 2.5, brightness_db: -3.0 };
    p.fitting = computeFullFitting(ag, p.fitting_options, p.acclimatisation, p.fine_tune);

    const json = serializeProfile(p);
    const imported = importJsonText(json);
    expect(imported.kind).toBe("profile");
    expect(imported.profile.safety).toEqual(p.safety);
    expect(imported.profile.acclimatisation).toEqual(p.acclimatisation);
    expect(imported.profile.fine_tune).toEqual(p.fine_tune);
    expect(imported.profile.fitting.left.bands[0].mpo_db_spl).toBeLessThanOrEqual(102);

    // Parsers handle malformed / missing data gracefully
    expect(parseAcclimatisationState(null)).toEqual(DEFAULT_ACCLIMATISATION_STATE);
    expect(parseFineTuneState(undefined)).toEqual(DEFAULT_FINE_TUNE_STATE);
    expect(parseSafetyState("bad")).toEqual(createDefaultSafetyState());
  });
});
