/**
 * TypeScript port of the open NAL-NL2-inspired fitter in
 * sim/dsp/solisona_dsp/audiogram.py and the static WDRC curve in wdrc.py.
 *
 * Research approximation only. Not licensed NAL-NL2 and not a clinical fitting.
 */
import { AUDIOGRAM_FREQS, type Audiogram } from "./audiogram";
import type { FittingBandWire, FittingTableWire } from "../protocol/gatt";

export const FITTING_METHOD =
  "Open NAL-NL2-inspired research approximation (NAL-R base at 65 dB SPL plus level-dependent compression). Not licensed NAL-NL2.";

const NALR_C: Record<number, number> = {
  250: -17.0,
  500: -8.0,
  1000: 1.0,
  2000: -1.0,
  3000: -2.0,
  4000: -2.0,
  6000: -2.0,
  8000: -2.0,
};

export type ExperienceLevel = "experienced" | "new";

export interface NalNl2Options {
  /** True for bilateral fitting (binaural loudness summation, -3 dB vs unilateral). */
  bilateral: boolean;
  /** "experienced" gets full target gain; "new" applies frequency-shaped acclimatization offset. */
  experience: ExperienceLevel;
}

export const DEFAULT_NAL_NL2_OPTIONS: NalNl2Options = {
  bilateral: true,
  experience: "experienced",
};

/** Frequency-shaped NAL-NL2 acclimatization offset (dB) for new hearing-aid users. */
const NEW_USER_OFFSET_DB = [-1.5, -1.5, -2.0, -2.5, -3.0, -3.5, -4.0, -4.0] as const;

/** Unilateral compensation relative to bilateral loudness summation (+3 dB). */
export const UNILATERAL_GAIN_OFFSET_DB = 3.0;

export const DEFAULT_ATTACK_MS = 5.0;
export const DEFAULT_RELEASE_MS = 80.0;
export const EXPANSION_RATIO = 2.0;

export interface BandFit {
  centre_hz: number;
  threshold_db_hl: number;
  gain_soft_db: number;
  gain_conv_db: number;
  gain_loud_db: number;
  compression_ratio: number;
  kneepoint_db_spl: number;
  expansion_threshold_db_spl: number;
  mpo_db_spl: number;
  [key: string]: unknown;
}

export interface Fitting {
  ear: string;
  audiogram: string;
  method: string;
  bands: BandFit[];
  [key: string]: unknown;
}

/** Python round(): round half to even, on the exact binary value. */
export function pyRound(x: number, digits: number): number {
  if (!Number.isFinite(x)) return x;
  const f = 10 ** digits;
  const y = x * f;
  const floor = Math.floor(y);
  const diff = y - floor;
  let r: number;
  if (Math.abs(diff - 0.5) < 1e-9) {
    r = floor % 2 === 0 ? floor : floor + 1;
  } else {
    r = Math.round(y);
  }
  const out = r / f;
  return out === 0 ? 0 : out;
}

export function nalRInsertionGain(hl: number[], freqs: readonly number[] = AUDIOGRAM_FREQS): number[] {
  const idx = (f: number) => freqs.findIndex((x) => x === f);
  const pta = (hl[idx(500)] + hl[idx(1000)] + hl[idx(2000)]) / 3;
  return freqs.map((f, i) => 0.15 * pta + 0.31 * hl[i] + NALR_C[f]);
}

export function compressionRatio(hl: number): number {
  return Math.min(3.2, Math.max(1.0, 1.0 + Math.max(hl, 0.0) / 45.0));
}

export function bandMpo(hl: number): number {
  return Math.min(110.0, Math.max(100.0, 100.0 + 0.12 * Math.max(hl - 20.0, 0.0)));
}

export function fitEar(
  hl: number[],
  ear: "left" | "right",
  name = "custom",
  options: Partial<NalNl2Options> = {},
): Fitting {
  const opts: NalNl2Options = { ...DEFAULT_NAL_NL2_OPTIONS, ...options };
  const base = nalRInsertionGain(hl);
  const unilateralBoost = opts.bilateral ? 0.0 : UNILATERAL_GAIN_OFFSET_DB;
  const bands: BandFit[] = AUDIOGRAM_FREQS.map((f, i) => {
    const expOffset = opts.experience === "new" ? NEW_USER_OFFSET_DB[i] : 0.0;
    const conv = Math.min(45.0, Math.max(base[i] - 2.0 + unilateralBoost + expOffset, 0.0));
    const cr = compressionRatio(hl[i]);
    const slope = 1.0 - 1.0 / cr;
    const g50 = Math.min(Math.max(conv + 15.0 * slope, 0.0), 45.0);
    const g80 = Math.min(Math.max(conv - 15.0 * slope, 0.0), 45.0);
    return {
      centre_hz: f,
      threshold_db_hl: hl[i],
      gain_soft_db: pyRound(g50, 2),
      gain_conv_db: pyRound(conv, 2),
      gain_loud_db: pyRound(g80, 2),
      compression_ratio: pyRound(cr, 2),
      kneepoint_db_spl: 50.0,
      expansion_threshold_db_spl: 40.0,
      mpo_db_spl: pyRound(bandMpo(hl[i]), 1),
    };
  });
  return { ear, audiogram: name, method: FITTING_METHOD, bands };
}

