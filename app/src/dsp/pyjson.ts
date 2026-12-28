/**
 * Serialise JSON the way Python's json.dumps(obj, indent=2) does for the
 * sim/dsp files: keys listed in floatKeys hold Python floats, so integral
 * values are written as 15.0 rather than 15.
 */
export const AUDIOGRAM_FLOAT_KEYS = new Set(["left_db_hl", "right_db_hl"]);
export const PROFILE_FLOAT_KEYS = new Set([
  ...AUDIOGRAM_FLOAT_KEYS,
  "centre_hz",
  "threshold_db_hl",
  "gain_soft_db",
  "gain_conv_db",
  "gain_loud_db",
  "compression_ratio",
  "kneepoint_db_spl",
  "expansion_threshold_db_spl",
  "mpo_db_spl",
  "user_ceiling_db_spl",
  "applied_ceiling_db_spl",
]);

function pyFloat(n: number): string {
  if (!Number.isFinite(n)) return "null";
  return Number.isInteger(n) ? n.toFixed(1) : String(n);
}

function dump(value: unknown, floatKeys: Set<string>, indent: number, asFloat: boolean): string {
  const pad = "  ".repeat(indent);
  const padIn = "  ".repeat(indent + 1);
  if (value === null || value === undefined) return "null";
  if (typeof value === "number") return asFloat ? pyFloat(value) : JSON.stringify(value);
  if (typeof value === "string" || typeof value === "boolean") return JSON.stringify(value);
  if (Array.isArray(value)) {
    if (value.length === 0) return "[]";
    return "[\n" + value.map((v) => padIn + dump(v, floatKeys, indent + 1, asFloat)).join(",\n") + "\n" + pad + "]";
  }
  if (typeof value === "object") {
    const entries = Object.entries(value as Record<string, unknown>);
    if (entries.length === 0) return "{}";
    return (
      "{\n" +
      entries.map(([k, v]) => padIn + JSON.stringify(k) + ": " + dump(v, floatKeys, indent + 1, floatKeys.has(k))).join(",\n") +
      "\n" +
      pad +
      "}"
    );
  }
  return "null";
}

export function pyJsonDumps(value: unknown, floatKeys: Set<string>): string {
  return dump(value, floatKeys, 0, false) + "\n";
}
