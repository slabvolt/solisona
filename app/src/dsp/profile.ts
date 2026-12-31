import { PROFILE_FLOAT_KEYS, pyJsonDumps } from "./pyjson";
/**
 * Local profile format "solisona.profile" v2 (docs/companion-app.md section 4).
 * The audiogram object is exactly the sim/dsp preset format. A bare audiogram
 * file (sim/dsp/presets/*.json) and a bare fitting file (sim/dsp/output/fitting.json)
 * are also accepted on import.
 */
import { audiogramToJson, parseAudiogramCsv, parseAudiogramObject, AudiogramFormatError, type Audiogram } from "./audiogram";
import {
  computeFullFitting,
  createDefaultSafetyState,
  DEFAULT_ACCLIMATISATION_STATE,
  DEFAULT_FINE_TUNE_STATE,
  parseAcclimatisationState,
  parseFineTuneState,
  parseSafetyState,
  type AcclimatisationState,
  type FineTune2DState,
  type SafetyEligibilityState,
} from "./acclimatisation";
import { DEFAULT_NAL_NL2_OPTIONS, fitAudiogram, parseFitting, type Fitting, type NalNl2Options } from "./fitting";
import { checkMpo, DEFAULT_MPO_DB_SPL } from "./mpo";

export const PROFILE_SCHEMA = "solisona.profile";
export const PROFILE_SCHEMA_VERSION = 2;

export interface StreamBlendProfile {
  mode: number;
  blend_pct: number;
  auto_duck: boolean;
  duck_db: number;
  release_ms: number;
  attack_ms: number;
  rule_calls: number;
  rule_media: number;
  rule_notifications: number;
  short_sound_ms: number;
}

export interface ComfortProfile {
  wind_mode: boolean;
  own_voice: boolean;
  masker_mode: number;
  masker_level: number;
  tap_double: number;
  tap_triple: number;
}

export const DEFAULT_STREAM_BLEND_PROFILE: StreamBlendProfile = {
  mode: 1,
  blend_pct: 50,
  auto_duck: true,
  duck_db: 6,
  release_ms: 200,
  attack_ms: 50,
  rule_calls: 0,
  rule_media: 0,
  rule_notifications: 4,
  short_sound_ms: 1500,
};

export const DEFAULT_COMFORT_PROFILE: ComfortProfile = {
  wind_mode: false,
  own_voice: false,
  masker_mode: 0,
  masker_level: 20,
  tap_double: 1,
  tap_triple: 1,
};

export interface MpoState {
  user_ceiling_db_spl: number;
  applied_ceiling_db_spl: number;
}

export interface CalibrationRecord {
  coupler: string;
  coupler_offset_db: number | null;
  measured_peak_db_spl: number | null;
  ceiling_checked_db_spl: number | null;
  date: string | null;
  valid: boolean;
  [key: string]: unknown;
}

export interface Profile {
  schema: typeof PROFILE_SCHEMA;
  schema_version: number;
  profile_name: string;
  created: string;
  audiogram: Audiogram;
  fitting: { left: Fitting; right: Fitting };
  mpo: { left: MpoState; right: MpoState };
  presets: unknown[];
  calibration: { left: CalibrationRecord; right: CalibrationRecord };
  stream_blend: StreamBlendProfile;
  comfort: ComfortProfile;
  fitting_options?: NalNl2Options;
  acclimatisation?: AcclimatisationState;
  fine_tune?: FineTune2DState;
  safety?: SafetyEligibilityState;
  extra?: Record<string, unknown>;
}

export type ImportKind = "profile" | "audiogram" | "fitting";

export interface ImportResult {
  kind: ImportKind;
  profile: Profile;
  notes: string[];
}

export class ProfileFormatError extends Error {
  constructor(message: string) {
    super(message);
    this.name = "ProfileFormatError";
  }
}

