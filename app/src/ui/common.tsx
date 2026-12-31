import { useEffect, useRef, type ReactNode } from "react";
import type { GlossaryTermId } from "../content/explainerCopy";
import { InfoPopover } from "./InfoPopover";

export function Panel({
  title,
  subtitle,
  helpTerm,
  meta,
  children,
  actions,
  className,
  id,
}: {
  title: ReactNode;
  subtitle?: string;
  helpTerm?: GlossaryTermId;
  meta?: ReactNode;
  children: ReactNode;
  actions?: ReactNode;
  className?: string;
  id?: string;
}) {
  return (
    <section id={id} className={"panel" + (className ? " " + className : "")}>
      <header className="panel-head">
        <div className="panel-title-group">
          <div className="panel-title-row">
            <h2>{title}</h2>
            {helpTerm ? <InfoPopover termId={helpTerm} /> : null}
          </div>
          {subtitle ? <span className="panel-subtitle">{subtitle}</span> : null}
        </div>
        {actions ?? (meta ? <span className="meta">{meta}</span> : null)}
      </header>
      <div className="panel-body">{children}</div>
    </section>
  );
}

export function Slider({
  label,
  value,
  min,
  max,
  step,
  unit,
  onChange,
  disabled,
  accent,
  format,
  id,
}: {
  label: ReactNode;
  value: number;
  min: number;
  max: number;
  step: number;
  unit?: string;
  onChange: (v: number) => void;
  disabled?: boolean;
  accent?: boolean;
  format?: (v: number) => string;
  id: string;
}) {
  return (
    <div className="slider">
      <div className="slider-top">
        <label htmlFor={id}>{label}</label>
        <span className="slider-val">
          {format ? format(value) : value.toFixed(step < 1 ? 1 : 0)}
          {unit ? " " + unit : ""}
        </span>
      </div>
      <input
        id={id}
        type="range"
        className={accent ? "accent" : undefined}
        min={min}
        max={max}
        step={step}
        value={value}
        disabled={disabled}
        onChange={(e) => onChange(Number(e.target.value))}
      />
    </div>
  );
}

export function Toggle({ pressed, onChange, label, disabled }: { pressed: boolean; onChange: (v: boolean) => void; label: string; disabled?: boolean }) {
  return (
    <button type="button" className="toggle" aria-pressed={pressed} disabled={disabled} onClick={() => onChange(!pressed)}>
      <span className="sw" aria-hidden="true" />
      <span className="tl">{label}</span>
    </button>
  );
}

export function Dialog({ title, children, onClose, labelledBy = "dialog-title" }: { title: ReactNode; children: ReactNode; onClose?: () => void; labelledBy?: string }) {
  const ref = useRef<HTMLDivElement>(null);
  const lastFocus = useRef<HTMLElement | null>(null);
  useEffect(() => {
    lastFocus.current = document.activeElement instanceof HTMLElement ? document.activeElement : null;
    const el = ref.current;
    const focusable = el?.querySelector<HTMLElement>("button, [href], input, select");
    focusable?.focus();
    const onKey = (e: KeyboardEvent) => {
      if (e.key === "Escape" && onClose) onClose();
      if (e.key !== "Tab" || !el) return;
      const nodes = [...el.querySelectorAll<HTMLElement>("button, [href], input, select, textarea, [tabindex]:not([tabindex='-1'])")].filter((n) => !n.hasAttribute("disabled"));
      if (nodes.length === 0) return;
      const first = nodes[0];
      const last = nodes[nodes.length - 1];
      if (e.shiftKey && document.activeElement === first) {
        e.preventDefault();
        last.focus();
      } else if (!e.shiftKey && document.activeElement === last) {
        e.preventDefault();
        first.focus();
      }
    };
    window.addEventListener("keydown", onKey);
    return () => {
      window.removeEventListener("keydown", onKey);
      lastFocus.current?.focus();
    };
  }, [onClose]);
  return (
    <div className="overlay" role="presentation">
      <div className="dialog" role="dialog" aria-modal="true" aria-labelledby={labelledBy} ref={ref}>
        <header className="panel-head">
          <h2 id={labelledBy}>{title}</h2>
        </header>
        <div className="panel-body">{children}</div>
      </div>
    </div>
  );
}

export function SafeMuteButton({ mode, onToggle, disabled, compact }: { muted?: boolean; mode: "live" | "user" | "boot"; onToggle: () => void; disabled?: boolean; compact?: boolean }) {
  const title = mode === "live" ? "SafeMute" : mode === "user" ? "Release SafeMute" : "Arm output";
  const sub =
    mode === "live"
      ? "Mute both ears now"
      : mode === "user"
        ? "Both ears muted. Release returns to the previous state."
        : "Boot muted. Arming needs a valid IEC 711 calibration record.";
  const tag = mode === "live" ? "LIVE" : mode === "user" ? "MUTED" : "BOOT MUTED";
  return (
    <button
      type="button"
      className={"safemute" + (mode === "user" ? " is-muted" : mode === "boot" ? " is-boot" : "")}
      onClick={onToggle}
      disabled={disabled}
      aria-pressed={mode === "user"}
    >
      <span className="glyph" aria-hidden="true">
        <span />
      </span>
      <span>
        <span className="title">{title}</span>
        <span className="sub">{compact && mode === "user" ? "Both ears muted" : sub}</span>
      </span>
      <span className="tag" aria-hidden="true">
        {tag}
      </span>
    </button>
  );
}

export const fmtHz = (f: number) => (f >= 1000 ? f / 1000 + "k" : String(f));
export const signed = (v: number, digits = 1) => (v > 0 ? "+" : "") + v.toFixed(digits);
