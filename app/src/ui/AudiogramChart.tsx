import { useEffect, useRef, useState, type KeyboardEvent, type PointerEvent } from "react";
import { AUDIOGRAM_FREQS, AUDIOGRAM_MAX_DB_HL, AUDIOGRAM_MIN_DB_HL, clampThreshold, type Audiogram } from "../dsp/audiogram";
import { fmtHz } from "./common";

type Side = "left" | "right";

const W = 680;
const H = 500;
const MN = { l: 56, r: 14, t: 18, b: 46 };

function useNarrow() {
  const [narrow, setNarrow] = useState(() => typeof window !== "undefined" && window.matchMedia("(max-width: 600px)").matches);
  useEffect(() => {
    const mq = window.matchMedia("(max-width: 600px)");
    const on = () => setNarrow(mq.matches);
    mq.addEventListener("change", on);
    return () => mq.removeEventListener("change", on);
  }, []);
  return narrow;
}

export function AudiogramChart({ audiogram, onChange, activeSide, onActiveSide }: { audiogram: Audiogram; onChange: (a: Audiogram) => void; activeSide: Side; onActiveSide: (s: Side) => void }) {
  const narrow = useNarrow();
  const M = narrow ? MN : { l: 52, r: 22, t: 18, b: 46 };
  const PW = W - M.l - M.r;
  const PH = H - M.t - M.b;
  const xOf = (i: number) => M.l + ((i + 0.5) / AUDIOGRAM_FREQS.length) * PW;
  const yOf = (db: number) => M.t + ((db - AUDIOGRAM_MIN_DB_HL) / (AUDIOGRAM_MAX_DB_HL - AUDIOGRAM_MIN_DB_HL)) * PH;
  const dbOf = (y: number) => AUDIOGRAM_MIN_DB_HL + ((y - M.t) / PH) * (AUDIOGRAM_MAX_DB_HL - AUDIOGRAM_MIN_DB_HL);
  const svgRef = useRef<SVGSVGElement>(null);
  const drag = useRef<{ side: Side; index: number } | null>(null);
  const [dragging, setDragging] = useState(false);

  const setPoint = (side: Side, index: number, db: number) => {
    const v = Math.round(clampThreshold(db));
    const next = { ...audiogram, left: [...audiogram.left], right: [...audiogram.right] };
    if (next[side][index] === v) return;
    next[side][index] = v;
    if (!next.name.startsWith("custom")) next.name = "custom";
    onChange(next);
  };

  const toSvg = (e: PointerEvent) => {
    const svg = svgRef.current!;
    const pt = svg.createSVGPoint();
    pt.x = e.clientX;
    pt.y = e.clientY;
    const m = svg.getScreenCTM();
    if (!m) return { x: 0, y: 0 };
    const p = pt.matrixTransform(m.inverse());
    return { x: p.x, y: p.y };
  };

  const onPointerDown = (e: PointerEvent<SVGSVGElement>) => {
    const p = toSvg(e);
    // Find nearest point, preferring the active side when both are close.
    let best: { side: Side; index: number; d: number } | null = null;
    for (const side of ["left", "right"] as Side[]) {
      audiogram[side].forEach((db, i) => {
        const dx = p.x - xOf(i);
        const dy = p.y - yOf(db);
        let d = Math.hypot(dx, dy);
        if (side === activeSide) d -= 4;
        if (!best || d < best.d) best = { side, index: i, d };
      });
    }
    const b = best as { side: Side; index: number; d: number } | null;
    if (!b) return;
    let target = { side: b.side, index: b.index };
    if (b.d > 34) {
      // Click on empty space: move the nearest frequency on the active side.
      let idx = 0;
      let dd = Infinity;
      AUDIOGRAM_FREQS.forEach((_, i) => {
        const d = Math.abs(p.x - xOf(i));
        if (d < dd) {
          dd = d;
          idx = i;
        }
      });
      target = { side: activeSide, index: idx };
    }
    drag.current = target;
    setDragging(true);
    onActiveSide(target.side);
    svgRef.current?.setPointerCapture(e.pointerId);
    setPoint(target.side, target.index, dbOf(p.y));
  };

  const onPointerMove = (e: PointerEvent<SVGSVGElement>) => {
    if (!drag.current) return;
    const p = toSvg(e);
    setPoint(drag.current.side, drag.current.index, dbOf(p.y));
  };

  const endDrag = () => {
    drag.current = null;
    setDragging(false);
  };

  const onKey = (side: Side, index: number) => (e: KeyboardEvent) => {
    const cur = audiogram[side][index];
    const step = e.shiftKey ? 5 : 1;
    if (e.key === "ArrowUp") setPoint(side, index, cur - step);
    else if (e.key === "ArrowDown") setPoint(side, index, cur + step);
    else return;
    e.preventDefault();
  };

  const yTicks: number[] = [];
  for (let db = -10; db <= 120; db += 10) yTicks.push(db);

  const path = (side: Side) => audiogram[side].map((db, i) => (i === 0 ? "M" : "L") + xOf(i).toFixed(1) + " " + yOf(db).toFixed(1)).join(" ");

  return (
    <svg
      ref={svgRef}
      className="chart"
      viewBox={"0 0 " + W + " " + H}
      role="group"
      aria-label="Audiogram. Drag a point, or focus a point and use the arrow keys."
      onPointerDown={onPointerDown}
      onPointerMove={onPointerMove}
      onPointerUp={endDrag}
      onPointerCancel={endDrag}
      style={{ cursor: dragging ? "grabbing" : "crosshair" }}
    >
      <rect x={M.l} y={yOf(-10)} width={PW} height={yOf(20) - yOf(-10)} className="normal" />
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
      {!narrow && (
        <text className="axis-title" transform={"translate(14 " + (M.t + PH / 2) + ") rotate(-90)"} textAnchor="middle">
          HEARING LEVEL (DB HL)
        </text>
      )}
      <text x={M.l + PW - 6} y={yOf(20) - 6} textAnchor="end">
        NORMAL ≤ 20
      </text>

      <path d={path("left")} className="l-line" />
      <path d={path("right")} className="r-line" />

      {(["left", "right"] as Side[]).map((side) =>
        audiogram[side].map((db, i) => {
          const x = xOf(i);
          const y = yOf(db);
          const active = side === activeSide;
          return (
            <g
              key={side + i}
              className="pt"
              tabIndex={0}
              role="slider"
              aria-label={(side === "left" ? "Left" : "Right") + " " + AUDIOGRAM_FREQS[i] + " Hz"}
              aria-valuemin={AUDIOGRAM_MIN_DB_HL}
              aria-valuemax={AUDIOGRAM_MAX_DB_HL}
              aria-valuenow={db}
              aria-valuetext={db + " dB HL"}
              onKeyDown={onKey(side, i)}
              onFocus={() => onActiveSide(side)}
            >
              <circle className="hit" cx={x} cy={y} r={16} fill="transparent" />
              {side === "left" ? (
                <g stroke="var(--left)" strokeWidth={active ? 3 : 2.4}>
                  <line x1={x - 7} y1={y - 7} x2={x + 7} y2={y + 7} />
                  <line x1={x - 7} y1={y + 7} x2={x + 7} y2={y - 7} />
                </g>
              ) : (
                <circle cx={x} cy={y} r={7} fill="var(--sol-bg-surface)" stroke="var(--right)" strokeWidth={active ? 3 : 2.4} />
              )}
            </g>
          );
        }),
      )}
    </svg>
  );
}