export const DEFAULT_PRESETS = [
  { id: 0, name: "Quiet", beamformer: "omni", feedback_suppressor: true, bt_blend_pct: 0, tilt_db: { bass: 0, speech: 0, treble: 0 } },
  { id: 1, name: "Restaurant", beamformer: "cardioid", feedback_suppressor: true, bt_blend_pct: 0, tilt_db: { bass: 0, speech: 0, treble: 0 } },
  { id: 2, name: "Music", beamformer: "omni", feedback_suppressor: true, bt_blend_pct: 50, tilt_db: { bass: 0, speech: 0, treble: 0 } },
  { id: 3, name: "Calls/Stream", beamformer: "omni", feedback_suppressor: true, bt_blend_pct: 70, tilt_db: { bass: 0, speech: 0, treble: 0 } },
];

function emptyCalibration(): CalibrationRecord {
  return { coupler: "IEC 711 clone", coupler_offset_db: null, measured_peak_db_spl: null, ceiling_checked_db_spl: null, date: null, valid: false };
}

/** ISO 8601 local timestamp with offset, e.g. 2026-12-28T08:00:00+02:00. */
export function localIsoTimestamp(d = new Date()): string {
  const pad = (n: number) => String(Math.abs(n)).padStart(2, "0");
  const off = -d.getTimezoneOffset();
  const sign = off >= 0 ? "+" : "-";
  return (
    `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}T${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}` +
    `${sign}${pad(Math.trunc(off / 60))}:${pad(off % 60)}`
  );
}

export function createProfile(audiogram: Audiogram, name = "daily"): Profile {
  const fitting = fitAudiogram(audiogram);
  const applied = (f: Fitting) => Math.min(DEFAULT_MPO_DB_SPL, ...f.bands.map((b) => b.mpo_db_spl));
  return {
    schema: PROFILE_SCHEMA,
    schema_version: PROFILE_SCHEMA_VERSION,
    profile_name: name,
    created: localIsoTimestamp(),
    audiogram,
    fitting,
    mpo: {
      left: { user_ceiling_db_spl: DEFAULT_MPO_DB_SPL, applied_ceiling_db_spl: applied(fitting.left) },
      right: { user_ceiling_db_spl: DEFAULT_MPO_DB_SPL, applied_ceiling_db_spl: applied(fitting.right) },
    },
    presets: DEFAULT_PRESETS,
    calibration: { left: emptyCalibration(), right: emptyCalibration() },
    stream_blend: { ...DEFAULT_STREAM_BLEND_PROFILE },
    comfort: { ...DEFAULT_COMFORT_PROFILE },
    fitting_options: { ...DEFAULT_NAL_NL2_OPTIONS },
    acclimatisation: { ...DEFAULT_ACCLIMATISATION_STATE },
    fine_tune: { ...DEFAULT_FINE_TUNE_STATE },
    safety: createDefaultSafetyState(),
  };
}

function parseMpo(data: unknown, side: "left" | "right", fitting: Fitting): MpoState {
  const fallback = { user_ceiling_db_spl: DEFAULT_MPO_DB_SPL, applied_ceiling_db_spl: Math.min(DEFAULT_MPO_DB_SPL, ...fitting.bands.map((b) => b.mpo_db_spl)) };
  if (!data || typeof data !== "object") return fallback;
  const o = data as Record<string, unknown>;
  const user = typeof o.user_ceiling_db_spl === "number" ? o.user_ceiling_db_spl : DEFAULT_MPO_DB_SPL;
  const chk = checkMpo(user);
  if (!chk.ok && chk.code === 0x80) throw new ProfileFormatError(`mpo.${side}.user_ceiling_db_spl: ${chk.reason}`);
  const applied = typeof o.applied_ceiling_db_spl === "number" ? o.applied_ceiling_db_spl : fallback.applied_ceiling_db_spl;
  if (applied > 110) throw new ProfileFormatError(`mpo.${side}.applied_ceiling_db_spl exceeds 110.0 dB SPL`);
  return { user_ceiling_db_spl: user, applied_ceiling_db_spl: applied };
}

function parseCalibration(data: unknown): CalibrationRecord {
  if (!data || typeof data !== "object") return emptyCalibration();
  return { ...emptyCalibration(), ...(data as Record<string, unknown>) };
}

