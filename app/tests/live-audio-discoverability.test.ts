import { createElement, isValidElement, type ReactElement, type ReactNode } from "react";
import { renderToStaticMarkup } from "react-dom/server";
import { describe, expect, it, vi } from "vitest";
import { DEMO_WELCOME, type AppScreenId } from "../src/content/explainerCopy";
import { PRESETS, cloneAudiogram } from "../src/dsp/audiogram";
import { createProfile } from "../src/dsp/profile";
import { AudioPreviewPanel } from "../src/ui/AudioPreviewPanel";
import { DemoTourBanner } from "../src/ui/DemoTourBanner";
import { openLiveAudio } from "../src/ui/PreviewGuide";

function renderWelcome(onHearLive: () => void) {
  return DemoTourBanner({
    isDemo: true,
    dismissed: false,
    tourActive: false,
    stepIndex: 0,
    currentScreen: "daily",
    onStartTour: () => {},
    onHearLive,
    onSkipWelcome: () => {},
    onStepChange: () => {},
    onCloseTour: () => {},
    onJumpToTarget: () => {},
  });
}

function textOf(node: ReactNode): string {
  if (typeof node === "string" || typeof node === "number") return String(node);
  if (Array.isArray(node)) return node.map(textOf).join("");
  if (isValidElement<{ children?: ReactNode }>(node)) return textOf(node.props.children);
  return "";
}

function findButton(node: ReactNode, label: string): ReactElement<{ onClick: () => void }> | null {
  if (Array.isArray(node)) {
    for (const child of node) {
      const found = findButton(child, label);
      if (found) return found;
    }
    return null;
  }
  if (!isValidElement<{ children?: ReactNode; onClick: () => void }>(node)) return null;
  if (node.type === "button" && textOf(node) === label) return node;
  return findButton(node.props.children, label);
}

describe("live audio discoverability", () => {
  it("opens the headphone preview from the Hear it live button", () => {
    const jump = vi.fn<(screen: AppScreenId, targetId: string) => void>();
    const tree = renderWelcome(() => openLiveAudio(jump));
    const button = findButton(tree, "Hear it live");
    expect(button).not.toBeNull();
    expect(jump).not.toHaveBeenCalled();
    button!.props.onClick();
    expect(jump).toHaveBeenCalledExactlyOnceWith("fitting", "section-audio-preview");
  });

  it("explains live listening and retains the physical safety warning", () => {
    const html = renderToStaticMarkup(renderWelcome(() => {}));
    expect(html).toContain(DEMO_WELCOME.description);
    expect(html).toContain("headphones");
    expect(html).toContain("Test clips are included");
    expect(html).toContain("Pre-bench research only");
    expect(html).toContain("IEC 711 coupler");
    expect(html.indexOf("Start 60-second tour")).toBeLessThan(html.indexOf("Hear it live"));
    expect(html.indexOf("Hear it live")).toBeLessThan(html.indexOf(">Skip<"));
    expect(html).not.toMatch(/[—–]/);
  });

  it("shows three listening steps at the top of the headphone preview", () => {
    const profile = createProfile(cloneAudiogram(PRESETS["mild-sloping-hf"]));
    const html = renderToStaticMarkup(
      createElement(AudioPreviewPanel, {
        profile,
        onUpdateBlend: () => {},
        onUpdateMasker: () => {},
        notify: () => {},
      }),
    );
    const guide = html.match(/<div class="preview-guide">(.*?)<\/div>/s)?.[1] ?? "";
    expect(html).toMatch(/<div class="panel-body"><div class="preview-guide">/);
    const steps = [...guide.matchAll(/<li>(.*?)<\/li>/gs)].map((m) => m[1].replace(/<[^>]+>/g, " ").replace(/\s+/g, " "));
    expect(steps).toHaveLength(3);
    expect(steps[0]).toContain("Press Play.");
    expect(steps[0]).toContain("turn off Silent mode");
    expect(steps[1]).toContain("Compare Unaided and Fitted.");
    expect(steps[1]).toContain("audiogram or 2D pad");
    expect(steps[2]).toContain("Hearing-loss simulation");
    expect(guide).toContain("built-in Speech, Café and Music test clips, not your microphone");
    expect(html).toContain("Play (-18 dB)");
    expect(guide).not.toMatch(/[—–]/);
  });
});
