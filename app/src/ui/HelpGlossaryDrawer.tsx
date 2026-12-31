import { useEffect, useMemo, useRef, useState } from "react";
import {
  DEMO_CHECKLIST,
  filterGlossaryTerms,
  GLOSSARY_CATEGORIES,
  GLOSSARY_TERMS,
  type AppScreenId,
  type GlossaryCategory,
  type GlossaryTermId,
} from "../content/explainerCopy";

export function HelpGlossaryDrawer({
  open,
  highlightedTermId,
  onClose,
  onReplayTour,
  onOpenSafety,
  onJumpToTarget,
}: {
  open: boolean;
  highlightedTermId: GlossaryTermId | null;
  onClose: () => void;
  onReplayTour: () => void;
  onOpenSafety: () => void;
  onJumpToTarget: (screen: AppScreenId, targetId: string) => void;
}) {
  const [query, setQuery] = useState("");
  const [category, setCategory] = useState<GlossaryCategory | "All">("All");
  const drawerRef = useRef<HTMLDivElement>(null);
  const closeBtnRef = useRef<HTMLButtonElement>(null);

  // When deep-linking to a specific term, clear filters so the term is always visible
  useEffect(() => {
    if (open && highlightedTermId) {
      setQuery("");
      setCategory("All");
    }
  }, [open, highlightedTermId]);

  const filtered = useMemo(() => filterGlossaryTerms(query, category), [query, category]);

  // Focus trap + Escape handling
  useEffect(() => {
    if (!open) return;
    const drawer = drawerRef.current;
    // Focus close button on open (or highlighted term if deep-linked)
    window.requestAnimationFrame(() => {
      if (highlightedTermId && drawer) {
        const el = drawer.querySelector<HTMLElement>(`[data-glossary-id="${highlightedTermId}"]`);
        if (el) {
          el.scrollIntoView({ block: "center", behavior: "auto" });
        }
      }
      closeBtnRef.current?.focus();
    });

    const onKey = (e: KeyboardEvent) => {
      if (e.key === "Escape") {
        e.preventDefault();
        onClose();
        return;
      }
      if (e.key !== "Tab" || !drawer) return;
      const focusables = [
        ...drawer.querySelectorAll<HTMLElement>(
          "button, [href], input, select, textarea, [tabindex]:not([tabindex='-1'])",
        ),
      ].filter((el) => !el.hasAttribute("disabled"));
      if (focusables.length === 0) return;
      const first = focusables[0];
      const last = focusables[focusables.length - 1];
      if (e.shiftKey && document.activeElement === first) {
        e.preventDefault();
        last.focus();
      } else if (!e.shiftKey && document.activeElement === last) {
        e.preventDefault();
        first.focus();
      }
    };

    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [open, highlightedTermId, onClose]);

  if (!open) return null;

  return (
    <div
      className="drawer-overlay"
      role="presentation"
      onPointerDown={(e) => {
        if (e.target === e.currentTarget) onClose();
      }}
    >
      <div
        ref={drawerRef}
        className="help-drawer"
        role="dialog"
        aria-modal="true"
        aria-labelledby="help-drawer-title"
      >
        <header className="help-drawer-head">
          <div>
            <h2 id="help-drawer-title">Help &amp; Glossary</h2>
            <p className="help-drawer-sub">Plain-English guide to Solisona controls and hearing terms</p>
          </div>
          <button
            ref={closeBtnRef}
            type="button"
            className="btn small help-drawer-close"
            onClick={onClose}
            aria-label="Close Help and Glossary"
          >
            Close
          </button>
        </header>

        <div className="help-drawer-body">
          <div className="help-quick-actions">
            <button
              type="button"
              className="btn small primary"
              onClick={() => {
                onClose();
                onReplayTour();
              }}
            >
              Replay 60-second tour
            </button>
            <button
              type="button"
              className="btn small"
              onClick={() => {
                onClose();
                onOpenSafety();
              }}
            >
              Safety &amp; Eligibility Check
            </button>
          </div>

          <section className="help-section" aria-labelledby="help-checklist-heading">
            <h3 id="help-checklist-heading">Try the Demo in 60 Seconds</h3>
            <div className="help-checklist">
              {DEMO_CHECKLIST.map((item) => (
                <button
                  key={item.id}
                  type="button"
                  className="help-check-item"
                  onClick={() => {
                    onClose();
                    onJumpToTarget(item.screen, item.targetId);
                  }}
                >
                  <span className="help-check-title">{item.title}</span>
                  <span className="help-check-desc">{item.description}</span>
                  <span className="help-check-cta">{item.cta}</span>
                </button>
              ))}
            </div>
          </section>

          <section className="help-section" aria-labelledby="help-glossary-heading">
            <div className="help-glossary-head">
              <h3 id="help-glossary-heading">Plain-English Glossary</h3>
              <span className="help-glossary-count" aria-live="polite">
                {filtered.length === GLOSSARY_TERMS.length
                  ? `${GLOSSARY_TERMS.length} terms`
                  : `${filtered.length} of ${GLOSSARY_TERMS.length} terms`}
              </span>
            </div>

            <div className="help-search-row">
              <label htmlFor="glossary-search" className="sr-only">
                Search glossary terms
              </label>
              <input
                id="glossary-search"
                type="search"
                className="help-search-input"
                placeholder="Search terms (e.g. MPO, NAL-NL2, occlusion, dB HL)"
                value={query}
                onChange={(e) => setQuery(e.target.value)}
              />
              {query && (
                <button type="button" className="btn small" onClick={() => setQuery("")}>
                  Clear
                </button>
              )}
            </div>

            <div className="help-cat-chips" role="group" aria-label="Filter glossary by category">
              <button
                type="button"
                className={"help-cat-chip" + (category === "All" ? " active" : "")}
                aria-pressed={category === "All"}
                onClick={() => setCategory("All")}
              >
                All
              </button>
              {GLOSSARY_CATEGORIES.map((cat) => (
                <button
                  key={cat}
                  type="button"
                  className={"help-cat-chip" + (category === cat ? " active" : "")}
                  aria-pressed={category === cat}
                  onClick={() => setCategory(cat)}
                >
                  {cat}
                </button>
              ))}
            </div>

            {filtered.length === 0 ? (
              <div className="help-empty">
                <p>No glossary terms match "{query}".</p>
                <button
                  type="button"
                  className="btn small"
                  onClick={() => {
                    setQuery("");
                    setCategory("All");
                  }}
                >
                  Reset filters
                </button>
              </div>
            ) : (
              <dl className="help-glossary-list">
                {filtered.map((item) => {
                  const isHighlighted = highlightedTermId === item.id;
                  return (
                    <div
                      key={item.id}
                      data-glossary-id={item.id}
                      className={"help-glossary-card" + (isHighlighted ? " is-highlighted" : "")}
                    >
                      <dt className="help-term-head">
                        <div>
                          <span className="help-term-name">{item.term}</span>
                          <span className="help-term-sub">{item.shortSubtitle}</span>
                        </div>
                        <span className="help-term-cat">{item.category}</span>
                      </dt>
                      <dd className="help-term-detail">{item.detail}</dd>
                    </div>
                  );
                })}
              </dl>
            )}
          </section>
        </div>
      </div>
    </div>
  );
}