function clampInt(val: unknown, fallback: number, min: number, max: number, name: string): number {
  if (val === undefined || val === null) return fallback;
  if (typeof val !== "number" || !Number.isFinite(val)) throw new ProfileFormatError(`${name} must be a number`);
  if (val < min || val > max) throw new ProfileFormatError(`${name} (${val}) out of range [${min}..${max}]`);
  return Math.round(val);
}

function parseStreamBlend(data: unknown): StreamBlendProfile {
  if (!data || typeof data !== "object") return { ...DEFAULT_STREAM_BLEND_PROFILE };
  const o = data as Record<string, unknown>;
  return {
    mode: clampInt(o.mode, DEFAULT_STREAM_BLEND_PROFILE.mode, 0, 2, "stream_blend.mode"),
    blend_pct: clampInt(o.blend_pct, DEFAULT_STREAM_BLEND_PROFILE.blend_pct, 0, 100, "stream_blend.blend_pct"),
    auto_duck: typeof o.auto_duck === "boolean" ? o.auto_duck : DEFAULT_STREAM_BLEND_PROFILE.auto_duck,
    duck_db: clampInt(o.duck_db, DEFAULT_STREAM_BLEND_PROFILE.duck_db, 0, 12, "stream_blend.duck_db"),
    release_ms: clampInt(o.release_ms, DEFAULT_STREAM_BLEND_PROFILE.release_ms, 100, 1000, "stream_blend.release_ms"),
    attack_ms: clampInt(o.attack_ms, DEFAULT_STREAM_BLEND_PROFILE.attack_ms, 10, 500, "stream_blend.attack_ms"),
    rule_calls: clampInt(o.rule_calls, DEFAULT_STREAM_BLEND_PROFILE.rule_calls, 0, 4, "stream_blend.rule_calls"),
    rule_media: clampInt(o.rule_media, DEFAULT_STREAM_BLEND_PROFILE.rule_media, 0, 4, "stream_blend.rule_media"),
    rule_notifications: clampInt(o.rule_notifications, DEFAULT_STREAM_BLEND_PROFILE.rule_notifications, 0, 4, "stream_blend.rule_notifications"),
    short_sound_ms: clampInt(o.short_sound_ms, DEFAULT_STREAM_BLEND_PROFILE.short_sound_ms, 200, 5000, "stream_blend.short_sound_ms"),
  };
}

function parseComfort(data: unknown): ComfortProfile {
  if (!data || typeof data !== "object") return { ...DEFAULT_COMFORT_PROFILE };
  const o = data as Record<string, unknown>;
  return {
    wind_mode: typeof o.wind_mode === "boolean" ? o.wind_mode : DEFAULT_COMFORT_PROFILE.wind_mode,
    own_voice: typeof o.own_voice === "boolean" ? o.own_voice : DEFAULT_COMFORT_PROFILE.own_voice,
    masker_mode: clampInt(o.masker_mode, DEFAULT_COMFORT_PROFILE.masker_mode, 0, 3, "comfort.masker_mode"),
    masker_level: clampInt(o.masker_level, DEFAULT_COMFORT_PROFILE.masker_level, 0, 100, "comfort.masker_level"),
    tap_double: clampInt(o.tap_double, DEFAULT_COMFORT_PROFILE.tap_double, 0, 4, "comfort.tap_double"),
    tap_triple: clampInt(o.tap_triple, DEFAULT_COMFORT_PROFILE.tap_triple, 0, 4, "comfort.tap_triple"),
  };
}

