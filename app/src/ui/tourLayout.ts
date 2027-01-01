export const MOBILE_TOUR_QUERY = "(max-width: 860px)";

function shown(selector: string): HTMLElement | null {
  const el = document.querySelector<HTMLElement>(selector);
  return el && el.getClientRects().length > 0 ? el : null;
}

/** Bottom edge of the sticky header and mute bar once the page has scrolled. */
export function getStickyTop(): number {
  const header = shown(".topbar");
  let top = header ? header.getBoundingClientRect().height : 0;
  const mute = shown(".mobile-mute");
  if (mute) {
    const stickyTop = parseFloat(getComputedStyle(mute).top);
    top = Math.max(top, (Number.isFinite(stickyTop) ? stickyTop : top) + mute.getBoundingClientRect().height);
  }
  return top;
}

/** Top edge of the bottom navigation or the tour dock, whichever is higher. */
export function getBottomLimit(): number {
  let bottom = window.innerHeight;
  for (const selector of [".mobile-nav", ".demo-tour-card.is-docked"]) {
    const el = shown(selector);
    if (el) bottom = Math.min(bottom, el.getBoundingClientRect().top);
  }
  return bottom;
}

/** Remove the offset caused by the screen entrance animation. */
export function getDocumentTop(el: HTMLElement): number {
  let top = el.getBoundingClientRect().top + window.scrollY;
  for (let node: HTMLElement | null = el; node; node = node.parentElement) {
    const transform = getComputedStyle(node).transform;
    if (transform && transform !== "none") {
      top -= new DOMMatrixReadOnly(transform).m42;
    }
  }
  return top;
}

export function getAlignedScroll(documentTop: number, stickyTop: number): number {
  return Math.max(0, Math.round(documentTop - stickyTop - 10));
}

export interface PopoverBounds {
  triggerTop: number;
  triggerBottom: number;
  upper: number;
  lower: number;
  height: number;
}

export function placePopover({ triggerTop, triggerBottom, upper, lower, height }: PopoverBounds) {
  const available = Math.max(0, lower - upper);
  const h = Math.min(height, available);
  const below = lower - (triggerBottom + 8);
  const above = triggerTop - 8 - upper;
  const placeAbove = below < h && above > below;
  const desired = placeAbove ? triggerTop - 8 - h : triggerBottom + 8;
  const top = Math.max(upper, Math.min(desired, lower - h));
  return { top, maxHeight: available, placeAbove };
}
