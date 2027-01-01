import { useState } from "react";
import {
  activeRedFlags,
  FDA_RED_FLAGS,
  hasUrgentRedFlag,
  isSafetyEligible,
  type RedFlagId,
  type SafetyEligibilityState,
} from "../dsp/acclimatisation";
import { localIsoTimestamp } from "../dsp/profile";
import { Dialog } from "./common";

export function SafetyEligibilityDialog({
  initialState,
  onSave,
  onClose,
  canDismiss,
}: {
  initialState: SafetyEligibilityState;
  onSave: (next: SafetyEligibilityState) => void;
  onClose?: () => void;
  canDismiss: boolean;
}) {
  const [draft, setDraft] = useState<SafetyEligibilityState>(() => ({
    ...initialState,
    red_flags: { ...initialState.red_flags },
  }));

  const flagged = activeRedFlags(draft);
  const urgent = hasUrgentRedFlag(draft);
  const eligible = isSafetyEligible(draft);

  const toggleFlag = (id: RedFlagId) => {
    setDraft((prev) => ({
      ...prev,
      red_flags: { ...prev.red_flags, [id]: !prev.red_flags[id] },
    }));
  };

  const handleConfirm = () => {
    onSave({
      ...draft,
      acknowledged_at: localIsoTimestamp(),
    });
  };

  return (
    <Dialog
      title="Safety & eligibility check"
      onClose={canDismiss ? onClose : undefined}
      labelledBy="safety-eligibility-title"
    >
      <div className="safety-modal-scroll">
        <div className="safety-callout">
          <strong>Experimental open-source hardware &amp; software</strong>
          <p>
            Solisona is an open-source research prototype (AGPL-3.0), <strong>not a cleared or certified medical device</strong>.
            Never place a receiver in an ear until the hard output ceiling (MPO) has been verified on an{" "}
            <span className="mono">IEC 711</span> or <span className="mono">2 cm³</span> coupler. Your hearing data, audio, and safety answers stay on this device. Vercel Web Analytics counts page visits when you are online.
          </p>
        </div>

        <fieldset className="safety-group">
          <legend>1. Age &amp; experimental acknowledgement</legend>
          <label className="check-row">
            <input
              type="checkbox"
              checked={draft.age_18_confirmed}
              onChange={(e) => setDraft((p) => ({ ...p, age_18_confirmed: e.target.checked }))}
            />
            <span>
              <strong>I confirm I am 18 years of age or older.</strong>
              <small>Users under 18 should be evaluated by a licensed audiologist or ENT specialist before using any amplification.</small>
            </span>
          </label>
          <label className="check-row">
            <input
              type="checkbox"
              checked={draft.experimental_ack}
              onChange={(e) => setDraft((p) => ({ ...p, experimental_ack: e.target.checked }))}
            />
            <span>
              <strong>I understand Solisona is an experimental tool, not a medical device.</strong>
              <small>Mandatory IEC 711 / 2 cm³ coupler MPO verification is required before any in-ear use.</small>
            </span>
          </label>
        </fieldset>

        <fieldset className="safety-group">
          <legend>2. FDA 21 CFR 800.30(c) red-flag medical conditions</legend>
          <p className="note" style={{ marginTop: 0, marginBottom: 8 }}>
            Check any condition that applies to you. If none apply, leave all 8 unchecked.
          </p>
          <div className="redflag-grid">
            {FDA_RED_FLAGS.map((rf) => (
              <label key={rf.id} className={"check-row compact" + (draft.red_flags[rf.id] ? " flagged" : "")}>
                <input
                  type="checkbox"
                  checked={draft.red_flags[rf.id]}
                  onChange={() => toggleFlag(rf.id)}
                />
                <span>
                  <strong>{rf.label}</strong>
                  <small>{rf.detail}</small>
                </span>
              </label>
            ))}
          </div>
        </fieldset>

        {flagged.length > 0 && (
          <div className={"safety-banner" + (urgent ? " urgent" : "")} role="alert" style={{ marginTop: 12, marginBottom: 0 }}>
            <strong>
              {urgent
                ? "Urgent ENT / medical evaluation recommended"
                : "ENT or audiologist evaluation recommended before self-fitting"}
            </strong>
            <p>
              You selected {flagged.length} FDA 21 CFR 800.30(c) red-flag condition{flagged.length > 1 ? "s" : ""} (
              {flagged.map((f) => f.label).join(", ")}). Do not self-fit over medical red flags—consult a licensed physician, ENT, or audiologist first.
            </p>
          </div>
        )}
      </div>

      <div className="btn-row" style={{ marginTop: 14 }}>
        <button
          type="button"
          className="btn primary"
          disabled={!eligible}
          onClick={handleConfirm}
        >
          Confirm &amp; continue
        </button>
        {!eligible && draft.experimental_ack && (
          <button type="button" className="btn" onClick={handleConfirm}>
            Save status (bench / inspect only)
          </button>
        )}
        {canDismiss && onClose && (
          <button type="button" className="btn" onClick={onClose}>
            Close
          </button>
        )}
      </div>
    </Dialog>
  );
}
