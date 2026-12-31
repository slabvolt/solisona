/**
 * Wear-hour acclimatisation engine, 2D Gain x Brightness self-adjustment
 * (De Sousa et al. 2024 / Goldilocks style), and FDA 21 CFR 800.30(c)
 * red-flag / age >= 18 eligibility screening for Solisona.
 *
 * Engineering design proposals only. Not clinically validated settings
 * and not a cleared medical device.
 */
import { AUDIOGRAM_FREQS, type Audiogram } from "./audiogram";
import {
  DEFAULT_NAL_NL2_OPTIONS,
  fitAudiogram,
  fitEar,
  pyRound,
  type BandFit,
  type Fitting,
  type NalNl2Options,
} from "./fitting";

// ---------------------------------------------------------------------------
// 1. FDA 21 CFR 800.30(c) Red-Flag Screening & Age >= 18 Gate
// ---------------------------------------------------------------------------

export type RedFlagId =
  | "deformity"
  | "drainage"
  | "pain"
  | "cerumen"
  | "dizziness"
  | "sudden_loss"
  | "unilateral_loss"
  | "pulsatile_tinnitus";

export interface FdaRedFlag {
  id: RedFlagId;
  label: string;
  detail: string;
  urgent: boolean;
}

/** The 8 FDA 21 CFR 800.30(c) medical red-flag conditions. */
export const FDA_RED_FLAGS: readonly FdaRedFlag[] = [
  {
    id: "deformity",
    label: "Visible ear deformity",
    detail: "Visible congenital or traumatic deformity of the outer ear.",
    urgent: false,
  },
  {
    id: "drainage",
    label: "Fluid, pus, or blood drainage",
    detail: "Fluid, pus, or blood coming out of an ear in the past 6 months.",
    urgent: false,
  },
  {
    id: "pain",
    label: "Ear pain or discomfort",
    detail: "Active pain, soreness, or discomfort in either ear.",
    urgent: false,
  },
  {
    id: "cerumen",
    label: "Visible earwax or foreign body",
    detail: "Excessive visible earwax or a foreign object in the ear canal.",
    urgent: false,
  },
  {
    id: "dizziness",
    label: "Acute or chronic dizziness",
    detail: "Dizziness, spinning sensation (vertigo), or balance disturbance.",
    urgent: true,
  },
  {
    id: "sudden_loss",
    label: "Sudden or rapidly worsening loss",
    detail: "Hearing loss that started suddenly or worsened rapidly (seek urgent ENT care).",
    urgent: true,
  },
  {
    id: "unilateral_loss",
    label: "Sudden/recent unilateral hearing loss",
    detail: "Hearing loss in only one ear of sudden or recent onset.",
    urgent: true,
  },
  {
    id: "pulsatile_tinnitus",
    label: "Unilateral or pulsatile tinnitus",
    detail: "Ringing, roaring, or pulsing sound heard in one ear only.",
    urgent: true,
  },
] as const;

export interface SafetyEligibilityState {
  age_18_confirmed: boolean;
  experimental_ack: boolean;
  red_flags: Record<RedFlagId, boolean>;
  acknowledged_at: string | null;
}

export function emptyRedFlags(): Record<RedFlagId, boolean> {
  return {
    deformity: false,
    drainage: false,
    pain: false,
    cerumen: false,
    dizziness: false,
    sudden_loss: false,
    unilateral_loss: false,
    pulsatile_tinnitus: false,
  };
}

export function createDefaultSafetyState(): SafetyEligibilityState {
  return {
    age_18_confirmed: false,
    experimental_ack: false,
    red_flags: emptyRedFlags(),
    acknowledged_at: null,
  };
}

export function activeRedFlags(state: SafetyEligibilityState): FdaRedFlag[] {
  return FDA_RED_FLAGS.filter((f) => Boolean(state.red_flags[f.id]));
}

