import type { BandFit } from "../dsp/fitting";
import { outputForLevel } from "../dsp/fitting";

const W = 560;
const H = 400;
const M = { l: 48, r: 18, t: 16, b: 42 };
const PW = W - M.l - M.r;
const PH = H - M.t - M.b;
const IN_MIN = 20;
const IN_MAX = 100;
const OUT_MIN = 20;
const OUT_MAX = 120;

const xOf = (v: number) => M.l + ((v - IN_MIN) / (IN_MAX - IN_MIN)) * PW;
const yOf = (v: number) => M.t + PH - ((v - OUT_MIN) / (OUT_MAX - OUT_MIN)) * PH;

export function IOCurve({ band, ceiling, compare }: { band: BandFit; ceiling: number; compare?: BandFit | null }) {
  const pts: string[] = [];
  for (let L = IN_MIN; L <= IN_MAX; L += 0.5) {
    pts.push((pts.length ? "L" : "M") + xOf(L).toFixed(1) + " " + yOf(outputForLevel(L, band, ceiling)).toFixed(1));
  }
  const cmp: string[] = [];
  if (compare) {
    for (let L = IN_MIN; L <= IN_MAX; L += 0.5) {
      cmp.push((cmp.length ? "L" : "M") + xOf(L).toFixed(1) + " " + yOf(outputForLevel(L, compare, ceiling)).toFixed(1));
    }
  }
  const ticks = [20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120];
  const effCeil = Math.min(ceiling, band.mpo_db_spl);
  return (
    <svg className="chart" viewBox={"0 0 " + W + " " + H} role="img" aria-label={"Input-output curve for the " + band.centre_hz + " Hz band"}>
      <defs>
        <clipPath id="io-clip">
          <rect x={M.l} y={M.t} width={PW} height={PH} />
        </clipPath>
      </defs>
      {ticks.map((t) => (
        <g key={"y" + t}>
          <line x1={M.l} x2={M.l + PW} y1={yOf(t)} y2={yOf(t)} className="grid" />
          <text x={M.l - 8} y={yOf(t) + 4} textAnchor="end">
            {t}
          </text>
        </g>
      ))}
      {[20, 30, 40, 50, 60, 70, 80, 90, 100].map((t) => (
        <g key={"x" + t}>
          <line x1={xOf(t)} x2={xOf(t)} y1={M.t} y2={M.t + PH} className="grid" />
          <text x={xOf(t)} y={M.t + PH + 18} textAnchor="middle">
            {t}
          </text>
        </g>
      ))}
      <g clipPath="url(#io-clip)">
        <line x1={xOf(IN_MIN)} y1={yOf(IN_MIN)} x2={xOf(OUT_MAX)} y2={yOf(OUT_MAX)} stroke="var(--ink-2)" strokeDasharray="2 4" />
        <line x1={xOf(band.kneepoint_db_spl)} x2={xOf(band.kneepoint_db_spl)} y1={M.t} y2={M.t + PH} stroke="var(--ink-2)" strokeDasharray="4 3" />
        {compare && <path d={cmp.join(" ")} fill="none" stroke="var(--ink-2)" strokeWidth={1.5} strokeDasharray="5 4" />}
        <path d={pts.join(" ")} fill="none" stroke="var(--accent)" strokeWidth={2.5} />
        <line x1={M.l} x2={M.l + PW} y1={yOf(effCeil)} y2={yOf(effCeil)} stroke="var(--hi)" strokeWidth={2} />
        <line x1={M.l} x2={M.l + PW} y1={yOf(110)} y2={yOf(110)} stroke="var(--ink)" strokeWidth={1.5} strokeDasharray="8 3" />
      </g>
      <text x={M.l + 6} y={yOf(effCeil) - 6} style={{ fill: "var(--ink)" }}>
        CEILING {effCeil.toFixed(1)}
      </text>
      <text x={M.l + PW - 4} y={yOf(110) - 5} textAnchor="end">
        110 MAX
      </text>
      <text x={xOf(band.kneepoint_db_spl) + 4} y={M.t + PH - 6}>
        KNEE {band.kneepoint_db_spl.toFixed(0)}
      </text>
      <rect x={M.l} y={M.t} width={PW} height={PH} fill="none" className="axis" />
      <text className="axis-title" x={M.l + PW / 2} y={H - 6} textAnchor="middle">
        INPUT (DB SPL)
      </text>
      <text className="axis-title" transform={"translate(13 " + (M.t + PH / 2) + ") rotate(-90)"} textAnchor="middle">
        OUTPUT (DB SPL)
      </text>
    </svg>
  );
}