export function importJsonText(text: string, current?: Profile): ImportResult {
  let data: unknown;
  try {
    data = JSON.parse(text);
  } catch (e) {
    throw new ProfileFormatError("The file is not valid JSON.");
  }
  if (!data || typeof data !== "object" || Array.isArray(data)) throw new ProfileFormatError("Expected a JSON object.");
  const obj = data as Record<string, unknown>;
  const notes: string[] = [];

  // 1. Full profile
  if (obj.schema === PROFILE_SCHEMA || "schema_version" in obj) {
    if (obj.schema !== undefined && obj.schema !== PROFILE_SCHEMA) throw new ProfileFormatError(`Unknown schema "${String(obj.schema)}".`);
    if (obj.schema_version !== 1 && obj.schema_version !== PROFILE_SCHEMA_VERSION) {
      throw new ProfileFormatError(`Unsupported schema_version ${String(obj.schema_version)}; this app reads version 1 or ${PROFILE_SCHEMA_VERSION}.`);
    }
    let audiogram: Audiogram;
    try {
      audiogram = parseAudiogramObject(obj.audiogram, "imported");
    } catch (e) {
      throw new ProfileFormatError(e instanceof AudiogramFormatError ? e.message : String(e));
    }
    const fObj = (obj.fitting ?? {}) as Record<string, unknown>;
    const foRaw = (obj.fitting_options ?? {}) as Record<string, unknown>;
    const fitting_options: NalNl2Options = {
      bilateral: typeof foRaw.bilateral === "boolean" ? foRaw.bilateral : DEFAULT_NAL_NL2_OPTIONS.bilateral,
      experience: foRaw.experience === "new" ? "new" : "experienced",
    };
    const acclimatisation = parseAcclimatisationState(obj.acclimatisation);
    const fine_tune = parseFineTuneState(obj.fine_tune);
    const safety = obj.safety ? parseSafetyState(obj.safety) : current?.safety ? parseSafetyState(current.safety) : createDefaultSafetyState();

    const computed = computeFullFitting(audiogram, fitting_options, acclimatisation, fine_tune);
    const left = fObj.left ? parseFitting(fObj.left, "left") : computed.left;
    const right = fObj.right ? parseFitting(fObj.right, "right") : computed.right;
    if (!fObj.left || !fObj.right) notes.push("Fitting was missing, so it was recomputed from the audiogram.");
    const mpoObj = (obj.mpo ?? {}) as Record<string, unknown>;
    const calObj = (obj.calibration ?? {}) as Record<string, unknown>;
    const known = [
      "schema",
      "schema_version",
      "profile_name",
      "created",
      "audiogram",
      "fitting",
      "mpo",
      "presets",
      "calibration",
      "stream_blend",
      "comfort",
      "fitting_options",
      "acclimatisation",
      "fine_tune",
      "safety",
    ];
    const extra: Record<string, unknown> = {};
    for (const [k, v] of Object.entries(obj)) if (!known.includes(k)) extra[k] = v;
    return {
      kind: "profile",
      notes,
      profile: {
        schema: PROFILE_SCHEMA,
        schema_version: PROFILE_SCHEMA_VERSION,
        profile_name: typeof obj.profile_name === "string" ? obj.profile_name : "imported",
        created: typeof obj.created === "string" ? obj.created : localIsoTimestamp(),
        audiogram,
        fitting: { left, right },
        mpo: { left: parseMpo(mpoObj.left, "left", left), right: parseMpo(mpoObj.right, "right", right) },
        presets: Array.isArray(obj.presets) ? obj.presets : DEFAULT_PRESETS,
        calibration: { left: parseCalibration(calObj.left), right: parseCalibration(calObj.right) },
        stream_blend: parseStreamBlend(obj.stream_blend),
        comfort: parseComfort(obj.comfort),
        fitting_options,
        acclimatisation,
        fine_tune,
        safety,
        extra: Object.keys(extra).length ? extra : undefined,
      },
    };
  }

  // 2. Bare audiogram (sim/dsp/presets/*.json)
  if ("left_db_hl" in obj || "right_db_hl" in obj) {
    const audiogram = parseAudiogramObject(obj, "imported");
    const p = createProfile(audiogram, current?.profile_name ?? "daily");
    if (current) {
      p.mpo = current.mpo;
      p.calibration = current.calibration;
      p.presets = current.presets;
      p.stream_blend = current.stream_blend ?? { ...DEFAULT_STREAM_BLEND_PROFILE };
      p.comfort = current.comfort ?? { ...DEFAULT_COMFORT_PROFILE };
      p.fitting_options = current.fitting_options ?? { ...DEFAULT_NAL_NL2_OPTIONS };
      p.acclimatisation = current.acclimatisation ?? { ...DEFAULT_ACCLIMATISATION_STATE };
      p.fine_tune = current.fine_tune ?? { ...DEFAULT_FINE_TUNE_STATE };
      p.safety = current.safety ?? createDefaultSafetyState();
      p.fitting = computeFullFitting(audiogram, p.fitting_options, p.acclimatisation, p.fine_tune);
    }
    notes.push("Imported a sim/dsp audiogram; the fitting was computed with the open research fitter.");
    return { kind: "audiogram", profile: p, notes };
  }

  // 3. Bare fitting (sim/dsp/output/fitting.json)
  if (obj.left && obj.right && typeof obj.left === "object" && "bands" in (obj.left as object)) {
    const left = parseFitting(obj.left, "left");
    const right = parseFitting(obj.right, "right");
    const base = current ?? createProfile({ name: left.audiogram, left: left.bands.map((b) => b.threshold_db_hl), right: right.bands.map((b) => b.threshold_db_hl) });
    notes.push("Imported a sim/dsp fitting table; the audiogram was kept from the current profile.");
    return { kind: "fitting", profile: { ...base, fitting: { left, right } }, notes };
  }

  throw new ProfileFormatError("Unrecognised file. Expected a solisona.profile, a sim/dsp audiogram preset, or a sim/dsp fitting.json.");
}