export function hasUrgentRedFlag(state: SafetyEligibilityState): boolean {
  return activeRedFlags(state).some((f) => f.urgent);
}

export function isSafetyEligible(state: SafetyEligibilityState): boolean {
  return state.age_18_confirmed && state.experimental_ack && activeRedFlags(state).length === 0;
}

export function parseSafetyState(data: unknown): SafetyEligibilityState {
  const base = createDefaultSafetyState();
  if (!data || typeof data !== "object") return base;
  const o = data as Record<string, unknown>;
  const rfRaw = (o.red_flags && typeof o.red_flags === "object" ? o.red_flags : {}) as Record<string, unknown>;
  const red_flags = emptyRedFlags();
  for (const f of FDA_RED_FLAGS) {
    red_flags[f.id] = Boolean(rfRaw[f.id]);
  }
  return {
    age_18_confirmed: Boolean(o.age_18_confirmed),
    experimental_ack: Boolean(o.experimental_ack),
    red_flags,
    acknowledged_at: typeof o.acknowledged_at === "string" ? o.acknowledged_at : null,
  };
}

// ---------------------------------------------------------------------------
// 2. Wear-Hour Acclimatisation Manager (75% -> 100% in 5% steps)
// ---------------------------------------------------------------------------

export const ACCLIM_START_PCT = 75;
export const ACCLIM_STEP_PCT = 5;
export const ACCLIM_MAX_PCT = 100;
export const ACCLIM_TOTAL_STEPS = (ACCLIM_MAX_PCT - ACCLIM_START_PCT) / ACCLIM_STEP_PCT; // 5 steps (6 stages: 75..100)

export const MIN_HOURS_PER_STEP = 50;
export const DEFAULT_HOURS_PER_STEP = 60;
export const MAX_HOURS_PER_STEP = 70;

export const MIN_LDL_MPO_DB_SPL = 90.0;
export const DEFAULT_LDL_MPO_DB_SPL = 105.0;
export const MAX_LDL_MPO_DB_SPL = 110.0; // Strictly <= 110 dB SPL (below FDA 111/117 dB SPL)

/**
 * Initial gentle high-shelf roll-off (>2 kHz) applied at 75% acclimatisation.
 * Relaxes linearly to 0.0 dB across all bands when acclimatisation reaches 100%.
 * Indexed to AUDIOGRAM_FREQS = [250, 500, 1000, 2000, 3000, 4000, 6000, 8000].
 */
export const INITIAL_HIGH_SHELF_DB: readonly number[] = [0.0, 0.0, 0.0, 0.0, -1.5, -2.5, -3.5, -4.0];

export interface AcclimatisationState {
  enabled: boolean;
  /** Cumulative logged wear hours (>= 0). */
  wear_hours: number;
  /** Wear hours required per 5% gain step (50..70 h, default 60 h). */
  hours_per_step: number;
  /** When true, ramp is frozen at held_pct even if wear_hours increases. */
  paused: boolean;
  /** Locked percentage when paused (75..100), or null when not paused. */
  held_pct: number | null;
  /** Quick LDL / MPO comfort cap (90..110 dB SPL, strictly <= 110 dB SPL). */
  ldl_mpo_cap_db_spl: number;
}

export const DEFAULT_ACCLIMATISATION_STATE: AcclimatisationState = {
  enabled: false,
  wear_hours: 0,
  hours_per_step: DEFAULT_HOURS_PER_STEP,
  paused: false,
  held_pct: null,
  ldl_mpo_cap_db_spl: DEFAULT_LDL_MPO_DB_SPL,
};

export interface AcclimatisationProgress {
  effectivePct: number;
  rawPct: number;
  stepIndex: number;
  totalSteps: number;
  hoursPerStep: number;
  wearHours: number;
  paused: boolean;
  progressFraction: number;
  nextStepHours: number | null;
  hoursToNextStep: number;
  highShelfDb: number[];
}

