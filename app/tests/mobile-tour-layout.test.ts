import { describe, expect, it } from "vitest";
import { DEMO_WELCOME, TOUR_STEPS } from "../src/content/explainerCopy";
import { getAlignedScroll, placePopover } from "../src/ui/tourLayout";

describe("mobile tour layout and content", () => {
  it("aligns a section 10 px below the sticky bars without scrolling above the page", () => {
    expect(getAlignedScroll(500, 132)).toBe(358);
    expect(getAlignedScroll(80, 132)).toBe(0);
  });

  it("links the final step to headphone preview and provides related sections", () => {
    expect(TOUR_STEPS[3]).toMatchObject({ screen: "fitting", targetId: "section-audio-preview" });
    expect(TOUR_STEPS.slice(1).map((s) => [s.secondary?.screen, s.secondary?.targetId])).toEqual([
      ["daily", "section-comfort"],
      ["fitting", "section-fine-tune"],
      ["wdrc", "section-mpo-ceiling"],
    ]);
  });

  it("retains the research and physical safety warnings in plain language", () => {
    const texts = [DEMO_WELCOME.headline, DEMO_WELCOME.body, ...TOUR_STEPS.flatMap((s) => [s.title, s.summary, s.actionLabel])];
    for (const text of [DEMO_WELCOME.body, TOUR_STEPS[3].summary]) {
      expect(text).toContain("Pre-bench research only");
      expect(text).toContain("IEC 711 coupler");
    }
    for (const text of texts) expect(text).not.toMatch(/[—–]/);
  });

  it("places popovers within the available vertical space", () => {
    expect(placePopover({ triggerTop: 150, triggerBottom: 174, upper: 140, lower: 500, height: 200 }))
      .toEqual({ top: 182, maxHeight: 360, placeAbove: false });
    expect(placePopover({ triggerTop: 450, triggerBottom: 474, upper: 140, lower: 500, height: 200 }))
      .toEqual({ top: 242, maxHeight: 360, placeAbove: true });
    const short = placePopover({ triggerTop: 200, triggerBottom: 224, upper: 140, lower: 310, height: 250 });
    expect(short.top).toBe(140);
    expect(short.maxHeight).toBe(170);
  });
});
