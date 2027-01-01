import { useEffect, useId, useLayoutEffect, useRef, useSyncExternalStore } from "react";
import { createPortal } from "react-dom";
import { DEMO_WELCOME, TOUR_STEPS, type AppScreenId } from "../content/explainerCopy";
import { MOBILE_TOUR_QUERY } from "./tourLayout";

interface DemoTourProps {
  isDemo: boolean;
  dismissed: boolean;
  tourActive: boolean;
  stepIndex: number;
  currentScreen: AppScreenId;
  onStartTour: () => void;
  onHearLive: () => void;
  onSkipWelcome: () => void;
  onStepChange: (nextIndex: number) => void;
  onCloseTour: () => void;
  onJumpToTarget: (screen: AppScreenId, targetId: string) => void;
}

function subscribeMobile(callback: () => void) {
  const query = window.matchMedia(MOBILE_TOUR_QUERY);
  query.addEventListener("change", callback);
  return () => query.removeEventListener("change", callback);
}

const getMobile = () => window.matchMedia(MOBILE_TOUR_QUERY).matches;
const getServerMobile = () => false;

function ActiveTour({
  stepIndex,
  currentScreen,
  onStepChange,
  onCloseTour,
  onJumpToTarget,
}: Pick<DemoTourProps, "stepIndex" | "currentScreen" | "onStepChange" | "onCloseTour" | "onJumpToTarget">) {
  const mobile = useSyncExternalStore(subscribeMobile, getMobile, getServerMobile);
  const cardRef = useRef<HTMLElement>(null);
  const titleRef = useRef<HTMLHeadingElement>(null);
  const contentRef = useRef<HTMLDivElement>(null);
  const bodyId = useId();
  const step = TOUR_STEPS[Math.max(0, Math.min(stepIndex, TOUR_STEPS.length - 1))];
  const isFirst = stepIndex === 0;
  const isLast = stepIndex === TOUR_STEPS.length - 1;

  useLayoutEffect(() => {
    titleRef.current?.focus({ preventScroll: true });
    if (contentRef.current) contentRef.current.scrollTop = 0;
  }, [stepIndex, mobile]);

  useLayoutEffect(() => {
    const root = document.documentElement;
    root.setAttribute("data-tour-active", "true");
    const nav = document.querySelector<HTMLElement>(".mobile-nav");
    const card = cardRef.current;

    const measure = () => {
      if (mobile && nav) root.style.setProperty("--tour-nav-height", `${nav.getBoundingClientRect().height}px`);
      if (mobile && card) {
        // Distance from the bottom of the viewport to the top of the dock.
        const navHeight = nav ? nav.getBoundingClientRect().height : 0;
        const covered = navHeight + 8 + card.offsetHeight;
        root.style.setProperty("--tour-bottom-cover", `${Math.ceil(covered)}px`);
      }
    };
    measure();
    const observer = new ResizeObserver(measure);
    if (nav) observer.observe(nav);
    if (card) observer.observe(card);
    window.addEventListener("resize", measure);

    return () => {
      observer.disconnect();
      window.removeEventListener("resize", measure);
      root.removeAttribute("data-tour-active");
      root.style.removeProperty("--tour-nav-height");
      root.style.removeProperty("--tour-bottom-cover");
    };
  }, [mobile]);

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.key !== "Escape" || e.defaultPrevented) return;
      if (document.querySelector('[aria-modal="true"], .info-popover')) return;
      e.preventDefault();
      onCloseTour();
    };
    document.addEventListener("keydown", onKey);
    return () => document.removeEventListener("keydown", onKey);
  }, [onCloseTour]);

  const goTo = (index: number) => {
    const next = TOUR_STEPS[index];
    if (!next) return;
    onStepChange(index);
    onJumpToTarget(next.screen, next.targetId);
  };

  const differentScreen = currentScreen !== step.screen;

  const card = (
    <section
      ref={cardRef}
      className={"demo-tour-card" + (mobile ? " is-docked" : "")}
      aria-label="60-second demo tour"
      aria-describedby={bodyId}
    >
      <div className="demo-tour-progress" aria-hidden="true">
        <div
          className="demo-tour-progress-bar"
          style={{ transform: `scaleX(${(stepIndex + 1) / TOUR_STEPS.length})` }}
        />
      </div>
      <div className="demo-tour-top">
        <div className="demo-tour-meta">
          <span className="demo-tour-badge">
            <span className="sr-only">Step </span>
            {step.step}
            <span className="demo-tour-slash" aria-hidden="true">/</span>
            <span className="sr-only"> of </span>
            {TOUR_STEPS.length}
          </span>
          <h2
            ref={titleRef}
            className="demo-tour-title"
            tabIndex={-1}
            aria-describedby={bodyId}
          >
            {step.title}
          </h2>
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
      <div className="demo-tour-content" ref={contentRef}>
        <p className="demo-tour-body" id={bodyId}>{step.summary}</p>
      </div>
      <div className="demo-tour-actions">
        <div className="demo-tour-links">
          {differentScreen ? (
            <button
              type="button"
              className="demo-tour-link demo-tour-return"
              onClick={() => onJumpToTarget(step.screen, step.targetId)}
            >
              {step.actionLabel}
            </button>
          ) : step.secondary ? (
            <button
              type="button"
              className="demo-tour-link"
              onClick={() => {
                if (step.secondary) onJumpToTarget(step.secondary.screen, step.secondary.targetId);
              }}
            >
              {step.secondary.label}
            </button>
          ) : null}
        </div>
        <div className="demo-tour-nav">
          {!isFirst && (
            <button type="button" className="btn small" onClick={() => goTo(stepIndex - 1)}>
              Back
            </button>
          )}
          {isLast ? (
            <button type="button" className="btn small primary" onClick={onCloseTour}>
              Finish tour
            </button>
          ) : (
            <button type="button" className="btn small primary" onClick={() => goTo(stepIndex + 1)}>
              Next
            </button>
          )}
        </div>
      </div>
    </section>
  );

  return mobile ? createPortal(card, document.body) : card;
}