export function clampNumber(value: number, min: number, max: number, fallback: number): number {
  if (!Number.isFinite(value)) return fallback;
  return Math.min(max, Math.max(min, value));
}

export function clampLdlMpoCap(value: number): number {
  return pyRound(clampNumber(value, MIN_LDL_MPO_DB_SPL, MAX_LDL_MPO_DB_SPL, DEFAULT_LDL_MPO_DB_SPL), 1);
}

export function clampHoursPerStep(value: number): number {
  return Math.round(clampNumber(value, MIN_HOURS_PER_STEP, MAX_HOURS_PER_STEP, DEFAULT_HOURS_PER_STEP));
}

export function highShelfOffsetDb(bandIndex: number, effectivePct: number): number {
  const base = INITIAL_HIGH_SHELF_DB[bandIndex] ?? 0.0;
  if (base === 0) return 0.0;
  const pct = clampNumber(effectivePct, ACCLIM_START_PCT, ACCLIM_MAX_PCT, ACCLIM_MAX_PCT);
  const remaining = Math.max(0, (ACCLIM_MAX_PCT - pct) / (ACCLIM_MAX_PCT - ACCLIM_START_PCT));
  const out = pyRound(base * remaining, 2);
  return out === 0 ? 0 : out;
}

export function computeAcclimatisationProgress(state: AcclimatisationState): AcclimatisationProgress {
  const hoursPerStep = clampHoursPerStep(state.hours_per_step);
  const wearHours = Math.max(0, Number.isFinite(state.wear_hours) ? pyRound(state.wear_hours, 1) : 0);
  const stepsEarned = Math.min(ACCLIM_TOTAL_STEPS, Math.floor(wearHours / hoursPerStep));
  const rawPct = Math.min(ACCLIM_MAX_PCT, ACCLIM_START_PCT + stepsEarned * ACCLIM_STEP_PCT);

  let effectivePct: number;
  if (!state.enabled) {
    effectivePct = ACCLIM_MAX_PCT;
  } else if (state.paused) {
    const held = state.held_pct !== null && Number.isFinite(state.held_pct) ? state.held_pct : rawPct;
    const snapped = Math.round((clampNumber(held, ACCLIM_START_PCT, ACCLIM_MAX_PCT, rawPct) - ACCLIM_START_PCT) / ACCLIM_STEP_PCT) * ACCLIM_STEP_PCT + ACCLIM_START_PCT;
    effectivePct = clampNumber(snapped, ACCLIM_START_PCT, ACCLIM_MAX_PCT, rawPct);
  } else {
    effectivePct = rawPct;
  }

  const stepIndex = Math.round((effectivePct - ACCLIM_START_PCT) / ACCLIM_STEP_PCT);
  const progressFraction = (effectivePct - ACCLIM_START_PCT) / (ACCLIM_MAX_PCT - ACCLIM_START_PCT);
  const nextStepHours = !state.enabled || effectivePct >= ACCLIM_MAX_PCT ? null : (stepIndex + 1) * hoursPerStep;
  const hoursToNextStep = nextStepHours !== null ? pyRound(Math.max(0, nextStepHours - wearHours), 1) : 0;
  const highShelfDb = AUDIOGRAM_FREQS.map((_, i) => (state.enabled ? highShelfOffsetDb(i, effectivePct) : 0.0));

  return {
    effectivePct,
    rawPct,
    stepIndex,
    totalSteps: ACCLIM_TOTAL_STEPS,
    hoursPerStep,
    wearHours,
    paused: state.enabled && state.paused,
    progressFraction,
    nextStepHours,
    hoursToNextStep,
    highShelfDb,
  };
}

