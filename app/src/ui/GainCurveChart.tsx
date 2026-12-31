import { AUDIOGRAM_FREQS } from "../dsp/audiogram";
import type { Fitting } from "../dsp/fitting";
import { appliedCeiling, MAX_MPO_DB_SPL } from "../dsp/mpo";
import { fmtHz } from "./common";

export type GainEarMode = "left" | "right" | "both";

const W = 920;
const H = 300;
const M = { l: 52, r: 24, t: 18, b: 44 };
const PW = W - M.l - M.r;
const PH = H - M.t - M.b;
const G_MIN = 0;
const G_MAX = 45;

const xOf = (i: number) => M.l + ((i + 0.5) / AUDIOGRAM_FREQS.length) * PW;
const yOf = (db: number) => M.t + PH - ((Math.max(G_MIN, Math.min(G_MAX, db)) - G_MIN) / (G_MAX - G_MIN)) * PH;

function pathFor(values: number[]): string {
  return values.map((g, i) => (i === 0 ? "M" : "L") + xOf(i).toFixed(1) + " " + yOf(g).toFixed(1)).join(" ");
}

export function GainCurveChart({
  left,
  right,
  mpoLeft,
  mpoRight,
  mode,
}: {
  left: Fitting;
  right: Fitting;
  mpoLeft: number;
  mpoRight: number;
  mode: GainEarMode;
}) {
  const yTicks = [0, 5, 10, 15, 20, 25, 30, 35, 40, 45];
  const effLeft = appliedCeiling(mpoLeft, left.bands.map((b) => b.mpo_db_spl));
  const effRight = appliedCeiling(mpoRight, right.bands.map((b) => b.mpo_db_spl));

  const minHeadroom = (fit: Fitting, eff: number) =>
    Math.min(...fit.bands.map((b) => eff - (80 + b.gain_loud_db)));

  const hrLeft = minHeadroom(left, effLeft);
  const hrRight = minHeadroom(right, effRight);

  const renderEar = (fit: Fitting, side: "left" | "right", dashed: boolean) => {
    const dash = dashed ? "6 4" : undefined;
    const soft = fit.bands.map((b) => b.gain_soft_db);
    const conv = fit.bands.map((b) => b.gain_conv_db);
    const loud = fit.bands.map((b) => b.gain_loud_db);
    return (
      <g key={side} opacity={dashed ? 0.85 : 1}>
        <path d={pathFor(soft)} fill="none" stroke="var(--sol-accent-bright)" strokeWidth={2.2} strokeDasharray={dash} />
        <path d={pathFor(conv)} fill="none" stroke="var(--sol-accent)" strokeWidth={2.6} strokeDasharray={dash} />
        <path d={pathFor(loud)} fill="none" stroke="var(--sol-warning)" strokeWidth={2.2} strokeDasharray={dash} />
        {!dashed &&
          fit.bands.map((b, i) => (
            <g key={b.centre_hz}>
              <circle cx={xOf(i)} cy={yOf(b.gain_soft_db)} r={3.2} fill="var(--sol-accent-bright)" />
              <circle cx={xOf(i)} cy={yOf(b.gain_conv_db)} r={3.6} fill="var(--sol-accent)" />
              <circle cx={xOf(i)} cy={yOf(b.gain_loud_db)} r={3.2} fill="var(--sol-warning)" />
            </g>
          ))}
      </g>
    );
  };

  return (
    <div>
      <div className="gain-meta">
        <span>
          MPO L/R: <strong>{effLeft.toFixed(1)}</strong> / <strong>{effRight.toFixed(1)}</strong> dB SPL (max {MAX_MPO_DB_SPL.toFixed(0)})
        </span>
        <span>
          80 dB headroom:{" "}
          <strong>
            {mode === "left"
              ? hrLeft.toFixed(1)
              : mode === "right"
                ? hrRight.toFixed(1)
                : `${hrLeft.toFixed(1)} / ${hrRight.toFixed(1)}`}{" "}
            dB
          </strong>
        </span>
      </div>
      <svg
        className="chart"
        viewBox={"0 0 " + W + " " + H}
        role="img"
        aria-label="NAL-NL2 insertion gain curves across 250 Hz to 8 kHz for 50, 65, and 80 dB SPL inputs"
      >
        {yTicks.map((db) => (
          <g key={db}>
            <line x1={M.l} x2={M.l + PW} y1={yOf(db)} y2={yOf(db)} className="grid" />
            <text x={M.l - 8} y={yOf(db) + 4} textAnchor="end">
              {db}
            </text>
          </g>
        ))}
        {AUDIOGRAM_FREQS.map((f, i) => (
          <g key={f}>
            <line x1={xOf(i)} x2={xOf(i)} y1={M.t} y2={M.t + PH} className="grid" />
            <text x={xOf(i)} y={M.t + PH + 20} textAnchor="middle">
              {fmtHz(f)}
            </text>
          </g>
        ))}
        <rect x={M.l} y={M.t} width={PW} height={PH} fill="none" className="axis" />
        <text className="axis-title" x={M.l + PW / 2} y={H - 6} textAnchor="middle">
          FREQUENCY (HZ)
        </text>
        <text className="axis-title" transform={"translate(14 " + (M.t + PH / 2) + ") rotate(-90)"} textAnchor="middle">
          INSERTION GAIN (DB)
        </text>

        {(mode === "left" || mode === "both") && renderEar(left, "left", false)}
        {(mode === "right" || mode === "both") && renderEar(right, "right", mode === "both")}
      </svg>
      <div className="legend" style={{ marginTop: 8 }}>
        <span>
          <i className="g50" /> 50 dB SPL (Soft)
        </span>
        <span>
          <i className="g65" /> 65 dB SPL (Conv.)
        </span>
        <span>
          <i className="g80" /> 80 dB SPL (Loud)
        </span>
        {mode === "both" && <span style={{ marginLeft: "auto" }}>Solid = Left · Dashed = Right</span>}
      </div>
    </div>
  );
}
