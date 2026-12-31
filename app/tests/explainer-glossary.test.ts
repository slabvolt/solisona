import { describe, expect, it } from "vitest";
import {
  DEMO_CHECKLIST,
  DEMO_WELCOME,
  filterGlossaryTerms,
  getGlossaryTerm,
  GLOSSARY_CATEGORIES,
  GLOSSARY_TERMS,
  MICRO_SUBTITLES,
  readTourDismissed,
  TOUR_DISMISSED_KEY,
  TOUR_STEPS,
  writeTourDismissed,
  type GlossaryTermId,
} from "../src/content/explainerCopy";

const REQUIRED_TERM_IDS: readonly GlossaryTermId[] = [
  "db-hl",
  "pta-4",
  "who-grade",
  "nal-nl2",
  "insertion-gain",
  "wdrc",
  "mpo",
  "iec-711",
  "acclimatisation",
  "ldl",
  "stream-blend",
  "auto-duck",
  "tinnitus-masker",
  "gain-brightness",
  "own-voice-venting",
  "wav-logging-gatt",
];

describe("explainer copy and glossary", () => {
  it("contains all 16 required technical terms with plain-English tooltips and details", () => {
    expect(GLOSSARY_TERMS).toHaveLength(16);
    const ids = new Set(GLOSSARY_TERMS.map((t) => t.id));
    for (const id of REQUIRED_TERM_IDS) {
      expect(ids.has(id)).toBe(true);
      const item = getGlossaryTerm(id);
      expect(item.term.length).toBeGreaterThan(2);
      expect(item.shortSubtitle.length).toBeGreaterThan(3);
      expect(item.tooltip.length).toBeGreaterThan(20);
      expect(item.detail.length).toBeGreaterThan(40);
      expect(GLOSSARY_CATEGORIES).toContain(item.category);
      // Humanizer rule: no em-dashes or en-dashes in copy
      expect(item.tooltip).not.toMatch(/[—–]/);
      expect(item.detail).not.toMatch(/[—–]/);
    }
  });

  it("covers all 4 glossary categories", () => {
    for (const cat of GLOSSARY_CATEGORIES) {
      const items = filterGlossaryTerms("", cat);
      expect(items.length).toBeGreaterThan(0);
    }
  });

  it("filters glossary terms by search query and category", () => {
    expect(filterGlossaryTerms("", "All")).toHaveLength(16);

    const mpoHits = filterGlossaryTerms("MPO", "Safety");
    expect(mpoHits.some((t) => t.id === "mpo")).toBe(true);
    expect(mpoHits.some((t) => t.id === "iec-711")).toBe(true);

    const occlusionHits = filterGlossaryTerms("  OCCLUSION ", "All");
    expect(occlusionHits.map((t) => t.id)).toContain("own-voice-venting");

    const none = filterGlossaryTerms("xyznonexistentterm999", "All");
    expect(none).toHaveLength(0);
  });

  it("defines a complete 4-step guided demo tour and 4-item checklist", () => {
    expect(DEMO_WELCOME.headline.length).toBeGreaterThan(10);
    expect(TOUR_STEPS).toHaveLength(4);
    TOUR_STEPS.forEach((s, idx) => {
      expect(s.step).toBe(idx + 1);
      expect(["daily", "fitting", "wdrc", "device"]).toContain(s.screen);
      expect(s.targetId).toMatch(/^section-/);
      expect(s.summary.length).toBeGreaterThan(30);
    });

    expect(DEMO_CHECKLIST).toHaveLength(4);
    for (const item of DEMO_CHECKLIST) {
      expect(["daily", "fitting", "wdrc", "device"]).toContain(item.screen);
      expect(item.targetId).toMatch(/^section-/);
    }
  });

  it("provides concise micro-subtitles for technical headers", () => {
    for (const [key, val] of Object.entries(MICRO_SUBTITLES)) {
      expect(val.trim().length, key).toBeGreaterThan(4);
      expect(val.split(/\s+/).length, key).toBeLessThanOrEqual(6);
    }
  });

  it("persists and clears tour dismissal state in storage", () => {
    const map = new Map<string, string>();
    const mockStorage = {
      getItem: (k: string) => map.get(k) ?? null,
      setItem: (k: string, v: string) => {
        map.set(k, v);
      },
      removeItem: (k: string) => {
        map.delete(k);
      },
    };

    expect(readTourDismissed(mockStorage)).toBe(false);
    writeTourDismissed(true, mockStorage);
    expect(map.get(TOUR_DISMISSED_KEY)).toBe("1");
    expect(readTourDismissed(mockStorage)).toBe(true);
    writeTourDismissed(false, mockStorage);
    expect(readTourDismissed(mockStorage)).toBe(false);
  });
});
