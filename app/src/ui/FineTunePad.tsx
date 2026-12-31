import { useCallback, useRef, type KeyboardEvent, type PointerEvent } from "react";
import { AUDIOGRAM_FREQS } from "../dsp/audiogram";
import {
  bandFineTuneOffsetDb,
  DEFAULT_FINE_TUNE_STATE,
  FINE_TUNE_MAX_DB,
  FINE_TUNE_MIN_DB,
  type FineTune2DState,
} from "../dsp/acclimatisation";
import { pyRound } from "../dsp/fitting";
import { MICRO_SUBTITLES } from "../content/explainerCopy";
import { Panel, Slider } from "./common";

function snapHalf(v: number): number {
  const clamped = Math.min(FINE_TUNE_MAX_DB, Math.max(FINE_TUNE_MIN_DB, v));
  const snapped = Math.round(clamped * 2) / 2;
  return snapped === 0 ? 0 : pyRound(snapped, 1);
}

function fmtSigned(v: number): string {
  const r = v === 0 ? 0 : v;
  return (r > 0 ? "+" : "") + r.toFixed(1);
}

export function FineTunePad({
  value,
  onChange,
}: {
  value: FineTune2DState;
  onChange: (next: FineTune2DState) => void;
}) {
  const padRef = useRef<HTMLDivElement>(null);
  const draggingRef = useRef(false);

  const isNeutral = value.gain_db === 0 && value.brightness_db === 0;

  const updateFromClient = useCallback(
    (clientX: number, clientY: number) => {
      const el = padRef.current;
      if (!el) return;
      const rect = el.getBoundingClientRect();
      if (rect.width <= 0 || rect.height <= 0) return;
      const nx = Math.min(1, Math.max(0, (clientX - rect.left) / rect.width));
      const ny = Math.min(1, Math.max(0, (clientY - rect.top) / rect.height));
      const brightness = snapHalf(FINE_TUNE_MIN_DB + nx * (FINE_TUNE_MAX_DB - FINE_TUNE_MIN_DB));
      const gain = snapHalf(FINE_TUNE_MAX_DB - ny * (FINE_TUNE_MAX_DB - FINE_TUNE_MIN_DB));
      onChange({ gain_db: gain, brightness_db: brightness });
    },
    [onChange],
  );

  const onPointerDown = (e: PointerEvent<HTMLDivElement>) => {
    draggingRef.current = true;
    e.currentTarget.setPointerCapture(e.pointerId);
    e.currentTarget.focus();
    updateFromClient(e.clientX, e.clientY);
  };

  const onPointerMove = (e: PointerEvent<HTMLDivElement>) => {
    if (!draggingRef.current) return;
    updateFromClient(e.clientX, e.clientY);
  };

  const onPointerUp = (e: PointerEvent<HTMLDivElement>) => {
    draggingRef.current = false;
    if (e.currentTarget.hasPointerCapture(e.pointerId)) {
      e.currentTarget.releasePointerCapture(e.pointerId);
    }
  };

  const onKeyDown = (e: KeyboardEvent<HTMLDivElement>) => {
    const step = e.shiftKey ? 1.0 : 0.5;
    if (e.key === "ArrowUp") {
      e.preventDefault();
      onChange({ ...value, gain_db: snapHalf(value.gain_db + step) });
    } else if (e.key === "ArrowDown") {
      e.preventDefault();
      onChange({ ...value, gain_db: snapHalf(value.gain_db - step) });
    } else if (e.key === "ArrowRight") {
      e.preventDefault();
      onChange({ ...value, brightness_db: snapHalf(value.brightness_db + step) });
    } else if (e.key === "ArrowLeft") {
      e.preventDefault();
      onChange({ ...value, brightness_db: snapHalf(value.brightness_db - step) });
    } else if (e.key === "Home" || e.key === "0") {
      e.preventDefault();
      onChange({ ...DEFAULT_FINE_TUNE_STATE });
    }
  };

  // SVG puck coordinates in [0..100]
  const px = ((value.brightness_db - FINE_TUNE_MIN_DB) / (FINE_TUNE_MAX_DB - FINE_TUNE_MIN_DB)) * 100;
  const py = ((FINE_TUNE_MAX_DB - value.gain_db) / (FINE_TUNE_MAX_DB - FINE_TUNE_MIN_DB)) * 100;

  return (
    <Panel
      id="section-fine-tune"
      title="2D Gain × Brightness pad"
      subtitle={MICRO_SUBTITLES.gainBrightness}
      helpTerm="gain-brightness"
      meta={`Gain ${fmtSigned(value.gain_db)} dB · Tilt ${fmtSigned(value.brightness_db)} dB`}
      actions={
        <button
          type="button"
          className="btn small"
          disabled={isNeutral}
          onClick={() => onChange({ ...DEFAULT_FINE_TUNE_STATE })}
        >
          Reset to NAL-NL2 Target
        </button>
      }
    >
      <p className="note" style={{ marginTop: 0 }}>
        Drag or use arrow keys (Goldilocks / De Sousa 2024 style). Updates the insertion-gain chart, 8-band{" "}
        <span className="mono">0x0004</span> fitting, and live Web Audio headphone preview in real time.
      </p>

      <div className="finetune-layout">
        <div
          ref={padRef}
          className="finetune-pad"
          role="application"
          tabIndex={0}
          aria-label={`2D Gain and Brightness self-adjustment pad. Gain ${fmtSigned(value.gain_db)} dB, Brightness ${fmtSigned(value.brightness_db)} dB. Use arrow keys to adjust or Home to reset.`}
          onPointerDown={onPointerDown}
          onPointerMove={onPointerMove}
          onPointerUp={onPointerUp}
          onPointerCancel={onPointerUp}
          onKeyDown={onKeyDown}
        >
          <span className="pad-axis top">Louder (+6 dB)</span>
          <span className="pad-axis bottom">Softer (&minus;6 dB)</span>
          <span className="pad-axis left">Warmer (&minus;6)</span>
          <span className="pad-axis right">Brighter (+6)</span>
          <svg viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true">
            {[25, 50, 75].map((g) => (
              <g key={g}>
                <line x1={g} y1={0} x2={g} y2={100} className={g === 50 ? "pad-center" : "pad-grid"} />
                <line x1={0} y1={g} x2={100} y2={g} className={g === 50 ? "pad-center" : "pad-grid"} />
              </g>
            ))}
            <line x1={50} y1={50} x2={px} y2={py} className="pad-vector" />
          </svg>
          <div className="pad-puck" style={{ left: `${px}%`, top: `${py}%` }} aria-hidden="true" />
        </div>

        <div className="finetune-side">
          <div className="acclim-chips" style={{ margin: 0 }}>
            <span className="chip">Gain {fmtSigned(value.gain_db)} dB</span>
            <span className="chip">Tilt {fmtSigned(value.brightness_db)} dB</span>
          </div>
          <Slider
            id="finetune-gain"
            label="Overall Loudness / Gain (Y)"
            value={value.gain_db}
            min={FINE_TUNE_MIN_DB}
            max={FINE_TUNE_MAX_DB}
            step={0.5}
            unit="dB"
            format={fmtSigned}
            accent={!isNeutral}
            onChange={(v) => onChange({ ...value, gain_db: snapHalf(v) })}
          />
          <Slider
            id="finetune-brightness"
            label="Brightness / Spectral Tilt (X)"
            value={value.brightness_db}
            min={FINE_TUNE_MIN_DB}
            max={FINE_TUNE_MAX_DB}
            step={0.5}
            unit="dB"
            format={fmtSigned}
            accent={!isNeutral}
            onChange={(v) => onChange({ ...value, brightness_db: snapHalf(v) })}
          />
          <div className="finetune-bands" aria-label="Per-band delta">
            {AUDIOGRAM_FREQS.map((f) => {
              const d = bandFineTuneOffsetDb(f, value);
              return (
                <div key={f} className="ft-band">
                  <span className="f">{f >= 1000 ? `${f / 1000}k` : f}</span>
                  <span className={"d" + (d > 0 ? " pos" : d < 0 ? " neg" : "")}>{fmtSigned(d)}</span>
                </div>
              );
            })}
          </div>
        </div>
      </div>
    </Panel>
  );
}