export function DemoTourBanner(props: DemoTourProps) {
  const { isDemo, dismissed, tourActive, stepIndex, onStartTour, onHearLive, onSkipWelcome } = props;
  const step = TOUR_STEPS[Math.max(0, Math.min(stepIndex, TOUR_STEPS.length - 1))];

  return (
    <>
      <div className="sr-only" role="status" aria-live="polite" aria-atomic="true" data-tour-announcement>
        {tourActive ? `Step ${step.step} of ${TOUR_STEPS.length}. ${step.title}. ${step.summary}` : ""}
      </div>
      {tourActive ? (
        <ActiveTour
          stepIndex={stepIndex}
          currentScreen={props.currentScreen}
          onStepChange={props.onStepChange}
          onCloseTour={props.onCloseTour}
          onJumpToTarget={props.onJumpToTarget}
        />
      ) : isDemo && !dismissed ? (
        <aside className="demo-welcome" aria-label="Demo tour invitation">
          <div className="demo-welcome-text">
            <span className="demo-welcome-badge">{DEMO_WELCOME.badge}</span>
            <div>
              <strong className="demo-welcome-headline">{DEMO_WELCOME.headline}</strong>
              <p className="demo-welcome-description">{DEMO_WELCOME.description}</p>
              <p className="demo-welcome-body">{DEMO_WELCOME.body}</p>
            </div>
          </div>
          <div className="demo-welcome-actions">
            <button type="button" className="btn small primary" onClick={onStartTour}>
              {DEMO_WELCOME.startLabel}
            </button>
            <button type="button" className="btn small demo-welcome-listen" onClick={onHearLive}>
              <svg width="14" height="14" viewBox="0 0 16 16" fill="none" aria-hidden="true">
                <path d="M2.5 9V8a5.5 5.5 0 0 1 11 0v1M2.5 8.5h2v5h-2zM11.5 8.5h2v5h-2z" stroke="currentColor" strokeWidth="1.5" strokeLinejoin="round" />
              </svg>
              {DEMO_WELCOME.hearLabel}
            </button>
            <button type="button" className="btn small" onClick={onSkipWelcome}>
              {DEMO_WELCOME.skipLabel}
            </button>
          </div>
        </aside>
      ) : null}
    </>
  );
}