export function profileToJson(p: Profile): Record<string, unknown> {
  return {
    ...(p.extra ?? {}),
    schema: PROFILE_SCHEMA,
    schema_version: PROFILE_SCHEMA_VERSION,
    profile_name: p.profile_name,
    created: p.created,
    audiogram: audiogramToJson(p.audiogram),
    fitting: p.fitting,
    mpo: p.mpo,
    presets: p.presets,
    calibration: p.calibration,
    stream_blend: p.stream_blend ?? DEFAULT_STREAM_BLEND_PROFILE,
    comfort: p.comfort ?? DEFAULT_COMFORT_PROFILE,
    ...(p.fitting_options ? { fitting_options: p.fitting_options } : {}),
    ...(p.acclimatisation ? { acclimatisation: p.acclimatisation } : {}),
    ...(p.fine_tune ? { fine_tune: p.fine_tune } : {}),
    ...(p.safety ? { safety: p.safety } : {}),
  };
}

/** Import either a JSON profile/audiogram/fitting or a 3-column audiogram CSV. */
export function importAudiogramOrProfileText(text: string, current?: Profile, fileName = "import"): ImportResult {
  const trimmed = text.replace(/^\uFEFF/, "").trim();
  const isCsv = fileName.toLowerCase().endsWith(".csv") || (!trimmed.startsWith("{") && !trimmed.startsWith("["));
  if (isCsv) {
    try {
      const audiogram = parseAudiogramCsv(text, fileName);
      const opts = current?.fitting_options ?? DEFAULT_NAL_NL2_OPTIONS;
      const acclim = current?.acclimatisation ?? DEFAULT_ACCLIMATISATION_STATE;
      const fineTune = current?.fine_tune ?? DEFAULT_FINE_TUNE_STATE;
      const p = createProfile(audiogram, current?.profile_name ?? "daily");
      p.fitting = computeFullFitting(audiogram, opts, acclim, fineTune);
      p.fitting_options = { ...opts };
      p.acclimatisation = { ...acclim };
      p.fine_tune = { ...fineTune };
      if (current) {
        p.mpo = current.mpo;
        p.calibration = current.calibration;
        p.presets = current.presets;
        p.stream_blend = current.stream_blend ?? { ...DEFAULT_STREAM_BLEND_PROFILE };
        p.comfort = current.comfort ?? { ...DEFAULT_COMFORT_PROFILE };
        p.safety = current.safety ?? createDefaultSafetyState();
      }
      return {
        kind: "audiogram",
        profile: p,
        notes: ["Imported a CSV audiogram; 8-band NAL-NL2 targets were computed from the thresholds."],
      };
    } catch (e) {
      throw new ProfileFormatError(e instanceof AudiogramFormatError ? e.message : String(e));
    }
  }
  return importJsonText(text, current);
}

export function serializeProfile(p: Profile): string {
  return pyJsonDumps(profileToJson(p), PROFILE_FLOAT_KEYS);
}
