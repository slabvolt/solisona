import { AUDIOGRAM_FLOAT_KEYS, pyJsonDumps } from "./pyjson";
/**
 * Audiogram model and JSON import/export, matching
 * sim/dsp/solisona_dsp/audiogram.py (load_audiogram / save_audiogram) exactly.
 */

export const AUDIOGRAM_FREQS = [250, 500, 1000, 2000, 3000, 4000, 6000, 8000] as const;
export const AUDIOGRAM_MIN_DB_HL = -10;
export const AUDIOGRAM_MAX_DB_HL = 120;

export interface AudiogramJson {
  name: string;
  frequencies_hz: number[];
  left_db_hl: number[];
  right_db_hl: number[];
  [key: string]: unknown;
}

export interface Audiogram {
  name: string;
  left: number[];
  right: number[];
  /** Unknown top-level fields, kept so a round trip does not drop them. */
  extra?: Record<string, unknown>;
}

export class AudiogramFormatError extends Error {
  constructor(message: string) {
    super(message);
    this.name = "AudiogramFormatError";
  }
}

export const PRESETS: Record<string, Audiogram> = {
  "mild-sloping-hf": {
    name: "mild-sloping-hf",
    left: [15, 20, 25, 35, 45, 55, 60, 65],
    right: [15, 20, 25, 40, 50, 55, 65, 70],
  },
  "moderate-cookie-bite": {
    name: "moderate-cookie-bite",
    left: [25, 40, 55, 60, 55, 45, 35, 30],
    right: [25, 45, 55, 60, 55, 40, 35, 30],
  },
  "flat-normal": {
    name: "flat-normal",
    left: [10, 10, 10, 10, 10, 10, 10, 10],
    right: [10, 10, 10, 10, 10, 10, 10, 10],
  },
};

export function cloneAudiogram(a: Audiogram): Audiogram {
  return { name: a.name, left: [...a.left], right: [...a.right], extra: a.extra ? { ...a.extra } : undefined };
}

function checkThresholds(values: unknown, key: string): number[] {
  if (!Array.isArray(values) || values.length !== AUDIOGRAM_FREQS.length) {
    throw new AudiogramFormatError(`${key} must be a list of ${AUDIOGRAM_FREQS.length} thresholds`);
  }
  return values.map((v, i) => {
    const n = typeof v === "number" ? v : NaN;
    if (!Number.isFinite(n)) throw new AudiogramFormatError(`${key}[${i}] is not a number`);
    if (n < AUDIOGRAM_MIN_DB_HL || n > AUDIOGRAM_MAX_DB_HL) {
      throw new AudiogramFormatError(`${key}[${i}] = ${n} dB HL is outside ${AUDIOGRAM_MIN_DB_HL} to ${AUDIOGRAM_MAX_DB_HL} dB HL`);
    }
    return n;
  });
}

/**
 * Parse an audiogram object. Same rules as load_audiogram(): frequencies_hz is
 * optional, but if present it must be exactly the eight standard frequencies.
 */
export function parseAudiogramObject(data: unknown, fallbackName = "custom"): Audiogram {
  if (!data || typeof data !== "object" || Array.isArray(data)) {
    throw new AudiogramFormatError("audiogram must be a JSON object");
  }
  const obj = data as Record<string, unknown>;
  if ("frequencies_hz" in obj && obj.frequencies_hz !== undefined) {
    const f = obj.frequencies_hz;
    const ok =
      Array.isArray(f) &&
      f.length === AUDIOGRAM_FREQS.length &&
      f.every((x, i) => Number(x) === AUDIOGRAM_FREQS[i]);
    if (!ok) throw new AudiogramFormatError(`frequencies_hz must be [${AUDIOGRAM_FREQS.join(", ")}]`);
  }
  if (!("left_db_hl" in obj) || !("right_db_hl" in obj)) {
    throw new AudiogramFormatError("audiogram needs left_db_hl and right_db_hl");
  }
  const extra: Record<string, unknown> = {};
  for (const [k, v] of Object.entries(obj)) {
    if (!["name", "frequencies_hz", "left_db_hl", "right_db_hl"].includes(k)) extra[k] = v;
  }
  return {
    name: typeof obj.name === "string" ? obj.name : fallbackName,
    left: checkThresholds(obj.left_db_hl, "left_db_hl"),
    right: checkThresholds(obj.right_db_hl, "right_db_hl"),
    extra: Object.keys(extra).length ? extra : undefined,
  };
}

export function audiogramToJson(a: Audiogram): AudiogramJson {
  return {
    ...(a.extra ?? {}),
    name: a.name,
    frequencies_hz: [...AUDIOGRAM_FREQS],
    left_db_hl: a.left.map((v) => Number(v)),
    right_db_hl: a.right.map((v) => Number(v)),
  };
}

/** Same text layout as save_audiogram(): json.dumps(indent=2) plus a newline. */
export function serializeAudiogram(a: Audiogram): string {
  return pyJsonDumps(audiogramToJson(a), AUDIOGRAM_FLOAT_KEYS);
}

export function clampThreshold(dbHl: number): number {
  if (!Number.isFinite(dbHl)) return 0;
  return Math.max(AUDIOGRAM_MIN_DB_HL, Math.min(AUDIOGRAM_MAX_DB_HL, dbHl));
}
