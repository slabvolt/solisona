import { AUDIOGRAM_FLOAT_KEYS, pyJsonDumps } from "./pyjson";
/**
 * Audiogram model, clinical presets, WHO/PTA-4 summary, and JSON/CSV import/export,
 * matching sim/dsp/solisona_dsp/audiogram.py (load_audiogram / save_audiogram) exactly.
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
  "moderate-flat": {
    name: "moderate-flat",
    left: [45, 50, 50, 55, 55, 55, 60, 60],
    right: [45, 50, 50, 55, 55, 55, 60, 60],
  },
  "hf-noise-induced": {
    name: "hf-noise-induced",
    left: [10, 10, 15, 20, 45, 65, 55, 35],
    right: [10, 10, 15, 25, 50, 70, 55, 40],
  },
  asymmetric: {
    name: "asymmetric",
    left: [15, 20, 20, 25, 30, 35, 40, 45],
    right: [35, 45, 55, 65, 70, 75, 80, 80],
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

export const PRESET_LABELS: Record<string, string> = {
  "mild-sloping-hf": "Mild-Mod Ski-Slope",
  "moderate-flat": "Moderate Bilateral Flat",
  "hf-noise-induced": "HF Noise-Induced",
  asymmetric: "Asymmetric",
  "moderate-cookie-bite": "Cookie-Bite",
  "flat-normal": "Flat / Normal",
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

/** Export audiogram as standard 3-column CSV (frequency_hz,left_db_hl,right_db_hl). */
export function serializeAudiogramCsv(a: Audiogram): string {
  const lines = ["frequency_hz,left_db_hl,right_db_hl"];
  for (let i = 0; i < AUDIOGRAM_FREQS.length; i++) {
    lines.push(`${AUDIOGRAM_FREQS[i]},${a.left[i]},${a.right[i]}`);
  }
  return lines.join("\n") + "\n";
}

/**
 * Parse a 3-column audiogram CSV (frequency_hz,left_db_hl,right_db_hl).
 * Supports UTF-8 BOM, CRLF/LF line endings, and optional comment lines starting with #.
 */
export function parseAudiogramCsv(text: string, fallbackName = "csv-import"): Audiogram {
  const cleaned = text.replace(/^\uFEFF/, "").trim();
  if (!cleaned) throw new AudiogramFormatError("CSV file is empty");
  const rawLines = cleaned
    .split(/\r?\n/)
    .map((l) => l.trim())
    .filter((l) => l.length > 0 && !l.startsWith("#"));
  if (rawLines.length < AUDIOGRAM_FREQS.length) {
    throw new AudiogramFormatError(`CSV must contain all ${AUDIOGRAM_FREQS.length} standard frequencies (${AUDIOGRAM_FREQS.join(", ")} Hz)`);
  }
  // Skip header row if first cell is not a number
  let start = 0;
  const firstCols = rawLines[0].split(/[,;\t]/).map((c) => c.trim());
  if (!Number.isFinite(Number(firstCols[0]))) start = 1;

  const byFreq = new Map<number, { left: number; right: number }>();
  for (let r = start; r < rawLines.length; r++) {
    const cols = rawLines[r].split(/[,;\t]/).map((c) => c.trim());
    if (cols.length < 3) throw new AudiogramFormatError(`CSV row ${r + 1} needs 3 columns: frequency_hz,left_db_hl,right_db_hl`);
    const hz = Number(cols[0]);
    const left = Number(cols[1]);
    const right = Number(cols[2]);
    if (!Number.isFinite(hz) || !Number.isFinite(left) || !Number.isFinite(right)) {
      throw new AudiogramFormatError(`CSV row ${r + 1} contains a non-numeric value`);
    }
    byFreq.set(hz, { left, right });
  }

  const left: number[] = [];
  const right: number[] = [];
  for (const f of AUDIOGRAM_FREQS) {
    const row = byFreq.get(f);
    if (!row) throw new AudiogramFormatError(`CSV is missing threshold for ${f} Hz`);
    left.push(row.left);
    right.push(row.right);
  }
  return {
    name: fallbackName.replace(/\.csv$/i, "") || "csv-import",
    left: checkThresholds(left, "left_db_hl"),
    right: checkThresholds(right, "right_db_hl"),
  };
}

export function clampThreshold(dbHl: number): number {
  if (!Number.isFinite(dbHl)) return 0;
  return Math.max(AUDIOGRAM_MIN_DB_HL, Math.min(AUDIOGRAM_MAX_DB_HL, dbHl));
}

/** Pure-Tone Average (PTA-4): mean of 500, 1000, 2000, and 4000 Hz thresholds. */
export function computePta4(thresholds: readonly number[]): number {
  const sum = thresholds[1] + thresholds[2] + thresholds[3] + thresholds[5];
  return Math.round((sum / 4) * 10) / 10;
}

/** WHO (2021) degree-of-hearing-loss classification from PTA-4. */
export function whoHearingGrade(pta4: number): { grade: string; range: string } {
  if (pta4 < 20) return { grade: "Normal", range: "< 20 dB HL" };
  if (pta4 < 35) return { grade: "Mild", range: "20 to 34 dB HL" };
  if (pta4 < 50) return { grade: "Moderate", range: "35 to 49 dB HL" };
  if (pta4 < 65) return { grade: "Moderately severe", range: "50 to 64 dB HL" };
  if (pta4 < 80) return { grade: "Severe", range: "65 to 79 dB HL" };
  return { grade: "Profound", range: "≥ 80 dB HL" };
}

/**
 * Clinical red-flag check (AAA/ASHA): > 10 dB interaural difference at >= 2 frequencies
 * warrants an audiological / ENT workup.
 */
export function checkInterauralAsymmetry(a: Audiogram): { asymmetric: boolean; frequenciesHz: number[]; maxDiffDb: number } {
  const frequenciesHz: number[] = [];
  let maxDiffDb = 0;
  for (let i = 0; i < AUDIOGRAM_FREQS.length; i++) {
    const diff = Math.abs(a.left[i] - a.right[i]);
    if (diff > maxDiffDb) maxDiffDb = diff;
    if (diff > 10) frequenciesHz.push(AUDIOGRAM_FREQS[i]);
  }
  return { asymmetric: frequenciesHz.length >= 2, frequenciesHz, maxDiffDb };
}
