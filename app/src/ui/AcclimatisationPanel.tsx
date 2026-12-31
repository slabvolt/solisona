import {
  ACCLIM_MAX_PCT,
  ACCLIM_START_PCT,
  ACCLIM_STEP_PCT,
  clampHoursPerStep,
  clampLdlMpoCap,
  computeAcclimatisationProgress,
  MAX_HOURS_PER_STEP,
  MAX_LDL_MPO_DB_SPL,
  MIN_HOURS_PER_STEP,
  MIN_LDL_MPO_DB_SPL,
  type AcclimatisationState,
} from "../dsp/acclimatisation";
import { MICRO_SUBTITLES } from "../content/explainerCopy";
import { Panel, Slider, Toggle } from "./common";
import { InfoPopover } from "./InfoPopover";

const STAGE_PCTS = [75, 80, 85, 90, 95, 100] as const;

export function AcclimatisationPanel({
  state,
  onChange,
}: {
  state: AcclimatisationState;
  onChange: (next: AcclimatisationState) => void;
}) {
  const prog = computeAcclimatisationProgress(state);
  const hfAt8k = prog.highShelfDb[7] ?? 0;
  const maxPreviewHours = prog.hoursPerStep * prog.totalSteps;

  const toggleEnabled = (enabled: boolean) => {
    onChange({ ...state, enabled });
  };

  const togglePaused = (paused: boolean) => {
    onChange({
      ...state,
      paused,
      held_pct: paused ? prog.rawPct : null,
    });
  };

  const setWearHours = (hours: number) => {
    onChange({
      ...state,
      wear_hours: Math.max(0, Math.round(hours * 10) / 10),
    });
  };

  const previewStage = (pct: number) => {
    const stepIdx = Math.round((pct - ACCLIM_START_PCT) / ACCLIM_STEP_PCT);
    const targetHours = stepIdx * prog.hoursPerStep;
    onChange({
      ...state,
      enabled: true,
      paused: false,
      held_pct: null,
      wear_hours: targetHours,
    });
  };

  return (
    <Panel
      id="section-acclimatisation"
      title="Wear-hour acclimatisation"
      subtitle={MICRO_SUBTITLES.acclimatisation}
      helpTerm="acclimatisation"
      meta={state.enabled ? `${prog.effectivePct}% target · step ${prog.stepIndex}/${prog.totalSteps}` : "100% full target"}
      actions={
        <div className="btn-row">
          <Toggle pressed={state.enabled} onChange={toggleEnabled} label="Enable ramp" />
          <Toggle pressed={state.paused} onChange={togglePaused} label="Pause / Hold" disabled={!state.enabled} />
        </div>
      }
    >
      <p className="note" style={{ marginTop: 0 }}>
        <strong>Engineering design proposal — not clinically validated.</strong> Computes 100% NAL-NL2 target first, then scales
        75% &rarr; 100% in 5% steps gated on logged wear hours, with a gentle &gt;2 kHz high-shelf roll-off that flattens at 100%.
      </p>

      <div className="acclim-chips" aria-label="Acclimatisation summary">
        <span className={"chip" + (state.enabled && prog.paused ? " warn" : "")}>
          Target {prog.effectivePct}%{prog.paused ? " (held)" : ""} · Step {prog.stepIndex}/{prog.totalSteps}
        </span>
        <span className="chip">Logged {prog.wearHours.toFixed(0)} h</span>
        <span className="chip">
          &gt;2 kHz shelf {hfAt8k === 0 ? "0.0" : hfAt8k.toFixed(1)} dB @ 8 kHz
        </span>
        <span className="chip">MPO cap &le; {state.ldl_mpo_cap_db_spl.toFixed(0)} dB SPL</span>
      </div>

      <div className="acclim-stages" role="group" aria-label="Preview acclimatisation stages">
        {STAGE_PCTS.map((pct) => {
          const active = state.enabled && prog.effectivePct === pct;
          return (
            <button
              key={pct}
              type="button"
              className="btn small"
              aria-pressed={active}
              onClick={() => previewStage(pct)}
            >
              {pct}%
            </button>
          );
        })}
      </div>

      <div className="acclim-controls">
        <Slider
          id="acclim-wear-hours"
          label="Logged wear hours (step preview)"
          value={Math.min(maxPreviewHours + 60, prog.wearHours)}
          min={0}
          max={maxPreviewHours + 60}
          step={5}
          unit="h"
          accent={state.enabled}
          disabled={!state.enabled}
          onChange={setWearHours}
        />
        <div className="btn-row" style={{ marginTop: 6 }}>
          <button type="button" className="btn small" disabled={!state.enabled} onClick={() => setWearHours(prog.wearHours + 10)}>
            +10 h
          </button>
          <button type="button" className="btn small" disabled={!state.enabled} onClick={() => setWearHours(prog.wearHours + prog.hoursPerStep)}>
            +{prog.hoursPerStep} h (next step)
          </button>
          <button type="button" className="btn small" disabled={!state.enabled} onClick={() => setWearHours(0)}>
            Reset 0 h
          </button>
          {state.enabled && prog.nextStepHours !== null && !prog.paused && (
            <span className="meta" style={{ marginLeft: "auto" }}>
              {prog.hoursToNextStep.toFixed(0)} h to {Math.min(ACCLIM_MAX_PCT, prog.effectivePct + ACCLIM_STEP_PCT)}%
            </span>
          )}
        </div>
      </div>

      <div className="grid-2" style={{ marginTop: 12 }}>
        <Slider
          id="acclim-hours-step"
          label="Hours per 5% step"
          value={prog.hoursPerStep}
          min={MIN_HOURS_PER_STEP}
          max={MAX_HOURS_PER_STEP}
          step={5}
          unit="h"
          onChange={(v) => onChange({ ...state, hours_per_step: clampHoursPerStep(v) })}
        />
        <Slider
          id="acclim-ldl-mpo"
          label={
            <span className="inline-help-label">
              <span>LDL / MPO comfort cap</span>
              <InfoPopover termId="ldl" />
            </span>
          }
          value={state.ldl_mpo_cap_db_spl}
          min={MIN_LDL_MPO_DB_SPL}
          max={MAX_LDL_MPO_DB_SPL}
          step={1}
          unit="dB SPL"
          accent
          onChange={(v) => onChange({ ...state, ldl_mpo_cap_db_spl: clampLdlMpoCap(v) })}
        />
      </div>

      <div className="acclim-tip" role="note">
        <span className="inline-help-label">
          <strong>Own-voice / hollowness tip:</strong>
          <InfoPopover termId="own-voice-venting" />
        </span>{" "} If your own voice sounds boomy or hollow, check dome venting first (try a more
        open dome or larger vent) before cutting bass—occlusion below 500 Hz is an acoustic seal effect that users rarely adapt to.
        MPO stays strictly clamped &le; 110 dB SPL (below FDA 21 CFR 800.30 111/117 dB SPL limits).
      </div>
    </Panel>
  );
}