export function parseAcclimatisationState(data: unknown): AcclimatisationState {
  if (!data || typeof data !== "object") return { ...DEFAULT_ACCLIMATISATION_STATE };
  const o = data as Record<string, unknown>;
  const enabled = Boolean(o.enabled);
  const wear_hours = typeof o.wear_hours === "number" && Number.isFinite(o.wear_hours) ? Math.max(0, pyRound(o.wear_hours, 1)) : 0;
  const hours_per_step = typeof o.hours_per_step === "number" ? clampHoursPerStep(o.hours_per_step) : DEFAULT_HOURS_PER_STEP;
  const paused = Boolean(o.paused);
  const held_pct =
    typeof o.held_pct === "number" && Number.isFinite(o.held_pct)
      ? clampNumber(o.held_pct, ACCLIM_START_PCT, ACCLIM_MAX_PCT, ACCLIM_START_PCT)
      : null;
  const ldl_mpo_cap_db_spl =
    typeof o.ldl_mpo_cap_db_spl === "number" ? clampLdlMpoCap(o.ldl_mpo_cap_db_spl) : DEFAULT_LDL_MPO_DB_SPL;
  return { enabled, wear_hours, hours_per_step, paused, held_pct, ldl_mpo_cap_db_spl };
}

// ---------------------------------------------------------------------------
// 3. 2D Gain x Brightness Self-Adjustment (De Sousa et al. 2024 / Goldilocks)
// ---------------------------------------------------------------------------

export const FINE_TUNE_MIN_DB = -6.0;
export const FINE_TUNE_MAX_DB = 6.0;

export interface FineTune2DState {
  /** Y-axis: Overall Loudness / Gain (-6..+6 dB). */
  gain_db: number;
  /** X-axis: Brightness / Spectral Tilt (-6..+6 dB across 250 Hz <-> 8 kHz). */
  brightness_db: number;
}

export const DEFAULT_FINE_TUNE_STATE: FineTune2DState = {
  gain_db: 0.0,
  brightness_db: 0.0,
};

const LOG_F_MIN = Math.log2(AUDIOGRAM_FREQS[0]); // 250 Hz
const LOG_F_MAX = Math.log2(AUDIOGRAM_FREQS[AUDIOGRAM_FREQS.length - 1]); // 8000 Hz
const LOG_F_SPAN = LOG_F_MAX - LOG_F_MIN; // 5.0 octaves

/** Normalized log-frequency tilt weight in [-1.0 at 250 Hz, +1.0 at 8000 Hz]. */
export function spectralTiltWeight(freqHz: number): number {
  const f = Math.max(AUDIOGRAM_FREQS[0], Math.min(AUDIOGRAM_FREQS[AUDIOGRAM_FREQS.length - 1], freqHz));
  return (2.0 * (Math.log2(f) - LOG_F_MIN)) / LOG_F_SPAN - 1.0;
}

/** Per-band dB delta from the 2D Gain x Brightness pad. Strictly 0 at neutral (0, 0). */
export function bandFineTuneOffsetDb(freqHz: number, fineTune: FineTune2DState): number {
  const gain = clampNumber(fineTune.gain_db, FINE_TUNE_MIN_DB, FINE_TUNE_MAX_DB, 0.0);
  const bright = clampNumber(fineTune.brightness_db, FINE_TUNE_MIN_DB, FINE_TUNE_MAX_DB, 0.0);
  const delta = gain + bright * spectralTiltWeight(freqHz);
  const out = pyRound(delta, 2);
  return out === 0 ? 0 : out;
}

export function parseFineTuneState(data: unknown): FineTune2DState {
  if (!data || typeof data !== "object") return { ...DEFAULT_FINE_TUNE_STATE };
  const o = data as Record<string, unknown>;
  return {
    gain_db: typeof o.gain_db === "number" ? pyRound(clampNumber(o.gain_db, FINE_TUNE_MIN_DB, FINE_TUNE_MAX_DB, 0), 1) : 0,
    brightness_db:
      typeof o.brightness_db === "number" ? pyRound(clampNumber(o.brightness_db, FINE_TUNE_MIN_DB, FINE_TUNE_MAX_DB, 0), 1) : 0,
  };
}

