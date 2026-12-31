import { useCallback, useEffect, useId, useLayoutEffect, useRef, useState } from "react";
import { getGlossaryTerm, type GlossaryTermId } from "../content/explainerCopy";
import { useHelp } from "./HelpContext";

export function InfoPopover({
  termId,
  onOpenGlossary,
  className,
}: {
  termId: GlossaryTermId;
  onOpenGlossary?: (id: GlossaryTermId, trigger?: HTMLElement | null) => void;
  className?: string;
}) {
  const term = getGlossaryTerm(termId);
  const { openGlossary } = useHelp();
  const [open, setOpen] = useState(false);
  const [pos, setPos] = useState<{ top: number; left: number; origin: string }>({
    top: 0,
    left: 12,
    origin: "top center",
  });
  const triggerRef = useRef<HTMLButtonElement>(null);
  const popoverRef = useRef<HTMLDivElement>(null);
  const popoverId = useId();

  const updatePosition = useCallback(() => {
    const btn = triggerRef.current;
    if (!btn) return;
    const rect = btn.getBoundingClientRect();
    const vw = window.innerWidth;
    const vh = window.innerHeight;
    const popW = Math.min(312, vw - 24);
    const popH = popoverRef.current?.offsetHeight ?? 168;

    const idealLeft = rect.left + rect.width / 2 - popW / 2;
    const left = Math.max(12, Math.min(idealLeft, vw - popW - 12));

    const spaceBelow = vh - rect.bottom - 12;
    const placeAbove = spaceBelow < popH + 8 && rect.top > popH + 20;
    const top = placeAbove ? Math.max(12, rect.top - popH - 8) : Math.min(vh - popH - 12, rect.bottom + 8);

    const originX = Math.max(16, Math.min(popW - 16, rect.left + rect.width / 2 - left));
    const origin = placeAbove ? `${Math.round(originX)}px bottom` : `${Math.round(originX)}px top`;

    setPos({ top, left, origin });
  }, []);

  useLayoutEffect(() => {
    if (!open) return;
    updatePosition();
  }, [open, updatePosition]);

  useEffect(() => {
    if (!open) return;
    const onKey = (e: KeyboardEvent) => {
      if (e.key === "Escape") {
        e.stopPropagation();
        setOpen(false);
        triggerRef.current?.focus();
      }
    };
    const onPointerDown = (e: PointerEvent) => {
      const target = e.target as Node | null;
      if (!target) return;
      if (triggerRef.current?.contains(target) || popoverRef.current?.contains(target)) return;
      setOpen(false);
    };
    const onReposition = () => updatePosition();

    window.addEventListener("keydown", onKey);
    window.addEventListener("pointerdown", onPointerDown);
    window.addEventListener("resize", onReposition);
    window.addEventListener("scroll", onReposition, true);
    return () => {
      window.removeEventListener("keydown", onKey);
      window.removeEventListener("pointerdown", onPointerDown);
      window.removeEventListener("resize", onReposition);
      window.removeEventListener("scroll", onReposition, true);
    };
  }, [open, updatePosition]);

  const handleOpenGlossary = () => {
    setOpen(false);
    const opener = onOpenGlossary ?? openGlossary;
    opener(termId, triggerRef.current);
  };

  return (
    <span className={"info-pop-wrap" + (className ? " " + className : "")}>
      <button
        ref={triggerRef}
        type="button"
        className="info-trigger"
        aria-label={`Explain ${term.term}`}
        aria-expanded={open}
        aria-controls={open ? popoverId : undefined}
        onClick={(e) => {
          e.stopPropagation();
          setOpen((v) => !v);
        }}
      >
        <span className="info-chip" aria-hidden="true">?</span>
      </button>

      {open && (
        <div
          ref={popoverRef}
          id={popoverId}
          role="region"
          aria-label={term.term}
          className="info-popover"
          style={{
            top: pos.top,
            left: pos.left,
            transformOrigin: pos.origin,
          }}
        >
          <div className="info-pop-head">
            <div>
              <strong className="info-pop-term">{term.term}</strong>
              <span className="info-pop-sub">{term.shortSubtitle}</span>
            </div>
            <button
              type="button"
              className="info-pop-close"
              aria-label={`Close ${term.term} explanation`}
              onClick={() => {
                setOpen(false);
                triggerRef.current?.focus();
              }}
            >
              ×
            </button>
          </div>
          <p className="info-pop-body">{term.tooltip}</p>
          <div className="info-pop-foot">
            <button type="button" className="info-glossary-link" onClick={handleOpenGlossary}>
              Open in Glossary
            </button>
          </div>
        </div>
      )}
    </span>
  );
}
