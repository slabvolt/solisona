/**
 * MPO safety ceiling rules, matching sim/dsp/solisona_dsp/mpo.py and
 * docs/ble-gatt-spec.md section 3.4.
 */
export const DEFAULT_MPO_DB_SPL = 100.0;
export const MAX_MPO_DB_SPL = 110.0;
export const MIN_MPO_DB_SPL = 60.0;

export type MpoCheck =
  | { ok: true; value: number }
  | { ok: false; value: number; reason: string; code: 0x80 | 0x84 };

/** Validate a requested ceiling. Values above 110.0 dB SPL are rejected, never sent. */
export function checkMpo(value: number): MpoCheck {
  if (!Number.isFinite(value)) return { ok: false, value, reason: "MPO ceiling must be a finite number", code: 0x84 };
  const v = Math.round(value * 10) / 10;
  if (v > MAX_MPO_DB_SPL) {
    return { ok: false, value: v, reason: `${v.toFixed(1)} dB SPL is above the ${MAX_MPO_DB_SPL.toFixed(1)} dB SPL research maximum`, code: 0x80 };
  }
  if (v < MIN_MPO_DB_SPL) {
    return { ok: false, value: v, reason: `${v.toFixed(1)} dB SPL is below the ${MIN_MPO_DB_SPL.toFixed(1)} dB SPL floor`, code: 0x84 };
  }
  return { ok: true, value: v };
}

/** Hard clamp used by sliders and imported values: result is always within 60.0..110.0 dB SPL. */
export function clampMpo(value: number): number {
  if (!Number.isFinite(value)) return DEFAULT_MPO_DB_SPL;
  return Math.round(Math.min(MAX_MPO_DB_SPL, Math.max(MIN_MPO_DB_SPL, value)) * 10) / 10;
}

/** How many confirmations the app requires before writing a new ceiling. */
export function confirmationsRequired(current: number, next: number): 1 | 2 {
  if (next > current || next > DEFAULT_MPO_DB_SPL) return 2;
  return 1;
}

/** Broadband ceiling actually applied: lower of the user ceiling and the lowest per-band MPO. */
export function appliedCeiling(userCeiling: number, bandMpos: number[]): number {
  return Math.min(userCeiling, ...bandMpos);
}