export function fitAudiogram(a: Audiogram, options: Partial<NalNl2Options> = {}): { left: Fitting; right: Fitting } {
  return { left: fitEar(a.left, "left", a.name, options), right: fitEar(a.right, "right", a.name, options) };
}

/** Static insertion gain for an input level, mirroring wdrc.gain_for_level(). */
export function gainForLevel(levelDbSpl: number, band: BandFit, expansionRatio = EXPANSION_RATIO): number {
  const L = levelDbSpl;
  const g50 = band.gain_soft_db;
  const g65 = band.gain_conv_db;
  const g80 = band.gain_loud_db;
  const knee = band.kneepoint_db_spl;
  const expThr = band.expansion_threshold_db_spl;
  let g: number;
  if (L < expThr) g = g50 - (expansionRatio - 1.0) * (expThr - L);
  else if (L <= knee) g = g50;
  else if (L <= 65.0) g = g50 + ((g65 - g50) * (L - 50.0)) / 15.0;
  else g = g65 + ((g80 - g65) * (L - 65.0)) / 15.0;
  const out = L + g;
  if (out > band.mpo_db_spl) g = band.mpo_db_spl - L;
  return g;
}

export function outputForLevel(levelDbSpl: number, band: BandFit, broadbandCeilingDbSpl: number): number {
  const out = levelDbSpl + gainForLevel(levelDbSpl, band);
  return Math.min(out, band.mpo_db_spl, broadbandCeilingDbSpl);
}

const BAND_KEYS = [
  "centre_hz",
  "threshold_db_hl",
  "gain_soft_db",
  "gain_conv_db",
  "gain_loud_db",
  "compression_ratio",
  "kneepoint_db_spl",
  "expansion_threshold_db_spl",
  "mpo_db_spl",
] as const;

export class FittingFormatError extends Error {
  constructor(message: string) {
    super(message);
    this.name = "FittingFormatError";
  }
}

export function parseFitting(data: unknown, ear: "left" | "right"): Fitting {
  if (!data || typeof data !== "object") throw new FittingFormatError(`fitting.${ear} must be an object`);
  const obj = data as Record<string, unknown>;
  if (!Array.isArray(obj.bands) || obj.bands.length !== 8) {
    throw new FittingFormatError(`fitting.${ear}.bands must have 8 bands`);
  }
  const bands = obj.bands.map((b, i) => {
    if (!b || typeof b !== "object") throw new FittingFormatError(`fitting.${ear}.bands[${i}] must be an object`);
    const band = { ...(b as Record<string, unknown>) } as BandFit;
    for (const k of BAND_KEYS) {
      if (k === "centre_hz" && band[k] === undefined) {
        band.centre_hz = AUDIOGRAM_FREQS[i];
        continue;
      }
      if (typeof band[k] !== "number" || !Number.isFinite(band[k] as number)) {
        throw new FittingFormatError(`fitting.${ear}.bands[${i}].${k} must be a number`);
      }
    }
    if (band.mpo_db_spl > 110) throw new FittingFormatError(`fitting.${ear}.bands[${i}].mpo_db_spl exceeds 110.0 dB SPL`);
    return band;
  });
  return {
    ...obj,
    ear: typeof obj.ear === "string" ? obj.ear : ear,
    audiogram: typeof obj.audiogram === "string" ? obj.audiogram : "custom",
    method: typeof obj.method === "string" ? obj.method : FITTING_METHOD,
    bands,
  };
}

/** Convert a fitting to the 0x0004 wire representation (attack/release are simulator defaults). */
export function fittingToWire(
  fitting: Fitting,
  ear: "left" | "right",
  operation: number,
  tableId: number,
  attackMs = DEFAULT_ATTACK_MS,
  releaseMs = DEFAULT_RELEASE_MS,
): FittingTableWire {
  return {
    operation,
    ear,
    tableId,
    expansionThresholdDbSpl: fitting.bands[0]?.expansion_threshold_db_spl ?? 40,
    bands: fitting.bands.map<FittingBandWire>((b) => ({
      gainSoftDb: b.gain_soft_db,
      gainConvDb: b.gain_conv_db,
      gainLoudDb: b.gain_loud_db,
      kneepointDbSpl: b.kneepoint_db_spl,
      compressionRatio: b.compression_ratio,
      attackMs,
      releaseMs,
      bandMpoDbSpl: b.mpo_db_spl,
    })),
  };
}

/** Merge a wire table read back from an ear into a fitting (keeps centre/threshold metadata). */
export function wireToFitting(wire: FittingTableWire, base: Fitting): Fitting {
  return {
    ...base,
    bands: base.bands.map((b, i) => ({
      ...b,
      gain_soft_db: wire.bands[i].gainSoftDb,
      gain_conv_db: wire.bands[i].gainConvDb,
      gain_loud_db: wire.bands[i].gainLoudDb,
      kneepoint_db_spl: wire.bands[i].kneepointDbSpl,
      compression_ratio: wire.bands[i].compressionRatio,
      mpo_db_spl: wire.bands[i].bandMpoDbSpl,
      expansion_threshold_db_spl: wire.expansionThresholdDbSpl,
    })),
  };
}