// ---------------------------------------------------------------------------
// 4. Combined Fitting Pipeline (100% Target -> Acclim -> 2D Pad -> LDL/MPO Cap)
// ---------------------------------------------------------------------------

export function applyAcclimatisationAndFineTune(
  baseFitting: Fitting,
  acclim: AcclimatisationState = DEFAULT_ACCLIMATISATION_STATE,
  fineTune: FineTune2DState = DEFAULT_FINE_TUNE_STATE,
): Fitting {
  const prog = computeAcclimatisationProgress(acclim);
  const scale = acclim.enabled ? prog.effectivePct / 100.0 : 1.0;
  const ldlCap = clampLdlMpoCap(acclim.ldl_mpo_cap_db_spl);

  const bands: BandFit[] = baseFitting.bands.map((b, i) => {
    const shelf = acclim.enabled ? prog.highShelfDb[i] : 0.0;
    const padDelta = bandFineTuneOffsetDb(b.centre_hz, fineTune);
    const shift = shelf + padDelta;

    const g50 = clampNumber(b.gain_soft_db * scale + shift, 0.0, 45.0, 0.0);
    const g65 = clampNumber(b.gain_conv_db * scale + shift, 0.0, 45.0, 0.0);
    const g80 = clampNumber(b.gain_loud_db * scale + shift, 0.0, 45.0, 0.0);
    const mpo = Math.min(b.mpo_db_spl, ldlCap, MAX_LDL_MPO_DB_SPL);

    return {
      ...b,
      gain_soft_db: pyRound(g50, 2),
      gain_conv_db: pyRound(g65, 2),
      gain_loud_db: pyRound(g80, 2),
      mpo_db_spl: pyRound(mpo, 1),
    };
  });

  return { ...baseFitting, bands };
}

/**
 * Compute Left & Right fittings from an audiogram, NAL-NL2 options,
 * wear-hour acclimatisation, and 2D Gain x Brightness self-adjustment.
 *
 * When acclimatisation is enabled, computes the 100% NAL-NL2 target first
 * (avoiding double experience attenuation) and scales down by effectivePct
 * plus the >2 kHz high-shelf roll-off.
 */
export function computeFullFitting(
  audiogram: Audiogram,
  nalOpts: Partial<NalNl2Options> = DEFAULT_NAL_NL2_OPTIONS,
  acclim: AcclimatisationState = DEFAULT_ACCLIMATISATION_STATE,
  fineTune: FineTune2DState = DEFAULT_FINE_TUNE_STATE,
): { left: Fitting; right: Fitting } {
  const opts: NalNl2Options = { ...DEFAULT_NAL_NL2_OPTIONS, ...nalOpts };
  const baseOpts: NalNl2Options = acclim.enabled ? { ...opts, experience: "experienced" } : opts;
  const base = fitAudiogram(audiogram, baseOpts);
  return {
    left: applyAcclimatisationAndFineTune(base.left, acclim, fineTune),
    right: applyAcclimatisationAndFineTune(base.right, acclim, fineTune),
  };
}

export function computeFullEarFitting(
  hl: number[],
  ear: "left" | "right",
  name: string,
  nalOpts: Partial<NalNl2Options> = DEFAULT_NAL_NL2_OPTIONS,
  acclim: AcclimatisationState = DEFAULT_ACCLIMATISATION_STATE,
  fineTune: FineTune2DState = DEFAULT_FINE_TUNE_STATE,
): Fitting {
  const opts: NalNl2Options = { ...DEFAULT_NAL_NL2_OPTIONS, ...nalOpts };
  const baseOpts: NalNl2Options = acclim.enabled ? { ...opts, experience: "experienced" } : opts;
  const base = fitEar(hl, ear, name, baseOpts);
  return applyAcclimatisationAndFineTune(base, acclim, fineTune);
}
