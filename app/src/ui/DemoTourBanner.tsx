import { DEMO_WELCOME, TOUR_STEPS, type AppScreenId } from "../content/explainerCopy";

export function DemoTourBanner({
  isDemo,
  dismissed,
  tourActive,
  stepIndex,
  currentScreen,
  onStartTour,
  onSkipWelcome,
  onStepChange,
  onCloseTour,
  onJumpToTarget,
}: {
  isDemo: boolean;
  dismissed: boolean;
  tourActive: boolean;
  stepIndex: number;
  currentScreen: AppScreenId;
  onStartTour: () => void;
  onSkipWelcome: () => void;
  onStepChange: (nextIndex: number) => void;
  onCloseTour: () => void;
  onJumpToTarget: (screen: AppScreenId, targetId: string) => void;
}) {
  if (!isDemo && !tourActive) return null;

  if (tourActive) {
    const step = TOUR_STEPS[Math.max(0, Math.min(stepIndex, TOUR_STEPS.length - 1))];
    const isFirst = stepIndex === 0;
    const isLast = stepIndex === TOUR_STEPS.length - 1;
    const pct = ((stepIndex + 1) / TOUR_STEPS.length) * 100;

    return (
      <section className="demo-tour-card" aria-label="60-second demo tour">
        <div className="demo-tour-progress" aria-hidden="true">
          <div className="demo-tour-progress-bar" style={{ width: `${pct}%` }} />
        </div>
        <div className="demo-tour-top">
          <div className="demo-tour-meta">
            <span className="demo-tour-badge">Step {step.step} of {TOUR_STEPS.length}</span>
            <h2 className="demo-tour-title">{step.title}</h2>
          </div>
          <button
            type="button"
            className="btn small demo-tour-close"
            onClick={onCloseTour}
            aria-label="Close demo tour"
          >
            Close
          </button>
        </div>
        <p className="demo-tour-body">{step.summary}</p>
        <div className="demo-tour-actions">
          <button
            type="button"
            className="btn small"
            onClick={() => onJumpToTarget(step.screen, step.targetId)}
          >
            {currentScreen === step.screen ? "Highlight section" : step.actionLabel}
          </button>
          <div className="demo-tour-nav">
            <button
              type="button"
              className="btn small"
              disabled={isFirst}
              onClick={() => {
                const prev = stepIndex - 1;
                onStepChange(prev);
                const s = TOUR_STEPS[prev];
                if (s) onJumpToTarget(s.screen, s.targetId);
              }}
            >
              Back
            </button>
            {isLast ? (
              <button type="button" className="btn small primary" onClick={onCloseTour}>
                Finish tour
              </button>
            ) : (
              <button
                type="button"
                className="btn small primary"
                onClick={() => {
                  const next = stepIndex + 1;
                  onStepChange(next);
                  const s = TOUR_STEPS[next];
                  if (s) onJumpToTarget(s.screen, s.targetId);
                }}
              >
                Next
              </button>
            )}
          </div>
        </div>
      </section>
    );
  }

  if (dismissed) return null;

  return (
    <aside className="demo-welcome" aria-label="Demo tour invitation">
      <div className="demo-welcome-text">
        <span className="demo-welcome-badge">{DEMO_WELCOME.badge}</span>
        <div>
          <strong className="demo-welcome-headline">{DEMO_WELCOME.headline}</strong>
          <p className="demo-welcome-body">{DEMO_WELCOME.body}</p>
        </div>
      </div>
      <div className="demo-welcome-actions">
        <button type="button" className="btn small primary" onClick={onStartTour}>
          {DEMO_WELCOME.startLabel}
        </button>
        <button type="button" className="btn small" onClick={onSkipWelcome}>
          {DEMO_WELCOME.skipLabel}
        </button>
      </div>
    </aside>
  );
}
