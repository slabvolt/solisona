import { useCallback, useEffect, useLayoutEffect, useRef, useState } from "react";
import { getAlignedScroll, getDocumentTop, getStickyTop } from "./ui/tourLayout";
import { openLiveAudio } from "./ui/PreviewGuide";
import { DemoTransport } from "./transport/demo";
import { SerialTransport, webSerialSupported } from "./transport/serial";
import { BluetoothTransport, webBluetoothSupported } from "./transport/bluetooth";
import type { LogEntry, Telemetry, Transport, TransportKind } from "./transport/types";
import { emptyTelemetry } from "./transport/types";
import {
  BLEND_MODE_NAMES,
  MASKER_MODE_NAMES,
  OUTPUT_STATES,
  PRESET_NAMES,
  RAW_STREAM_SOURCE_LABELS,
  RawStreamSource,
  SLED_TYPES,
  STREAM_RULE_NAMES,
  STREAM_TYPE_NAMES,
  UUID,
  type ComfortWire,
  type EarSide,
  type RawStreamSourceCode,
  type StreamBlendWire,
} from "./protocol/gatt";
import {
  checkInterauralAsymmetry,
  cloneAudiogram,
  computePta4,
  PRESET_LABELS,
  PRESETS,
  serializeAudiogram,
  serializeAudiogramCsv,
  whoHearingGrade,
  type Audiogram,
} from "./dsp/audiogram";
import {
  DEFAULT_NAL_NL2_OPTIONS,
  fitAudiogram,
  fittingToWire,
  type BandFit,
  type ExperienceLevel,
  type Fitting,
  type NalNl2Options,
} from "./dsp/fitting";
import { appliedCeiling, checkMpo, clampMpo, confirmationsRequired, DEFAULT_MPO_DB_SPL, MAX_MPO_DB_SPL, MIN_MPO_DB_SPL } from "./dsp/mpo";
import {
  createProfile,
  DEFAULT_COMFORT_PROFILE,
  DEFAULT_STREAM_BLEND_PROFILE,
  importAudiogramOrProfileText,
  importJsonText,
  serializeProfile,
  type Profile,
} from "./dsp/profile";
import { downloadText, kvGet, kvSet } from "./state/storage";
import { Dialog, fmtHz, Panel, SafeMuteButton, signed, Slider, Toggle } from "./ui/common";
import { AudiogramChart } from "./ui/AudiogramChart";
import { IOCurve } from "./ui/IOCurve";
import { GainCurveChart, type GainEarMode } from "./ui/GainCurveChart";
import {
  activeRedFlags,
  computeFullFitting,
  createDefaultSafetyState,
  DEFAULT_ACCLIMATISATION_STATE,
  DEFAULT_FINE_TUNE_STATE,
  isSafetyEligible,
  parseAcclimatisationState,
  parseFineTuneState,
  parseSafetyState,
  type AcclimatisationState,
  type FineTune2DState,
  type SafetyEligibilityState,
} from "./dsp/acclimatisation";
import { AudioPreviewPanel } from "./ui/AudioPreviewPanel";
import { SafetyEligibilityDialog } from "./ui/SafetyEligibilityDialog";
import { AcclimatisationPanel } from "./ui/AcclimatisationPanel";
import { FineTunePad } from "./ui/FineTunePad";
import { DemoTourBanner } from "./ui/DemoTourBanner";
import { HelpGlossaryDrawer } from "./ui/HelpGlossaryDrawer";
import { HelpProvider } from "./ui/HelpContext";
import { InfoPopover } from "./ui/InfoPopover";
import {
  MICRO_SUBTITLES,
  readTourDismissed,
  writeTourDismissed,
  type AppScreenId,
  type GlossaryTermId,
} from "./content/explainerCopy";

type View = "daily" | "fitting" | "wdrc" | "device";
type Theme = "light" | "dark";
type MuteMode = "live" | "user" | "boot";

const VIEWS: { id: View; n: string; t: string; s: string }[] = [
  { id: "daily", n: "01", t: "Daily", s: "Control" },
  { id: "fitting", n: "02", t: "Fitting", s: "Audiogram" },
  { id: "wdrc", n: "03", t: "WDRC", s: "8 bands + MPO" },
  { id: "device", n: "04", t: "Device", s: "Link + log" },
];

const PROGRAMS = [
  { id: 0, name: "Quiet", desc: "Omni, front mic" },
  { id: 1, name: "Restaurant", desc: "Cardioid beamformer" },
  { id: 2, name: "Music", desc: "Omni, open response" },
  { id: 3, name: "Calls/Stream", desc: "LE Audio blend" },
];

function params() {
  return new URLSearchParams(location.search);
}

function initialTheme(): Theme {
  const q = params().get("theme");
  if (q === "light" || q === "dark") return q;
  try {
    const s = localStorage.getItem("solisona.theme");
    if (s === "light" || s === "dark") return s;
  } catch {}
  // Dark flagship is the brand default; only an explicit light system preference switches.
  return window.matchMedia?.("(prefers-color-scheme: light)").matches ? "light" : "dark";
}

function cloneProfile(p: Profile): Profile {
  return JSON.parse(JSON.stringify(p)) as Profile;
}

export default function App() {
  const [theme, setTheme] = useState<Theme>(initialTheme);
  const [view, setView] = useState<View>(() => {
    const v = params().get("view");
    return v === "fitting" || v === "wdrc" || v === "device" ? v : "daily";
  });
  const [consented, setConsented] = useState<boolean>(() => {
    if (params().get("consent") === "1") return true;
    try {
      return localStorage.getItem("solisona.safetyAck") === "1";
    } catch {
      return false;
    }
  });

  const [kind, setKind] = useState<TransportKind>("demo");
  const transportRef = useRef<Transport | null>(null);
  const [transport, setTransport] = useState<Transport | null>(null);
  const [telemetry, setTelemetry] = useState<Telemetry>(emptyTelemetry("demo"));
  const [logs, setLogs] = useState<LogEntry[]>([]);
  const [toast, setToast] = useState<string | null>(null);

  const [safetyOpen, setSafetyOpen] = useState(false);
  const [helpOpen, setHelpOpen] = useState(false);
  const [helpTermId, setHelpTermId] = useState<GlossaryTermId | null>(null);
  const [tourDismissed, setTourDismissed] = useState<boolean>(() => readTourDismissed());
  const [tourActive, setTourActive] = useState(false);
  const [tourStep, setTourStep] = useState(0);
  const helpReturnFocusRef = useRef<HTMLElement | null>(null);

  const openGlossary = useCallback((termId?: GlossaryTermId, trigger?: HTMLElement | null) => {
    skipHelpFocusRef.current = false;
    helpReturnFocusRef.current =
      trigger ?? (document.activeElement instanceof HTMLElement ? document.activeElement : null);
    setHelpTermId(termId ?? null);
    setHelpOpen(true);
  }, []);

  const closeGlossary = useCallback(() => {
    setHelpOpen(false);
    const target = helpReturnFocusRef.current;
    helpReturnFocusRef.current = null;
    window.requestAnimationFrame(() => {
      if (skipHelpFocusRef.current) {
        skipHelpFocusRef.current = false;
        return;
      }
      target?.focus({ preventScroll: true });
    });
  }, []);

  const tourActiveRef = useRef(false);
  const jumpRequestRef = useRef<{ screen: AppScreenId; targetId: string; seq: number; focus?: boolean } | null>(null);
  const [jumpRequest, setJumpRequest] = useState<{ screen: AppScreenId; targetId: string; seq: number; focus?: boolean } | null>(null);
  const highlightTimerRef = useRef<number | null>(null);
  const jumpFramesRef = useRef<number[]>([]);
  const spacerRef = useRef<HTMLDivElement>(null);
  const skipHelpFocusRef = useRef(false);
  const focusHelpOnExitRef = useRef(false);
  const viewRef = useRef(view);
  viewRef.current = view;

  const clearHighlight = useCallback(() => {
    if (highlightTimerRef.current !== null) {
      window.clearTimeout(highlightTimerRef.current);
      highlightTimerRef.current = null;
    }
    document.querySelectorAll(".tour-highlight").forEach((el) => el.classList.remove("tour-highlight"));
  }, []);

  const cancelJumpFrames = useCallback(() => {
    jumpFramesRef.current.forEach((id) => window.cancelAnimationFrame(id));
    jumpFramesRef.current = [];
  }, []);

  const alignTarget = useCallback((behavior: ScrollBehavior, mark: boolean) => {
    const request = jumpRequestRef.current;
    if (!request || viewRef.current !== request.screen) return;
    const el = document.getElementById(request.targetId);
    if (!el) return;

    const top = getAlignedScroll(getDocumentTop(el), getStickyTop());
    const spacer = spacerRef.current;
    if (spacer) {
      const spacerHeight = spacer.getBoundingClientRect().height;
      const documentHeight = document.documentElement.scrollHeight;
      const maxWithoutSpacer = Math.max(0, documentHeight - spacerHeight - window.innerHeight);
      const needed = Math.max(0, Math.ceil(top - maxWithoutSpacer));
      spacer.style.height = needed + "px";
    }

    const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
    window.scrollTo({ top, behavior: reduced ? "instant" : behavior });

    if (mark) {
      clearHighlight();
      el.classList.add("tour-highlight");
      if (!tourActiveRef.current && !request.focus) {
        highlightTimerRef.current = window.setTimeout(() => {
          el.classList.remove("tour-highlight");
          highlightTimerRef.current = null;
        }, 1800);
      }
      if (request.focus) {
        const heading = el.querySelector<HTMLElement>("h2") ?? el;
        heading.tabIndex = -1;
        heading.focus({ preventScroll: true });
      }
    } else if (tourActiveRef.current || request.focus) {
      el.classList.add("tour-highlight");
    }
  }, [clearHighlight]);

  const scheduleAlign = useCallback((behavior: ScrollBehavior, mark: boolean) => {
    cancelJumpFrames();
    const first = window.requestAnimationFrame(() => {
      const second = window.requestAnimationFrame(() => {
        jumpFramesRef.current = [];
        alignTarget(behavior, mark);
      });
      jumpFramesRef.current = [second];
    });
    jumpFramesRef.current = [first];
  }, [alignTarget, cancelJumpFrames]);

  const jumpToTarget = useCallback((screen: AppScreenId, targetId: string, focus = false) => {
    skipHelpFocusRef.current = true;
    const request = {
      screen,
      targetId,
      seq: (jumpRequestRef.current?.seq ?? 0) + 1,
      focus,
    };
    jumpRequestRef.current = request;
    clearHighlight();
    setView(screen);
    setJumpRequest(request);
  }, [clearHighlight]);

  useLayoutEffect(() => {
    if (jumpRequest) scheduleAlign("smooth", true);
  }, [jumpRequest, scheduleAlign]);

  useEffect(() => {
    const onResize = () => {
      if (jumpRequestRef.current && (tourActiveRef.current || jumpRequestRef.current.focus || highlightTimerRef.current !== null)) {
        scheduleAlign("instant", false);
      }
    };
    window.addEventListener("resize", onResize);
    window.addEventListener("orientationchange", onResize);
    window.visualViewport?.addEventListener("resize", onResize);
    return () => {
      window.removeEventListener("resize", onResize);
      window.removeEventListener("orientationchange", onResize);
      window.visualViewport?.removeEventListener("resize", onResize);
    };
  }, [scheduleAlign]);

  useEffect(() => () => {
    cancelJumpFrames();
    clearHighlight();
  }, [cancelJumpFrames, clearHighlight]);

  const hearLive = useCallback(() => {
    openLiveAudio((screen, targetId) => jumpToTarget(screen, targetId, true));
  }, [jumpToTarget]);

  const startTour = useCallback(() => {
    tourActiveRef.current = true;
    skipHelpFocusRef.current = true;
    setTourStep(0);
    setTourActive(true);
    jumpToTarget("daily", "section-daily-head");
  }, [jumpToTarget]);

  const skipTourWelcome = useCallback(() => {
    setTourDismissed(true);
    writeTourDismissed(true);
    window.requestAnimationFrame(() => {
      document.querySelector<HTMLElement>(".topbar-help-btn")?.focus({ preventScroll: true });
    });
  }, []);

  const closeTour = useCallback(() => {
    tourActiveRef.current = false;
    cancelJumpFrames();
    clearHighlight();
    jumpRequestRef.current = null;
    setJumpRequest(null);
    focusHelpOnExitRef.current = true;
    // Keep the current content from disappearing when the tour releases its extra space.
    const maxScroll = Math.max(
      0,
      document.documentElement.scrollHeight -
        (spacerRef.current?.getBoundingClientRect().height ?? 0) -
        window.innerHeight,
    );
    if (window.scrollY > maxScroll) window.scrollTo({ top: maxScroll, behavior: "instant" });
    setTourActive(false);
    setTourDismissed(true);
    writeTourDismissed(true);
  }, [cancelJumpFrames, clearHighlight]);

  useLayoutEffect(() => {
    if (!tourActive && focusHelpOnExitRef.current) {
      focusHelpOnExitRef.current = false;
      document.querySelector<HTMLElement>(".topbar-help-btn")?.focus({ preventScroll: true });
    }
  }, [tourActive]);

  const [profile, setProfile] = useState<Profile>(() => {
    const p = createProfile(cloneAudiogram(PRESETS["mild-sloping-hf"]));
    try {
      const raw = localStorage.getItem("solisona.safetyState");
      if (raw) p.safety = parseSafetyState(JSON.parse(raw));
    } catch {}
    return p;
  });
  const [slotA, setSlotA] = useState<Profile | null>(null);
  const [loaded, setLoaded] = useState(false);

  const notify = useCallback((msg: string) => {
    setToast(msg);
    window.setTimeout(() => setToast((t) => (t === msg ? null : t)), 3600);
  }, []);

  // Theme
  useEffect(() => {
    document.documentElement.setAttribute("data-theme", theme);
    try {
      localStorage.setItem("solisona.theme", theme);
    } catch {}
    const meta = document.querySelector('meta[name="theme-color"]:not([media])');
    if (meta) meta.setAttribute("content", theme === "dark" ? "#0B0F12" : "#F5F8F8");
  }, [theme]);

  // Load saved profile
  useEffect(() => {
    kvGet<Profile>("profile").then((p) => {
      if (p && p.schema === "solisona.profile") {
        let localSafety = p.safety ? parseSafetyState(p.safety) : createDefaultSafetyState();
        if (!p.safety) {
          try {
            const raw = localStorage.getItem("solisona.safetyState");
            if (raw) localSafety = parseSafetyState(JSON.parse(raw));
          } catch {}
        }
        setProfile({
          ...p,
          stream_blend: { ...DEFAULT_STREAM_BLEND_PROFILE, ...(p.stream_blend ?? {}) },
          comfort: { ...DEFAULT_COMFORT_PROFILE, ...(p.comfort ?? {}) },
          acclimatisation: parseAcclimatisationState(p.acclimatisation),
          fine_tune: parseFineTuneState(p.fine_tune),
          safety: localSafety,
        });
      }
      setLoaded(true);
    });
  }, []);
  useEffect(() => {
    if (loaded) void kvSet("profile", profile);
  }, [profile, loaded]);

  // Transport lifecycle
  useEffect(() => {
    let cancelled = false;
    const t: Transport = kind === "serial" ? new SerialTransport() : kind === "bluetooth" ? new BluetoothTransport() : new DemoTransport();
    transportRef.current = t;
    setTransport(t);
    const unsub = t.subscribe((tel) => !cancelled && setTelemetry(tel));
    const unlog = t.onLog((e) => !cancelled && setLogs((l) => [...l.slice(-199), e]));
    if (kind === "demo") t.connect().catch((e) => notify((e as Error).message));
    return () => {
      cancelled = true;
      unsub();
      unlog();
      void t.disconnect();
    };
  }, [kind, notify]);

  const run = useCallback(
    async (fn: (t: Transport) => Promise<unknown>, ok?: string) => {
      const t = transportRef.current;
      if (!t) return;
      try {
        await fn(t);
        if (ok) notify(ok);
      } catch (e) {
        notify((e as Error).message);
      }
    },
    [notify],
  );

  const connected = telemetry.connection === "connected";
  const caps = transport?.capabilities;
  const ears = telemetry.ears;
  const anyArmed = (["left", "right"] as EarSide[]).some((s) => ears[s]?.status.outputState === 1);
  const userMuted = (["left", "right"] as EarSide[]).some((s) => ears[s]?.status.outputState === 2);
  const benchMuted = telemetry.bench ? !telemetry.bench.outputArmed : false;
  const muteMode: MuteMode = kind === "serial" ? (benchMuted ? "boot" : "live") : anyArmed ? "live" : userMuted ? "user" : "boot";
  const isMuted = muteMode !== "live";
  const activePreset = ears.left?.status.activePreset ?? ears.right?.status.activePreset ?? 0;

  const toggleMute = () => {
    if (kind === "serial") {
      if (benchMuted) {
        if (window.confirm("Arm the Teensy bench output? Only do this after the IEC 711 MPO check.")) void run((t) => t.arm());
      } else void run((t) => t.setSafeMute(true));
      return;
    }
    if (userMuted) void run((t) => t.setSafeMute(false));
    else if (!anyArmed) {
      const calibrated = (["left", "right"] as EarSide[]).every((s) => !ears[s] || ears[s]!.status.flags.calibrationValid);
      if (!calibrated) {
        notify("Arm refused: no valid IEC 711 coupler calibration record. The ears stay boot muted.");
        return;
      }
      void run((t) => t.arm(), "Output armed");
    } else void run((t) => t.setSafeMute(true));
  };

  const safetyState: SafetyEligibilityState = profile.safety ?? createDefaultSafetyState();
  const saveSafety = (next: SafetyEligibilityState) => {
    setProfile((prev) => ({ ...prev, safety: next }));
    setConsented(true);
    setSafetyOpen(false);
    try {
      localStorage.setItem("solisona.safetyAck", "1");
      localStorage.setItem("solisona.safetyState", JSON.stringify(next));
    } catch {}
    const rfCount = activeRedFlags(next).length;
    notify(
      rfCount > 0
        ? "Safety status saved — ENT / medical evaluation recommended before self-fitting"
        : "Safety & eligibility check saved offline",
    );
  };

  const linkLabel = kind === "demo" ? "Demo pair" : kind === "serial" ? "Teensy USB" : "BLE GATT";

  return (
    <HelpProvider value={{ openGlossary }}>
    <div className="app">
      <header className="topbar">
        <div className="brand">
          <img className="lockup-light" src="./brand/solisona-lockup-light.svg" alt="Solisona" width={175} height={40} />
          <img className="lockup-dark" src="./brand/solisona-lockup-dark.svg" alt="Solisona" width={175} height={40} />
          <span className="brand-sub">Companion, Stage 1</span>
        </div>
        <div className="topbar-mid">
          <div className="readout keep">
            <span className="k">Link</span>
            <span className="v">
              <i className={"dot" + (connected ? " on" : telemetry.connection === "error" ? " warn" : "")} aria-hidden="true" />
              <span className="long">{linkLabel} · {telemetry.connection}</span>
              <span className="short">{kind === "demo" ? "Demo" : kind === "serial" ? "USB" : "BLE"}</span>
            </span>
          </div>
          <div className="readout hide-md">
            <span className="k">Program</span>
            <span className="v">{caps?.presets === false ? "n/a" : PRESET_NAMES[activePreset]}</span>
          </div>
          <div className="readout hide-md">
            <span className="k">Latency</span>
            <span className="v">{telemetry.latencyMs !== null ? telemetry.latencyMs.toFixed(2) + " ms" : "n/a"}</span>
          </div>
          <div className="readout hide-md">
            <span className="k">Output</span>
            <span className="v">{kind === "serial" ? (telemetry.bench ? (telemetry.bench.outputArmed ? "armed" : "muted") : "n/a") : anyArmed ? "armed" : userMuted ? "SafeMute" : "boot muted"}</span>
          </div>
        </div>
        <div className="topbar-actions">
          <button
            type="button"
            className="topbar-help-btn"
            aria-label="Open Help and Glossary"
            aria-haspopup="dialog"
            aria-expanded={helpOpen}
            onClick={(e) => openGlossary(undefined, e.currentTarget)}
          >
            <span className="topbar-help-icon" aria-hidden="true">?</span>
            <span>Help</span>
          </button>
          <div className="theme-toggle" role="group" aria-label="Theme">
            <button type="button" aria-pressed={theme === "light"} onClick={() => setTheme("light")} title="Cool Porcelain (light)">
              Porcelain
            </button>
            <button type="button" aria-pressed={theme === "dark"} onClick={() => setTheme("dark")} title="Smoky Teal on Charcoal (dark)">
              Charcoal
            </button>
          </div>
        </div>
      </header>

      <div className="safetystrip" role="note">
        <span className="tag">Ear safety</span>
        <span>Experimental open-source tool, not a cleared medical device. Verify MPO on an IEC 711 / 2 cm³ coupler before in-ear use.</span>
        <button type="button" className="btn small safety-strip-btn" onClick={() => setSafetyOpen(true)}>
          Safety check
        </button>
      </div>

      {(telemetry.connection !== "connected" || telemetry.message) && (
        <div className={"link-banner" + (telemetry.connection === "error" ? " error" : telemetry.connection === "connecting" ? " connecting" : "")} role="status">
          <p>
            {telemetry.connection === "connecting"
              ? "Connecting to the " + linkLabel + ". Controls stay in place until the link is ready."
              : telemetry.connection === "error"
                ? (telemetry.message ?? "The link failed.") + " Retry the same transport, or switch to the demo simulator."
                : telemetry.connection === "disconnected"
                  ? "No ears are connected. Try the simulator, or connect BLE or serial from Device."
                  : telemetry.message}
          </p>
          <div className="btn-row">
            {kind !== "demo" && (
              <button type="button" className="btn primary" onClick={() => setKind("demo")}>
                Try Simulator
              </button>
            )}
            {telemetry.connection !== "connecting" && kind !== "demo" && (
              <button type="button" className="btn" onClick={() => run((t) => t.connect())}>
                {kind === "serial" ? "Connect Serial" : "Connect BLE"}
              </button>
            )}
            {kind === "demo" && telemetry.connection !== "connected" && telemetry.connection !== "connecting" && (
              <button type="button" className="btn primary" onClick={() => run((t) => t.connect())}>
                Reconnect simulator
              </button>
            )}
            <button type="button" className="btn" onClick={() => setView("device")}>
              Open Device
            </button>
          </div>
        </div>
      )}

      <div className="mobile-mute">
        <SafeMuteButton muted={isMuted} mode={muteMode} onToggle={toggleMute} disabled={!connected} compact />
      </div>

      <div className="layout">
        <nav className="rail" aria-label="Screens">
          {VIEWS.map((v) => (
            <button key={v.id} type="button" aria-current={view === v.id ? "page" : undefined} onClick={() => setView(v.id)}>
              <span className="n">{v.n}</span>
              <span>
                <span className="t">{v.t}</span>
                <span className="s">{v.s}</span>
              </span>
            </button>
          ))}
          <div className="rail-foot">
            <span className="mono">ADAU1787</span>
            {" · "}
            <span className="mono">nRF5340</span>
            <br />
            AGPL-3.0-or-later
          </div>
        </nav>

        <main>
          <DemoTourBanner
            onHearLive={hearLive}
            isDemo={kind === "demo"}
            dismissed={tourDismissed}
            tourActive={tourActive}
            stepIndex={tourStep}
            currentScreen={view}
            onStartTour={startTour}
            onSkipWelcome={skipTourWelcome}
            onStepChange={setTourStep}
            onCloseTour={closeTour}
            onJumpToTarget={jumpToTarget}
          />
          {view === "daily" && (
            <DailyView
              kind={kind}
              telemetry={telemetry}
              caps={caps}
              isMuted={isMuted}
              muteMode={muteMode}
              toggleMute={toggleMute}
              activePreset={activePreset}
              run={run}
              profile={profile}
              setProfile={setProfile}
            />
          )}
          {view === "fitting" && (
            <FittingView profile={profile} setProfile={setProfile} slotA={slotA} setSlotA={setSlotA} notify={notify} run={run} caps={caps} connected={connected} />
          )}
          {view === "wdrc" && <WdrcView profile={profile} setProfile={setProfile} slotA={slotA} telemetry={telemetry} notify={notify} caps={caps} kind={kind} transport={transport} />}
          {view === "device" && (
            <DeviceView
              kind={kind}
              setKind={setKind}
              telemetry={telemetry}
              logs={logs}
              transport={transport}
              run={run}
              notify={notify}
              profile={profile}
              setProfile={setProfile}
              onOpenSafety={() => setSafetyOpen(true)}
            />
          )}
        </main>
      </div>

      <footer className="footer">
        <span>Solisona companion. Offline-first. No account. Vercel Web Analytics counts page visits.</span>
        <span className="mono">github.com/slabvolt/solisona</span>
      </footer>
      {(tourActive || jumpRequest?.focus) && <div ref={spacerRef} className="demo-tour-spacer" aria-hidden="true" />}

      <nav className="mobile-nav" aria-label="Screens">
        {VIEWS.map((v) => (
          <button key={v.id} type="button" aria-current={view === v.id ? "page" : undefined} onClick={() => setView(v.id)}>
            <span className="n">{v.n}</span>
            <span className="t">{v.t}</span>
          </button>
        ))}
      </nav>

      {(!consented || safetyOpen) && (
        <SafetyEligibilityDialog
          initialState={safetyState}
          onSave={saveSafety}
          onClose={() => setSafetyOpen(false)}
          canDismiss={consented}
        />
      )}

      <HelpGlossaryDrawer
        open={helpOpen}
        highlightedTermId={helpTermId}
        onClose={closeGlossary}
        onReplayTour={startTour}
        onOpenSafety={() => setSafetyOpen(true)}
        onJumpToTarget={jumpToTarget}
      />

      {toast && (
        <div className="toast" role="status">
          {toast}
        </div>
      )}
    </div>
    </HelpProvider>
  );
}

type Run = (fn: (t: Transport) => Promise<unknown>, ok?: string) => Promise<void>;

// ---------------------------------------------------------------------------
// Daily Control
// ---------------------------------------------------------------------------

function EarStrip({ side, telemetry, ceiling }: { side: EarSide; telemetry: Telemetry; ceiling: number }) {
  const e = telemetry.ears[side];
  const bench = telemetry.bench;
  if (!e && bench) {
    const peak = side === "left" ? bench.peakL : bench.peakR;
    return (
      <div className={"ear " + side}>
        <div className="ear-top">
          <div className="ear-id">
            <span className="ear-letter">{side === "left" ? "L" : "R"}</span>
            <span className="ear-sled">Teensy bench</span>
          </div>
          <span className={"ear-state " + (bench.outputArmed ? "armed" : "muted")}>{bench.outputArmed ? "armed" : "muted"}</span>
        </div>
        <Meter label="OUT" value={peak} max={1} unit="FS" side={side} />
        <div className="kv">
          <div>
            <span className="k">Peak</span>
            <span className="v">{peak.toFixed(3)}</span>
          </div>
          <div>
            <span className="k">Limiter</span>
            <span className="v">{bench.ceilingFraction.toFixed(2)} FS</span>
          </div>
          <div>
            <span className="k">Log</span>
            <span className="v">{bench.logging}</span>
          </div>
        </div>
      </div>
    );
  }
  if (!e) {
    return (
      <div className={"ear " + side}>
        <div className="ear-top">
          <div className="ear-id">
            <span className="ear-letter">{side === "left" ? "L" : "R"}</span>
            <span className="ear-sled">Not connected</span>
          </div>
        </div>
      </div>
    );
  }
  const s = e.status;
  const pct = s.batteryPct;
  const filled = pct === null ? 0 : Math.round((pct / 100) * 20);
  const stateName = OUTPUT_STATES[s.outputState] ?? "unknown";
  return (
    <div className={"ear " + side}>
      <div className="ear-top">
        <div className="ear-id">
          <span className="ear-letter">{side === "left" ? "L" : "R"}</span>
          <span className="ear-sled">{SLED_TYPES[s.sledType] ?? "unknown"}</span>
        </div>
        <span className={"ear-state " + (s.outputState === 1 ? "armed" : "muted")}>{stateName}</span>
      </div>
      <div className="batt">
        <div className="batt-pct">
          {pct === null ? "--" : pct}
          <small>%</small>
        </div>
        <div>
          <div className="cells" role="meter" aria-label={(side === "left" ? "Left" : "Right") + " battery"} aria-valuemin={0} aria-valuemax={100} aria-valuenow={pct ?? 0}>
            {Array.from({ length: 20 }, (_, i) => (
              <i key={i} className={i < filled ? "f" : ""} />
            ))}
          </div>
          <div className="batt-meta">
            {s.battMv} mV · {s.runtimeMin === null ? "--" : Math.floor(s.runtimeMin / 60) + " h " + (s.runtimeMin % 60) + " min"} left
          </div>
        </div>
      </div>
      <div className="meter">
        <Meter label="IN" value={e.inputDbSpl} max={120} unit="dB" side={side} dim />
        <Meter label="OUT" value={s.outputState === 1 ? e.levelDbSpl : 0} max={120} unit="dB" side={side} ceiling={s.mpoAppliedDbSpl || ceiling} />
      </div>
      <div className="kv">
        <div>
          <span className="k">MPO applied</span>
          <span className="v">{s.mpoAppliedDbSpl.toFixed(1)} dB SPL</span>
        </div>
        <div>
          <span className="k">IEC 711 cal</span>
          <span className="v">{s.flags.calibrationValid ? "valid" : "missing"}</span>
        </div>
        <div>
          <span className="k">Sync</span>
          <span className="v">{s.flags.peerInSync ? "seq " + s.syncSeq : "peer lost"}</span>
        </div>
      </div>
    </div>
  );
}

function Meter({ label, value, max, unit, side, ceiling, dim }: { label: string; value: number; max: number; unit: string; side: EarSide; ceiling?: number; dim?: boolean }) {
  const pct = Math.max(0, Math.min(100, (value / max) * 100));
  return (
    <div className={"meter-row " + side} style={dim ? { opacity: 0.55 } : undefined}>
      <span className="k">{label}</span>
      <div className="meter-track">
        <div className="meter-fill" style={{ width: pct + "%" }} />
        {ceiling !== undefined && <div className="meter-ceil" style={{ left: (ceiling / max) * 100 + "%" }} title={"Ceiling " + ceiling.toFixed(1)} />}
      </div>
      <span className="meter-val">
        {max === 1 ? value.toFixed(3) : value.toFixed(1)} {unit}
      </span>
    </div>
  );
}

function DailyView({
  kind,
  telemetry,
  caps,
  isMuted,
  muteMode,
  toggleMute,
  activePreset,
  run,
  profile,
  setProfile,
}: {
  kind: TransportKind;
  telemetry: Telemetry;
  caps: Transport["capabilities"] | undefined;
  isMuted: boolean;
  muteMode: MuteMode;
  toggleMute: () => void;
  activePreset: number;
  run: Run;
  profile: Profile;
  setProfile: (p: Profile) => void;
}) {
  const connected = telemetry.connection === "connected";
  const [tilt, setTilt] = useState({ bass: 0, speech: 0, treble: 0 });
  const [recConsent, setRecConsent] = useState(false);
  const [recSource, setRecSource] = useState<RawStreamSourceCode>(RawStreamSource.Diag3Ch);

  const blendProf = profile.stream_blend ?? DEFAULT_STREAM_BLEND_PROFILE;
  const comfortProf = profile.comfort ?? DEFAULT_COMFORT_PROFILE;
  const blendWire: StreamBlendWire = {
    mode: blendProf.mode,
    blendPct: blendProf.blend_pct,
    autoDuck: blendProf.auto_duck,
    duckDb: blendProf.duck_db,
    releaseMs: blendProf.release_ms,
    attackMs: blendProf.attack_ms,
    ruleCalls: blendProf.rule_calls,
    ruleMedia: blendProf.rule_media,
    ruleNotifications: blendProf.rule_notifications,
    shortSoundMs: blendProf.short_sound_ms,
    streamDetected: telemetry.blend?.streamDetected,
    activeType: telemetry.blend?.activeType,
    appliedStreamPct: telemetry.blend?.appliedStreamPct,
  };
  const comfortWire: ComfortWire = {
    windMode: comfortProf.wind_mode,
    ownVoice: comfortProf.own_voice,
    maskerMode: comfortProf.masker_mode,
    maskerLevel: comfortProf.masker_level,
    tapDouble: comfortProf.tap_double,
    tapTriple: comfortProf.tap_triple,
    windDetected: telemetry.comfort?.windDetected,
    maskerPlaying: telemetry.comfort?.maskerPlaying,
  };

  const updateBlend = (patch: Partial<typeof blendProf>) => {
    const nextProf = { ...blendProf, ...patch };
    setProfile({ ...profile, stream_blend: nextProf });
    const wire: StreamBlendWire = {
      mode: nextProf.mode,
      blendPct: nextProf.blend_pct,
      autoDuck: nextProf.auto_duck,
      duckDb: nextProf.duck_db,
      releaseMs: nextProf.release_ms,
      attackMs: nextProf.attack_ms,
      ruleCalls: nextProf.rule_calls,
      ruleMedia: nextProf.rule_media,
      ruleNotifications: nextProf.rule_notifications,
      shortSoundMs: nextProf.short_sound_ms,
    };
    if (connected) void run((t) => t.setStreamBlend(wire));
  };

  const updateComfort = (patch: Partial<typeof comfortProf>) => {
    const nextProf = { ...comfortProf, ...patch };
    setProfile({ ...profile, comfort: nextProf });
    const wire: ComfortWire = {
      windMode: nextProf.wind_mode,
      ownVoice: nextProf.own_voice,
      maskerMode: nextProf.masker_mode,
      maskerLevel: nextProf.masker_level,
      tapDouble: nextProf.tap_double,
      tapTriple: nextProf.tap_triple,
    };
    if (connected) void run((t) => t.setComfort(wire));
  };
  const l = telemetry.ears.left;
  const r = telemetry.ears.right;
  const linked = telemetry.linked;
  const volL = l?.status.volumeTrimDb ?? 0;
  const volR = r?.status.volumeTrimDb ?? 0;
  const recording = kind === "serial" ? !!telemetry.bench && telemetry.bench.logging !== "off" : !!telemetry.raw.left?.state || !!telemetry.raw.right?.state;
  const presetsOk = !!caps?.presets && connected;
  const volOk = !!caps?.volume && connected;
  const calMissing = (["left", "right"] as EarSide[]).some((s) => telemetry.ears[s] && !telemetry.ears[s]!.status.flags.calibrationValid);

  const setTiltPart = (k: "bass" | "speech" | "treble", v: number) => {
    const next = { ...tilt, [k]: v };
    setTilt(next);
    void run((t) => t.setToneTilt(next.bass, next.speech, next.treble));
  };

  return (
    <div className="view">
      <div id="section-daily-head" className="view-head">
        <div>
          <h1>Daily control</h1>
          <p>Blend, comfort, programs, and volume. The hearing path runs on the ADAU1787 whether or not this app is connected.</p>
        </div>
      </div>

      {calMissing && (
        <div className="safety-banner" role="status">
          <strong>IEC 711 calibration missing</strong>
          <p>Outputs stay boot muted until a valid coupler calibration record is stored. Arming is refused without that record.</p>
        </div>
      )}

      {!connected && (
        <div className="empty-state">
          <h2>No ears connected</h2>
          <p>Start with the demo simulator, or connect BLE or serial from Device. Daily controls stay visible and disabled until a link is up.</p>
        </div>
      )}

      <div className="everyday-grid">
            <Panel
              id="section-stream-blend"
              className="lead"
              title="Mic / Stream Blend"
              subtitle={MICRO_SUBTITLES.streamBlend}
              helpTerm="stream-blend"
              meta={
                blendWire.streamDetected
                  ? `${STREAM_TYPE_NAMES[blendWire.activeType ?? 0]} · ${blendWire.appliedStreamPct ?? 0}% stream`
                  : "0x0007"
              }
            >
              <div className="btn-row" style={{ marginBottom: 12, justifyContent: "space-between" }}>
                <div className="seg" role="group" aria-label="Blend mode">
                  {BLEND_MODE_NAMES.map((name, idx) => (
                    <button
                      key={name}
                      type="button"
                      aria-pressed={blendProf.mode === idx}
                      onClick={() => updateBlend({ mode: idx })}
                    >
                      {name}
                    </button>
                  ))}
                </div>
                <span className="inline-help-label">
                  <Toggle
                    pressed={blendProf.auto_duck}
                    disabled={blendProf.mode !== 1}
                    onChange={(v) => updateBlend({ auto_duck: v })}
                    label={`Auto-duck (-${blendProf.duck_db} dB)`}
                  />
                  <InfoPopover termId="auto-duck" />
                </span>
              </div>

              <div className="grid-2">
                <Slider
                  id="blend-pct"
                  label="Room to stream balance"
                  value={blendProf.blend_pct}
                  min={0}
                  max={100}
                  step={5}
                  unit="%"
                  disabled={blendProf.mode !== 1}
                  onChange={(v) => updateBlend({ blend_pct: v })}
                />
                <Slider
                  id="blend-release"
                  label="Release crossfade"
                  value={blendProf.release_ms}
                  min={100}
                  max={1000}
                  step={25}
                  unit="ms"
                  onChange={(v) => updateBlend({ release_ms: v })}
                />
              </div>

              <div className="grid-3" style={{ marginTop: 12 }}>
                {(
                  [
                    ["rule_calls", "Calls"],
                    ["rule_media", "Media"],
                    ["rule_notifications", "Notifications"],
                  ] as const
                ).map(([field, label]) => (
                  <label key={field} className="field">
                    <span className="k">{label} rule</span>
                    <select
                      value={blendProf[field]}
                      onChange={(e) => updateBlend({ [field]: Number(e.target.value) })}
                    >
                      {STREAM_RULE_NAMES.map((rname, ridx) => (
                        <option key={rname} value={ridx}>{rname}</option>
                      ))}
                    </select>
                  </label>
                ))}
              </div>
              <p className="note">
                Follows active stream audio, not the Bluetooth link. Notifications default to Ignore so room mics stay open.
              </p>
            </Panel>

            <Panel
              id="section-comfort"
              className="lead"
              title="Comfort"
              subtitle={MICRO_SUBTITLES.comfort}
              meta={comfortWire.maskerPlaying ? "masker live, pre-MPO" : "0x0008"}
            >
              <div className="btn-row" style={{ marginBottom: 12 }}>
                <Toggle
                  pressed={comfortProf.wind_mode}
                  onChange={(v) => updateComfort({ wind_mode: v })}
                  label="Wind rumble roll-off"
                />
                <span className="inline-help-label">
                  <Toggle
                    pressed={comfortProf.own_voice}
                    onChange={(v) => updateComfort({ own_voice: v })}
                    label="Own-voice attenuation"
                  />
                  <InfoPopover termId="own-voice-venting" />
                </span>
              </div>
              <div className="grid-2" style={{ alignItems: "end" }}>
                <div className="field">
                  <span className="k inline-help-label">
                    <span>Tinnitus / focus masker</span>
                    <InfoPopover termId="tinnitus-masker" />
                  </span>
                  <div className="seg" role="group" aria-label="Masker mode">
                    {MASKER_MODE_NAMES.map((mname, midx) => (
                      <button
                        key={mname}
                        type="button"
                        aria-pressed={comfortProf.masker_mode === midx}
                        onClick={() => updateComfort({ masker_mode: midx })}
                      >
                        {mname.replace(" noise", "")}
                      </button>
                    ))}
                  </div>
                </div>
                <Slider
                  id="masker-level"
                  label="Masker level"
                  value={comfortProf.masker_level}
                  min={0}
                  max={100}
                  step={5}
                  unit="%"
                  disabled={comfortProf.masker_mode === 0}
                  onChange={(v) => updateComfort({ masker_level: v })}
                />
              </div>
            </Panel>
      </div>

      <Panel title="Pair" subtitle={MICRO_SUBTITLES.pair} meta={telemetry.sync ? "sync seq " + telemetry.sync.syncSeq + (linked ? " · linked" : " · split") : kind === "serial" ? "bench" : "no link"}>
        <div className="ears" style={{ margin: -16 }}>
          <EarStrip side="left" telemetry={telemetry} ceiling={profile.mpo.left.applied_ceiling_db_spl} />
          <EarStrip side="right" telemetry={telemetry} ceiling={profile.mpo.right.applied_ceiling_db_spl} />
        </div>
      </Panel>

      <div className="daily-grid">
        <div className="stack">
          <Panel title="Programs" subtitle={MICRO_SUBTITLES.programs} meta={presetsOk ? "0x0002" : "not available on this link"}>
            <div className="programs" role="group" aria-label="Program">
              {PROGRAMS.map((p) => (
                <button key={p.id} type="button" aria-pressed={activePreset === p.id} disabled={!presetsOk} onClick={() => run((t) => t.setPreset(p.id))}>
                  <span className="pn">P{p.id + 1}</span>
                  <span>
                    <span className="pt" style={{ display: "block" }}>
                      {p.name}
                    </span>
                    <span className="pd">{p.desc}</span>
                  </span>
                </button>
              ))}
            </div>
          </Panel>

          <Panel
            title="Volume and tone"
            subtitle={MICRO_SUBTITLES.volumeTone}
            actions={<Toggle pressed={linked} disabled={!volOk} onChange={(v) => run((t) => t.setLinked(v))} label={linked ? "L/R linked" : "L/R split"} />}
          >
            <div className="grid-2">
              <Slider id="vol-l" label={linked ? "Volume trim (L + R)" : "Volume trim L"} value={volL} min={-20} max={10} step={1} unit="dB" disabled={!volOk} format={(v) => signed(v, 0)} onChange={(v) => run((t) => t.setVolumeTrim(linked ? "both" : "left", v))} />
              <Slider id="vol-r" label="Volume trim R" value={linked ? volL : volR} min={-20} max={10} step={1} unit="dB" disabled={!volOk || linked} format={(v) => signed(v, 0)} onChange={(v) => run((t) => t.setVolumeTrim("right", v))} />
            </div>
            <div className="grid-3" style={{ marginTop: 16 }}>
              <Slider id="tilt-bass" label="Bass" value={tilt.bass} min={-6} max={6} step={1} unit="dB" disabled={!volOk} format={(v) => signed(v, 0)} onChange={(v) => setTiltPart("bass", v)} />
              <Slider id="tilt-speech" label="Speech" value={tilt.speech} min={-6} max={6} step={1} unit="dB" disabled={!volOk} format={(v) => signed(v, 0)} onChange={(v) => setTiltPart("speech", v)} />
              <Slider id="tilt-treble" label="Treble" value={tilt.treble} min={-6} max={6} step={1} unit="dB" disabled={!volOk} format={(v) => signed(v, 0)} onChange={(v) => setTiltPart("treble", v)} />
            </div>
            <p className="note">
              Trim and tilt sit on top of the fitting. They never change the MPO ceiling.
            </p>
          </Panel>
        </div>

        <div className="stack">
          <div className="desktop-mute">
            <SafeMuteButton muted={isMuted} mode={muteMode} onToggle={toggleMute} disabled={!connected} />
          </div>

          <Panel title="Diagnostic speaker recording" subtitle={MICRO_SUBTITLES.diagnosticRecording} helpTerm="wav-logging-gatt" meta={kind === "serial" ? "Teensy microSD, 48 kHz" : "0x0006"}>
            <div className="kv" style={{ borderTop: 0, marginBottom: 12 }}>
              <div>
                <span className="k">State</span>
                <span className="v">{recording ? "recording" : "idle"}</span>
              </div>
              <div>
                <span className="k">Capture</span>
                <span className="v">{RAW_STREAM_SOURCE_LABELS[recSource]}</span>
              </div>
              <div>
                <span className="k">Dropped</span>
                <span className="v">{kind === "serial" ? "n/a" : (telemetry.raw.left?.droppedFrames ?? 0) + " L / " + (telemetry.raw.right?.droppedFrames ?? 0) + " R"}</span>
              </div>
            </div>
            <div className="seg" role="group" aria-label="Recording source" style={{ marginBottom: 12 }}>
              {(
                [
                  [RawStreamSource.PostMpo, "Post-MPO"],
                  [RawStreamSource.Diag3Ch, "3-Ch Raw+MPO"],
                  [RawStreamSource.RawFront, "Raw Front"],
                ] as const
              ).map(([src, label]) => (
                <button
                  key={src}
                  type="button"
                  disabled={recording}
                  aria-pressed={recSource === src}
                  onClick={() => setRecSource(src)}
                >
                  {label}
                </button>
              ))}
            </div>
            {kind !== "serial" && (
              <div className="meter" style={{ marginBottom: 12 }}>
                <Meter label="L" value={l?.inputDbSpl ?? 0} max={120} unit="dB" side="left" />
                <Meter label="R" value={r?.inputDbSpl ?? 0} max={120} unit="dB" side="right" />
              </div>
            )}
            <p className="help" style={{ marginBottom: 12 }}>
              {kind === "serial"
                ? "Logs time-aligned 16-bit 48 kHz WAV to Teensy microSD (3-Ch: Raw Front | Raw Rear | Exact Post-MPO Speaker Feed)."
                : "Stage 1 controls GATT 0x0006 capture source (Post-MPO or 3-Ch diagnostic stream). L2CAP audio transfer runs in Stage 2 mobile."}
            </p>
            {!recording && (
              <label style={{ display: "flex", gap: 8, alignItems: "flex-start", fontSize: 13.5, marginBottom: 12, minHeight: 44 }}>
                <input type="checkbox" checked={recConsent} onChange={(e) => setRecConsent(e.target.checked)} style={{ width: 20, height: 20, marginTop: 2 }} />
                <span>Recordings of conversations are personal data. Everyone recorded should agree first.</span>
              </label>
            )}
            <button
              type="button"
              className={"btn" + (recording ? "" : " primary")}
              disabled={!connected || (!recording && !recConsent)}
              onClick={() => run((t) => t.setRecording(!recording, recSource), recording ? "Recording stopped" : "Recording started")}
            >
              {recording ? (kind === "serial" ? "Stop (STOP)" : "Stop recording") : kind === "serial" ? "Start SD WAV log" : "Start recording"}
            </button>
          </Panel>

          <Panel title="Link" subtitle={MICRO_SUBTITLES.link} meta={caps?.label}>
            <dl className="specs">
              <dt>Transport</dt>
              <dd>{caps?.label ?? kind}</dd>
              <dt>State</dt>
              <dd>{telemetry.connection}</dd>
              <dt>Latency</dt>
              <dd>{telemetry.latencyMs !== null ? telemetry.latencyMs.toFixed(2) + " ms (sim group delay)" : "not reported"}</dd>
              {telemetry.message && (
                <>
                  <dt>Message</dt>
                  <dd>{telemetry.message}</dd>
                </>
              )}
            </dl>
          </Panel>
        </div>
      </div>
    </div>
  );
}

// ---------------------------------------------------------------------------
// Audiogram & Self-Fitting Studio
// ---------------------------------------------------------------------------

function FittingView({
  profile,
  setProfile,
  slotA,
  setSlotA,
  notify,
  run,
  caps,
  connected,
}: {
  profile: Profile;
  setProfile: (p: Profile) => void;
  slotA: Profile | null;
  setSlotA: (p: Profile | null) => void;
  notify: (m: string) => void;
  run: Run;
  caps: Transport["capabilities"] | undefined;
  connected: boolean;
}) {
  const [side, setSide] = useState<EarSide>("left");
  const [gainMode, setGainMode] = useState<GainEarMode>("both");
  const [pending, setPending] = useState<ImportResultState | null>(null);
  const fileRef = useRef<HTMLInputElement>(null);
  const ag = profile.audiogram;
  const nalOpts: NalNl2Options = profile.fitting_options ?? DEFAULT_NAL_NL2_OPTIONS;
  const acclim: AcclimatisationState = profile.acclimatisation ?? DEFAULT_ACCLIMATISATION_STATE;
  const fineTune: FineTune2DState = profile.fine_tune ?? DEFAULT_FINE_TUNE_STATE;

  const recomputeProfile = (
    nextAg: Audiogram,
    nextOpts: NalNl2Options,
    nextAcclim: AcclimatisationState,
    nextFineTune: FineTune2DState,
  ): Profile => {
    const fitting = computeFullFitting(nextAg, nextOpts, nextAcclim, nextFineTune);
    const mpoLeft = {
      ...profile.mpo.left,
      applied_ceiling_db_spl: Math.min(profile.mpo.left.user_ceiling_db_spl, ...fitting.left.bands.map((b) => b.mpo_db_spl)),
    };
    const mpoRight = {
      ...profile.mpo.right,
      applied_ceiling_db_spl: Math.min(profile.mpo.right.user_ceiling_db_spl, ...fitting.right.bands.map((b) => b.mpo_db_spl)),
    };
    return {
      ...profile,
      audiogram: nextAg,
      fitting,
      mpo: { left: mpoLeft, right: mpoRight },
      fitting_options: nextOpts,
      acclimatisation: nextAcclim,
      fine_tune: nextFineTune,
    };
  };

  const updateAudiogram = (next: Audiogram, opts: NalNl2Options = nalOpts) => {
    setProfile(recomputeProfile(next, opts, acclim, fineTune));
  };

  const updateNalOptions = (patch: Partial<NalNl2Options>) => {
    const nextOpts: NalNl2Options = { ...nalOpts, ...patch };
    setProfile(recomputeProfile(ag, nextOpts, acclim, fineTune));
  };

  const updateAcclim = (nextAcclim: AcclimatisationState) => {
    setProfile(recomputeProfile(ag, nalOpts, nextAcclim, fineTune));
  };

  const updateFineTune = (nextFineTune: FineTune2DState) => {
    setProfile(recomputeProfile(ag, nalOpts, acclim, nextFineTune));
  };

  const loadPreset = (key: string) => {
    updateAudiogram(cloneAudiogram(PRESETS[key]));
    notify("Loaded preset: " + (PRESET_LABELS[key] ?? key));
  };

  const onFile = async (file: File) => {
    try {
      const res = importAudiogramOrProfileText(await file.text(), profile, file.name);
      setPending({ ...res, fileName: file.name });
    } catch (e) {
      notify((e as Error).message);
    }
  };

  const pushBoth = async (persist: boolean) => {
    await run(async (t) => {
      for (const s of ["left", "right"] as EarSide[]) {
        const wire = fittingToWire(profile.fitting[s], s, 1, Date.now() & 0xffff);
        const back = await t.pushFitting(s, wire, persist);
        const sent = fittingToWire(profile.fitting[s], s, 0, wire.tableId);
        const same = back.bands.every(
          (b, i) =>
            Math.abs(b.gainSoftDb - sent.bands[i].gainSoftDb) < 0.006 &&
            Math.abs(b.gainConvDb - sent.bands[i].gainConvDb) < 0.006 &&
            Math.abs(b.gainLoudDb - sent.bands[i].gainLoudDb) < 0.006 &&
            Math.abs(b.compressionRatio - sent.bands[i].compressionRatio) < 0.011,
        );
        if (!same) throw new Error(s + " readback did not match what was staged");
      }
    }, persist ? "NAL-NL2 fitting committed and persisted on both ears" : "NAL-NL2 fitting applied to both ears (0x0004)");
  };

  const applyToFitting = async () => {
    const nextProfile = recomputeProfile(ag, nalOpts, acclim, fineTune);
    setProfile(nextProfile);
    if (connected && caps?.fitting) {
      await pushBoth(false);
    } else {
      notify("Applied NAL-NL2 8-band targets to local fitting (connect to send 0x0004)");
    }
  };

  const ptaL = computePta4(ag.left);
  const ptaR = computePta4(ag.right);
  const gradeL = whoHearingGrade(ptaL);
  const gradeR = whoHearingGrade(ptaR);
  const asym = checkInterauralAsymmetry(ag);
  const fit = profile.fitting[side];

  return (
    <div className="view">
      <div className="view-head">
        <div>
          <h1>Audiogram and NAL-NL2 fitting</h1>
          <p>
            Enter or drag Left/Right thresholds, import JSON or CSV, and preview live 8-band NAL-NL2 targets and headphone WDRC audio. Research approximation only. Not licensed NAL-NL2 or a clinical fitting.
          </p>
        </div>
        <div className="btn-row">
          <button type="button" className="btn" onClick={() => fileRef.current?.click()}>
            Import JSON / CSV
          </button>
          <input
            ref={fileRef}
            type="file"
            accept="application/json,.json,text/csv,.csv"
            hidden
            onChange={(e) => {
              const f = e.target.files?.[0];
              if (f) void onFile(f);
              e.target.value = "";
            }}
          />
          <button type="button" className="btn" onClick={() => downloadText((ag.name || "audiogram") + ".csv", serializeAudiogramCsv(ag), "text/csv")}>
            Export CSV
          </button>
          <button type="button" className="btn" onClick={() => downloadText((ag.name || "audiogram") + ".json", serializeAudiogram(ag))}>
            Export JSON
          </button>
          <button type="button" className="btn primary" onClick={() => downloadText("solisona-profile-" + profile.profile_name + ".json", serializeProfile(profile))}>
            Export profile
          </button>
        </div>
      </div>

      <div className="fitting-lead">
        <Panel
          id="section-audiogram"
          className="lead"
          title="Clinical audiogram"
          subtitle={MICRO_SUBTITLES.audiogram}
          helpTerm="db-hl"
          actions={
            <div className="seg" role="group" aria-label="Active ear for clicks">
              <button type="button" aria-pressed={side === "left"} onClick={() => setSide("left")}>
                Left X
              </button>
              <button type="button" aria-pressed={side === "right"} onClick={() => setSide("right")}>
                Right O
              </button>
            </div>
          }
        >
          <div className="preset-row" style={{ marginBottom: 12 }}>
            <span className="kicker">
              Presets
            </span>
            {Object.keys(PRESETS).map((key) => (
              <button key={key} type="button" className="btn small" onClick={() => loadPreset(key)}>
                {PRESET_LABELS[key] ?? key}
              </button>
            ))}
          </div>
          <AudiogramChart audiogram={ag} onChange={(next) => updateAudiogram(next)} activeSide={side} onActiveSide={setSide} />
          <div className="legend" style={{ marginTop: 8 }}>
            <span>
              <i /> Left X (blue)
            </span>
            <span>
              <i className="r" /> Right O (red)
            </span>
            <span>
              <i className="box" /> Normal at or below 20 dB HL
            </span>
            <span className="mono" style={{ marginLeft: "auto" }}>{ag.name}</span>
          </div>

          <div className="pta-strip">
            <div className="pta-card left">
              <span className="k inline-help-label">
                <span>Left PTA-4 (0.5 to 4 kHz)</span>
                <InfoPopover termId="pta-4" />
              </span>
              <span className="v">{ptaL.toFixed(1)} dB HL · {gradeL.grade}</span>
            </div>
            <div className="pta-card right">
              <span className="k inline-help-label">
                <span>Right PTA-4 &amp; WHO grade</span>
                <InfoPopover termId="who-grade" />
              </span>
              <span className="v">{ptaR.toFixed(1)} dB HL · {gradeR.grade}</span>
            </div>
          </div>

          {asym.asymmetric && (
            <div className="asymmetry-note" role="status">
              <strong>Asymmetry notice:</strong> Interaural difference exceeds 10 dB at {asym.frequenciesHz.length} frequencies (max {asym.maxDiffDb} dB). Clinical audiology / ENT evaluation is recommended before self-fitting asymmetric hearing loss.
            </div>
          )}
        </Panel>

        <div className="stack">
          <Panel title="Thresholds" subtitle={MICRO_SUBTITLES.thresholds} meta="-10 to 120 dB HL">
            <div className="table-scroll" role="region" aria-label="Hearing thresholds table" tabIndex={0}>
              <table className="data">
                <thead>
                  <tr>
                    <th>Hz</th>
                    <th>Left X</th>
                    <th>Right O</th>
                  </tr>
                </thead>
                <tbody>
                  {ag.left.map((_, i) => (
                    <tr key={i}>
                      <td>{fmtHz([250, 500, 1000, 2000, 3000, 4000, 6000, 8000][i])}</td>
                      {(["left", "right"] as EarSide[]).map((s) => (
                        <td key={s}>
                          <input
                            type="number"
                            min={-10}
                            max={120}
                            step={5}
                            value={ag[s][i]}
                            aria-label={s + " " + [250, 500, 1000, 2000, 3000, 4000, 6000, 8000][i] + " Hz threshold"}
                            onChange={(e) => {
                              const v = Number(e.target.value);
                              if (!Number.isFinite(v)) return;
                              const next = cloneAudiogram(ag);
                              next[s][i] = Math.max(-10, Math.min(120, v));
                              next.name = "custom";
                              updateAudiogram(next);
                            }}
                          />
                        </td>
                      ))}
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </Panel>

          <Panel title="A / B comparison" subtitle={MICRO_SUBTITLES.abComparison} meta={slotA ? "A stored" : "A empty"}>
            <p className="help" style={{ marginBottom: 10 }}>Store the current fitting as A, edit B, then switch between them. Both stay in the app.</p>
            <div className="btn-row">
              <button type="button" className="btn small" onClick={() => { setSlotA(cloneProfile(profile)); notify("Stored current fitting as A"); }}>
                Store as A
              </button>
              <button
                type="button"
                className="btn small"
                disabled={!slotA}
                onClick={() => {
                  if (!slotA) return;
                  const b = cloneProfile(profile);
                  setProfile(cloneProfile(slotA));
                  setSlotA(b);
                  notify("Switched A and B");
                }}
              >
                Switch A and B
              </button>
            </div>
          </Panel>

          <Panel title="Apply & send to ears" subtitle={MICRO_SUBTITLES.applyFitting} meta="0x0004 stage + commit">
            <div className="btn-row">
              <button type="button" className="btn primary" onClick={() => void applyToFitting()}>
                Apply to Fitting
              </button>
              <button type="button" className="btn" disabled={!connected || !caps?.fitting} onClick={() => void pushBoth(true)}>
                Commit + persist
              </button>
            </div>
            {!caps?.fitting && <p className="note">This link cannot receive fitting tables. Apply updates local state and Demo Mode; export profile JSON for sim/dsp.</p>}
          </Panel>
        </div>
      </div>

      <div className="grid-2">
        <AcclimatisationPanel state={acclim} onChange={updateAcclim} />
        <FineTunePad value={fineTune} onChange={updateFineTune} />
      </div>

      <Panel
        id="section-nal-curves"
        className="lead"
        title="NAL-NL2 insertion gain curves"
        subtitle={MICRO_SUBTITLES.nalNl2}
        helpTerm="nal-nl2"
        meta="50 / 65 / 80 dB SPL, MPO at most 110 dB SPL"
        actions={
          <div className="seg" role="group" aria-label="Gain curve ear view">
            <button type="button" aria-pressed={gainMode === "left"} onClick={() => setGainMode("left")}>
              Left
            </button>
            <button type="button" aria-pressed={gainMode === "right"} onClick={() => setGainMode("right")}>
              Right
            </button>
            <button type="button" aria-pressed={gainMode === "both"} onClick={() => setGainMode("both")}>
              Both
            </button>
          </div>
        }
      >
        <div className="nal-controls">
          <div className="nal-field">
            <span className="k">Fitting mode</span>
            <div className="seg" role="group" aria-label="Bilateral or unilateral fitting">
              <button type="button" aria-pressed={nalOpts.bilateral} onClick={() => updateNalOptions({ bilateral: true })}>
                Bilateral (-3 dB)
              </button>
              <button type="button" aria-pressed={!nalOpts.bilateral} onClick={() => updateNalOptions({ bilateral: false })}>
                Unilateral
              </button>
            </div>
          </div>

          <div className="nal-field">
            <span className="k">Experience</span>
            <div className="seg" role="group" aria-label="User experience level">
              <button type="button" aria-pressed={nalOpts.experience === "experienced"} onClick={() => updateNalOptions({ experience: "experienced" as ExperienceLevel })}>
                Experienced
              </button>
              <button type="button" aria-pressed={nalOpts.experience === "new"} onClick={() => updateNalOptions({ experience: "new" as ExperienceLevel })}>
                New user
              </button>
            </div>
          </div>

          <button type="button" className="btn primary small" style={{ marginLeft: "auto" }} onClick={() => void applyToFitting()}>
            Apply to Fitting
          </button>
        </div>

        <GainCurveChart
          left={profile.fitting.left}
          right={profile.fitting.right}
          mpoLeft={profile.mpo.left.user_ceiling_db_spl}
          mpoRight={profile.mpo.right.user_ceiling_db_spl}
          mode={gainMode}
        />
      </Panel>

      <AudioPreviewPanel
        profile={profile}
        onUpdateBlend={(blend_pct) =>
          setProfile({
            ...profile,
            stream_blend: { ...(profile.stream_blend ?? DEFAULT_STREAM_BLEND_PROFILE), blend_pct },
          })
        }
        onUpdateMasker={(masker_mode, masker_level) =>
          setProfile({
            ...profile,
            comfort: { ...(profile.comfort ?? DEFAULT_COMFORT_PROFILE), masker_mode, masker_level },
          })
        }
        notify={notify}
      />

      <Panel
        title={"8-band NAL-NL2 targets, " + side}
        subtitle={MICRO_SUBTITLES.insertionGain}
        helpTerm="insertion-gain"
        actions={
          <div className="seg" role="group" aria-label="Ear">
            <button type="button" aria-pressed={side === "left"} onClick={() => setSide("left")}>
              Left
            </button>
            <button type="button" aria-pressed={side === "right"} onClick={() => setSide("right")}>
              Right
            </button>
          </div>
        }
      >
        <FittingTable fitting={fit} />
      </Panel>

      {pending && (
        <Dialog title="Review import" onClose={() => setPending(null)}>
          <p>
            <strong>{pending.fileName}</strong> is a {pending.kind === "profile" ? "Solisona profile" : pending.kind === "audiogram" ? "audiogram" : "sim/dsp fitting table"}.
          </p>
          {pending.notes.map((n) => (
            <p key={n}>{n}</p>
          ))}
          <dl className="specs">
            <dt>Audiogram</dt>
            <dd>{pending.profile.audiogram.name}</dd>
            <dt>Left</dt>
            <dd>{pending.profile.audiogram.left.join(", ")}</dd>
            <dt>Right</dt>
            <dd>{pending.profile.audiogram.right.join(", ")}</dd>
            <dt>MPO L / R</dt>
            <dd>
              {pending.profile.mpo.left.user_ceiling_db_spl.toFixed(1)} / {pending.profile.mpo.right.user_ceiling_db_spl.toFixed(1)} dB SPL
            </dd>
          </dl>
          <p>Nothing is sent to the ears. Review the fitting, then apply or commit it yourself.</p>
          <div className="btn-row">
            <button
              type="button"
              className="btn primary"
              onClick={() => {
                setProfile(pending.profile);
                setPending(null);
                notify("Imported " + pending.fileName);
              }}
            >
              Use this import
            </button>
            <button type="button" className="btn" onClick={() => setPending(null)}>
              Cancel
            </button>
          </div>
        </Dialog>
      )}
    </div>
  );
}

type ImportResultState = ReturnType<typeof importJsonText> & { fileName: string };

function FittingTable({ fitting }: { fitting: Fitting }) {
  return (
    <div className="table-scroll" role="region" aria-label="Fitting results table" tabIndex={0}>
      <table className="data">
        <thead>
          <tr>
            <th>Band</th>
            <th>HL</th>
            <th>G50</th>
            <th>G65</th>
            <th>G80</th>
            <th>Ratio</th>
            <th>Knee</th>
            <th>Exp</th>
            <th>MPO</th>
          </tr>
        </thead>
        <tbody>
          {fitting.bands.map((b) => (
            <tr key={b.centre_hz}>
              <td>{fmtHz(b.centre_hz)} Hz</td>
              <td>{b.threshold_db_hl.toFixed(0)}</td>
              <td>{b.gain_soft_db.toFixed(2)}</td>
              <td>{b.gain_conv_db.toFixed(2)}</td>
              <td>{b.gain_loud_db.toFixed(2)}</td>
              <td>{b.compression_ratio.toFixed(2)}</td>
              <td>{b.kneepoint_db_spl.toFixed(1)}</td>
              <td>{b.expansion_threshold_db_spl.toFixed(1)}</td>
              <td>{b.mpo_db_spl.toFixed(1)}</td>
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}

// ---------------------------------------------------------------------------
// 8-band WDRC and MPO safety ceiling
// ---------------------------------------------------------------------------

interface MpoFlow {
  side: EarSide | "both";
  from: number;
  to: number;
  step: 1 | 2;
  needed: 1 | 2;
}

function WdrcView({
  profile,
  setProfile,
  slotA,
  telemetry,
  notify,
  caps,
  kind,
  transport,
}: {
  profile: Profile;
  setProfile: (p: Profile) => void;
  slotA: Profile | null;
  telemetry: Telemetry;
  notify: (m: string) => void;
  caps: Transport["capabilities"] | undefined;
  kind: TransportKind;
  transport: Transport | null;
}) {
  const [side, setSide] = useState<EarSide>("left");
  const [bandIdx, setBandIdx] = useState(4);
  const [draft, setDraft] = useState<number | null>(null);
  const [flow, setFlow] = useState<MpoFlow | null>(null);
  const [bothEars, setBothEars] = useState(true);
  const [readback, setReadback] = useState<string | null>(null);

  const fitting = profile.fitting[side];
  const band = fitting.bands[bandIdx];
  const compareBand = slotA ? slotA.fitting[side].bands[bandIdx] : null;
  const current = profile.mpo[side].user_ceiling_db_spl;
  const value = draft ?? current;
  const applied = appliedCeiling(current, fitting.bands.map((b) => b.mpo_db_spl));
  const deviceApplied = telemetry.ears[side]?.status.mpoAppliedDbSpl;
  const calValid = telemetry.ears[side]?.status.flags.calibrationValid ?? false;

  const updateBand = (patch: Partial<BandFit>) => {
    const next = cloneProfile(profile);
    next.fitting[side].bands[bandIdx] = { ...next.fitting[side].bands[bandIdx], ...patch };
    setProfile(next);
  };

  const requestCeiling = (to: number) => {
    const chk = checkMpo(to);
    if (!chk.ok) {
      notify("Rejected: " + chk.reason);
      setDraft(null);
      return;
    }
    if (chk.value === current) {
      setDraft(null);
      return;
    }
    setFlow({ side: bothEars ? "both" : side, from: current, to: chk.value, step: 1, needed: confirmationsRequired(current, chk.value) });
  };

  const applyCeiling = async (f: MpoFlow) => {
    const sides: EarSide[] = f.side === "both" ? ["left", "right"] : [f.side];
    const next = cloneProfile(profile);
    const notes: string[] = [];
    for (const s of sides) {
      let appliedVal = appliedCeiling(f.to, next.fitting[s].bands.map((b) => b.mpo_db_spl));
      if (transport && caps?.fitting && telemetry.connection === "connected" && (kind !== "bluetooth" || telemetry.ears[s])) {
        try {
          const rb = await transport.setMpo(s, f.to, true);
          appliedVal = rb.ceilingAppliedDbSpl;
          if (Math.abs(rb.ceilingRequestedDbSpl - f.to) > 0.05) notes.push(s + " readback " + rb.ceilingRequestedDbSpl.toFixed(1) + " differs from requested " + f.to.toFixed(1));
        } catch (e) {
          notes.push(s + ": " + (e as Error).message);
          continue;
        }
      }
      next.mpo[s] = { user_ceiling_db_spl: f.to, applied_ceiling_db_spl: appliedVal };
    }
    setProfile(next);
    setDraft(null);
    setFlow(null);
    setReadback(notes.length ? notes.join("; ") : "Ceiling set to " + f.to.toFixed(1) + " dB SPL" + (caps?.fitting ? " and read back" : " in the profile"));
  };

  const pos = (v: number) => ((v - MIN_MPO_DB_SPL) / (MAX_MPO_DB_SPL - MIN_MPO_DB_SPL)) * 100;

  return (
    <div className="view">
      <div className="view-head">
        <div>
          <h1>WDRC and safety ceiling</h1>
          <p>Fine-tune each of the eight bands and preview the input-output curve. The MPO ceiling is hard-clamped at 110.0 dB SPL in the app, and the firmware rejects anything higher.</p>
        </div>
        <div className="seg" role="group" aria-label="Ear">
          <button type="button" aria-pressed={side === "left"} onClick={() => setSide("left")}>
            Left
          </button>
          <button type="button" aria-pressed={side === "right"} onClick={() => setSide("right")}>
            Right
          </button>
        </div>
      </div>

      {!calValid && (
        <div className="safety-banner" role="status">
          <strong>Uncalibrated MPO</strong>
          <p>IEC 711 calibration is not verified on this ear. Outputs stay boot muted, and the default ceiling remains 100.0 dB SPL until a CAL_SET record is stored. The hard cap is 110.0 dB SPL.</p>
        </div>
      )}

      <div className="daily-grid">
        <div className="stack">
          <Panel className="lead" title={"Input-output, " + fmtHz(band.centre_hz) + " Hz"} subtitle={MICRO_SUBTITLES.inputOutput} meta={compareBand ? "dashed = A" : side}>
            <IOCurve band={band} ceiling={current} compare={compareBand} />
          </Panel>

          <Panel title={"Bands, " + side} subtitle={MICRO_SUBTITLES.wdrc} helpTerm="wdrc" meta="gain at 65 dB SPL shown">
            <div className="bands" role="group" aria-label="Band">
              {fitting.bands.map((b, i) => (
                <button key={b.centre_hz} type="button" aria-pressed={i === bandIdx} onClick={() => setBandIdx(i)}>
                  <span className="bf">{fmtHz(b.centre_hz)}</span>
                  <span className="bg">{b.gain_conv_db.toFixed(1)}</span>
                </button>
              ))}
            </div>
            <div className="band-controls" style={{ marginTop: 16 }}>
              <Slider id="g50" label="Gain, soft (50 dB SPL)" value={band.gain_soft_db} min={-20} max={45} step={0.25} unit="dB" accent onChange={(v) => updateBand({ gain_soft_db: v })} />
              <Slider id="g65" label="Gain, conversational (65 dB SPL)" value={band.gain_conv_db} min={-20} max={45} step={0.25} unit="dB" accent onChange={(v) => updateBand({ gain_conv_db: v })} />
              <Slider id="g80" label="Gain, loud (80 dB SPL)" value={band.gain_loud_db} min={-20} max={45} step={0.25} unit="dB" accent onChange={(v) => updateBand({ gain_loud_db: v })} />
              <Slider id="cr" label="Compression ratio" value={band.compression_ratio} min={1} max={4} step={0.01} format={(v) => v.toFixed(2) + " : 1"} onChange={(v) => updateBand({ compression_ratio: v })} />
              <Slider id="knee" label="Kneepoint" value={band.kneepoint_db_spl} min={40} max={70} step={0.5} unit="dB SPL" onChange={(v) => updateBand({ kneepoint_db_spl: v })} />
              <Slider id="bmpo" label="Band MPO" value={band.mpo_db_spl} min={80} max={110} step={0.1} unit="dB SPL" format={(v) => Math.min(v, 110).toFixed(1)} onChange={(v) => updateBand({ mpo_db_spl: Math.min(110, v) })} />
            </div>
            <div className="btn-row" style={{ marginTop: 14 }}>
              <button
                type="button"
                className="btn small"
                onClick={() => {
                  const next = cloneProfile(profile);
                  next.fitting = fitAudiogram(next.audiogram);
                  setProfile(next);
                  notify("Bands reset to the computed targets");
                }}
              >
                Reset to targets
              </button>
              <button
                type="button"
                className="btn small"
                onClick={() => {
                  const other: EarSide = side === "left" ? "right" : "left";
                  const next = cloneProfile(profile);
                  next.fitting[other].bands[bandIdx] = { ...next.fitting[other].bands[bandIdx], ...band, centre_hz: band.centre_hz, threshold_db_hl: next.fitting[other].bands[bandIdx].threshold_db_hl };
                  setProfile(next);
                  notify("Copied " + fmtHz(band.centre_hz) + " Hz band to " + other);
                }}
              >
                Copy band to {side === "left" ? "right" : "left"}
              </button>
            </div>
          </Panel>

          <Panel title="Band table" subtitle={MICRO_SUBTITLES.bandTable} meta={fitting.audiogram}>
            <div className="table-scroll" role="region" aria-label="Frequency bands table" tabIndex={0}>
              <table className="data">
                <thead>
                  <tr>
                    <th>Band</th>
                    <th>G50</th>
                    <th>G65</th>
                    <th>G80</th>
                    <th>Ratio</th>
                    <th>Knee</th>
                    <th>MPO</th>
                  </tr>
                </thead>
                <tbody>
                  {fitting.bands.map((b, i) => (
                    <tr key={b.centre_hz} className={i === bandIdx ? "sel" : ""} onClick={() => setBandIdx(i)}>
                      <td>{fmtHz(b.centre_hz)} Hz</td>
                      <td>{b.gain_soft_db.toFixed(2)}</td>
                      <td>{b.gain_conv_db.toFixed(2)}</td>
                      <td>{b.gain_loud_db.toFixed(2)}</td>
                      <td>{b.compression_ratio.toFixed(2)}</td>
                      <td>{b.kneepoint_db_spl.toFixed(1)}</td>
                      <td>{b.mpo_db_spl.toFixed(1)}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </Panel>
        </div>

        <div className="stack">
          <Panel id="section-mpo-ceiling" className="lead" title="MPO safety ceiling" subtitle={MICRO_SUBTITLES.mpoCeiling} helpTerm="mpo" meta="0x0003">
            <div className="mpo-readout">
              <div className="mpo-big">
                {value.toFixed(1)}
                <small>dB SPL</small>
              </div>
              <div className="help" style={{ textAlign: "right" }}>
                applied {applied.toFixed(1)}
                {deviceApplied !== undefined && (
                  <>
                    <br />
                    ear reports {deviceApplied.toFixed(1)}
                  </>
                )}
              </div>
            </div>
            <div className="mpo-scale" aria-hidden="true">
              <div className="track" />
              <div className="fill" style={{ width: pos(value) + "%" }} />
              <div className="mark" style={{ left: pos(DEFAULT_MPO_DB_SPL) + "%" }} />
              <div className="mark limit" style={{ left: "calc(100% - 3px)" }} />
            </div>
            <div className="help" style={{ display: "flex", justifyContent: "space-between" }}>
              <span className="mono">60 min</span>
              <span className="mono">100 default</span>
              <span className="mono" style={{ color: "var(--accent-text)" }}>110 hard max</span>
            </div>
            <div style={{ marginTop: 10 }}>
              <Slider
                id="mpo"
                label="User ceiling"
                value={value}
                min={MIN_MPO_DB_SPL}
                max={MAX_MPO_DB_SPL}
                step={0.5}
                unit="dB SPL"
                accent
                format={(v) => clampMpo(v).toFixed(1)}
                onChange={(v) => setDraft(clampMpo(v))}
              />
            </div>
            <div className="lockrow">
              <span className="chip locked">
                <span className="sq" aria-hidden="true" />
                Clamp ≤ 110.0
              </span>
              <span className={"chip" + (calValid ? "" : " warn")}>
                <span className="sq" aria-hidden="true" />
                IEC 711 cal {calValid ? "valid" : "not verified"}
              </span>
            </div>
            <div style={{ marginTop: 12 }}>
              <Toggle pressed={bothEars} onChange={setBothEars} label={bothEars ? "Apply to both ears" : "Apply to " + side + " only"} />
            </div>
            <div className="btn-row" style={{ marginTop: 8 }}>
              <button type="button" className="btn primary" disabled={draft === null || draft === current} onClick={() => requestCeiling(value)}>
                Set ceiling
              </button>
              <button type="button" className="btn" disabled={draft === null} onClick={() => setDraft(null)}>
                Cancel
              </button>
            </div>
            {readback && (
              <div className="notice ok" style={{ marginTop: 12 }} role="status">
                {readback}
              </div>
            )}
            <p className="note">
              Lowering needs one confirmation. Raising, or any value above 100.0 dB SPL, needs two, and the ear needs the confirmation token from its last read.
            </p>
          </Panel>
        </div>
      </div>

      {flow && (
        <Dialog title={flow.step === 1 ? "Confirm ceiling change" : "Second confirmation"} onClose={() => { setFlow(null); setDraft(null); }}>
          <div className="steps" aria-hidden="true">
            <i className="on" />
            {flow.needed === 2 && <i className={flow.step === 2 ? "on" : ""} />}
          </div>
          <p>
            {flow.side === "both" ? "Both ears" : flow.side === "left" ? "Left ear" : "Right ear"}: ceiling {flow.from.toFixed(1)} to <strong>{flow.to.toFixed(1)} dB SPL</strong>.
          </p>
          {flow.step === 2 ? (
            <p>Re-measure the output on the IEC 711 ear simulator after raising the ceiling, before any receiver goes near an ear. The hard maximum is 110.0 dB SPL.</p>
          ) : (
            <p>{flow.to > flow.from ? "This raises the maximum output." : "This lowers the maximum output."} Step {flow.step} of {flow.needed}.</p>
          )}
          <div className="btn-row">
            <button
              type="button"
              className="btn accent"
              onClick={() => {
                if (flow.step < flow.needed) setFlow({ ...flow, step: 2 });
                else void applyCeiling(flow);
              }}
            >
              {flow.step < flow.needed ? "Continue" : "Confirm " + flow.to.toFixed(1) + " dB SPL"}
            </button>
            <button type="button" className="btn" onClick={() => { setFlow(null); setDraft(null); }}>
              Cancel
            </button>
          </div>
        </Dialog>
      )}
    </div>
  );
}

// ---------------------------------------------------------------------------
// Device / link
// ---------------------------------------------------------------------------

function DeviceView({
  kind,
  setKind,
  telemetry,
  logs,
  transport,
  run,
  notify,
  profile,
  setProfile,
  onOpenSafety,
}: {
  kind: TransportKind;
  setKind: (k: TransportKind) => void;
  telemetry: Telemetry;
  logs: LogEntry[];
  transport: Transport | null;
  run: Run;
  notify: (m: string) => void;
  profile: Profile;
  setProfile: (p: Profile) => void;
  onOpenSafety: () => void;
}) {
  const safety = profile.safety ?? createDefaultSafetyState();
  const redFlagList = activeRedFlags(safety);
  const safetyEligible = isSafetyEligible(safety);
  const [line, setLine] = useState("");
  const connected = telemetry.connection === "connected";
  const serialOk = webSerialSupported();
  const bleOk = webBluetoothSupported();
  const demo = transport instanceof DemoTransport ? transport : null;
  const [calOffset, setCalOffset] = useState("0.0");
  const calValid = telemetry.ears.left?.status.flags.calibrationValid ?? false;
  const fileRef = useRef<HTMLInputElement>(null);
  const [pending, setPending] = useState<(ReturnType<typeof importJsonText> & { fileName: string }) | null>(null);

  const cards: { id: TransportKind; title: string; desc: string; avail: string }[] = [
    { id: "demo", title: "Demo simulator", desc: "A simulated binaural pair that speaks the real GATT byte layouts with CRC-16. Works on any phone or desktop.", avail: "always available" },
    { id: "serial", title: "Teensy 4.1 bench", desc: "Web Serial at 115200 baud. Full live 8-band WDRC fitting (CRC-16), programs, volume, tone, two-step MPO, IEC 711 calibration, and raw WAV logging.", avail: serialOk ? "Web Serial available" : "Web Serial not in this browser" },
    { id: "bluetooth", title: "Solisona ear over BLE", desc: "Web Bluetooth to the Solisona Control Service, characteristics 0x0001 to 0x0008.", avail: bleOk ? "Web Bluetooth available" : "Web Bluetooth not in this browser" },
  ];

  const onBackupFile = async (file: File) => {
    try {
      const res = importAudiogramOrProfileText(await file.text(), profile, file.name);
      setPending({ ...res, fileName: file.name });
    } catch (e) {
      notify((e as Error).message);
    }
  };

  const linkName = kind === "demo" ? "Demo simulator" : kind === "serial" ? "Teensy USB serial" : "BLE GATT";

  return (
    <div className="view">
      <div className="view-head">
        <div>
          <h1>Device and link</h1>
          <p>Connection, IEC 711 safety, and offline profile backup. Protocol details stay below the live status.</p>
        </div>
      </div>

      <div className="status-hero">
        <h2>{connected ? linkName + " connected" : telemetry.connection === "connecting" ? "Connecting" : telemetry.connection === "error" ? "Link error" : "Not connected"}</h2>
        <div className="status-line">
          <i className={"dot" + (connected ? " on" : telemetry.connection === "error" ? " warn" : "")} aria-hidden="true" />
          <span>{telemetry.connection}</span>
          {telemetry.latencyMs !== null && <span>{telemetry.latencyMs.toFixed(2)} ms</span>}
        </div>
        {telemetry.message && <p className="help">{telemetry.message}</p>}
        {!connected && telemetry.connection !== "connecting" && (
          <p className="help">Try the simulator first, or connect BLE or serial. Fitting and backup work offline either way.</p>
        )}
        <div className="btn-row">
          {kind !== "demo" && (
            <button type="button" className="btn primary" onClick={() => setKind("demo")}>
              Try Simulator
            </button>
          )}
          {connected ? (
            <button type="button" className="btn" onClick={() => run((t) => t.disconnect())}>
              Disconnect
            </button>
          ) : (
            <button type="button" className="btn primary" disabled={telemetry.connection === "connecting"} onClick={() => run((t) => t.connect())}>
              {kind === "serial" ? "Connect Serial" : kind === "bluetooth" ? "Connect BLE" : "Connect simulator"}
            </button>
          )}
          {kind === "bluetooth" && connected && transport instanceof BluetoothTransport && (
            <button type="button" className="btn" onClick={() => transport.connectOtherEar().catch((e) => notify((e as Error).message))}>
              Connect other ear
            </button>
          )}
        </div>
      </div>

      {!calValid && (
        <div className="safety-banner" role="status">
          <strong>Outputs boot muted</strong>
          <p>Arming needs a valid IEC 711 coupler calibration record. Keep receivers out of ears until MPO is measured on the coupler.</p>
        </div>
      )}

      <Panel title="Transport" meta={telemetry.connection}>
        <div className="seg" role="group" aria-label="Transport">
          {cards.map((c) => (
            <button key={c.id} type="button" aria-pressed={kind === c.id} onClick={() => setKind(c.id)}>
              {c.title}
            </button>
          ))}
        </div>
        <p className="help" style={{ marginTop: 12 }}>{cards.find((c) => c.id === kind)?.desc}</p>
        <p className="note">{cards.find((c) => c.id === kind)?.avail}</p>
      </Panel>

      <div className="grid-2">
        <Panel id="section-calibration" title="Calibration" subtitle={MICRO_SUBTITLES.calibration} helpTerm="iec-711" meta="IEC 711">
          <div className="lockrow" style={{ marginTop: 0 }}>
            <span className={"chip" + (calValid ? "" : " warn")}>L {telemetry.ears.left?.status.flags.calibrationValid ? "valid" : "missing"}</span>
            <span className={"chip" + (telemetry.ears.right?.status.flags.calibrationValid ? "" : " warn")}>R {telemetry.ears.right?.status.flags.calibrationValid ? "valid" : "missing"}</span>
          </div>
          <p className="note">
            Outputs boot muted and can only be armed with a valid coupler calibration record. The guided calibration wizard comes with the hardware calibration screen.
          </p>
          {demo && (
            <div className="btn-row" style={{ marginTop: 12 }}>
              <button type="button" className="btn small" onClick={() => demo.setDemoCalibration(!calValid)}>
                {calValid ? "Demo: clear calibration" : "Demo: simulate IEC 711 pass"}
              </button>
            </div>
          )}
          {kind === "serial" && connected && transport?.setCalibration && (
            <form
              className="btn-row"
              style={{ marginTop: 12 }}
              onSubmit={(e) => {
                e.preventDefault();
                const v = parseFloat(calOffset);
                if (Number.isFinite(v)) void run((t) => t.setCalibration?.(v) ?? Promise.resolve());
              }}
            >
              <input
                aria-label="IEC 711 coupler offset dB"
                value={calOffset}
                onChange={(e) => setCalOffset(e.target.value)}
                style={{ width: 88 }}
              />
              <button type="submit" className="btn small primary">
                Confirm IEC 711 offset (dB)
              </button>
              {calValid && transport?.clearCalibration && (
                <button type="button" className="btn small" onClick={() => run((t) => t.clearCalibration?.() ?? Promise.resolve())}>
                  Clear
                </button>
              )}
            </form>
          )}
        </Panel>

        <Panel title="Safety & eligibility" subtitle={MICRO_SUBTITLES.safetyEligibility} meta={safetyEligible ? "Eligible (18+)" : redFlagList.length > 0 ? "Medical review" : "Incomplete"}>
          <div className="lockrow" style={{ marginTop: 0 }}>
            <span className={"chip" + (safety.age_18_confirmed ? "" : " warn")}>Age 18+ {safety.age_18_confirmed ? "confirmed" : "pending"}</span>
            <span className={"chip" + (redFlagList.length === 0 ? "" : " warn")}>FDA red flags: {redFlagList.length}/8</span>
            <span className={"chip" + (safety.experimental_ack ? "" : " warn")}>Experimental ack {safety.experimental_ack ? "yes" : "no"}</span>
          </div>
          <p className="note">
            FDA 21 CFR 800.30(c) screening and experimental non-medical acknowledgement are stored offline in your v2 profile backup.
          </p>
          <div className="btn-row" style={{ marginTop: 12 }}>
            <button type="button" className="btn primary" onClick={onOpenSafety}>
              Review Safety &amp; Eligibility Check
            </button>
          </div>
        </Panel>

        <Panel title="Profile backup" subtitle={MICRO_SUBTITLES.profileBackup} meta="schema_version 2">
          <p className="help" style={{ marginBottom: 12 }}>
            Export writes a local JSON profile. Import accepts schema_version 1 or 2, shows a review, and never sends the fitting to the ears automatically.
          </p>
          <div className="btn-row">
            <button type="button" className="btn primary" onClick={() => downloadText("solisona-profile-" + profile.profile_name + ".json", serializeProfile(profile))}>
              Export profile
            </button>
            <button type="button" className="btn" onClick={() => fileRef.current?.click()}>
              Import JSON
            </button>
            <input
              ref={fileRef}
              type="file"
              accept="application/json,.json"
              hidden
              onChange={(e) => {
                const f = e.target.files?.[0];
                if (f) void onBackupFile(f);
                e.target.value = "";
              }}
            />
          </div>
        </Panel>
      </div>

      <div className="grid-2">
        <Panel title="Protocol log" meta={logs.length + " lines"}>
          <div className="log" aria-live="off">
            {logs.length === 0 && <div className="info">No traffic yet.</div>}
            {logs.slice(-80).map((l, i) => (
              <div key={i} className={l.direction}>
                {new Date(l.at).toLocaleTimeString("en-GB")} {l.direction.padEnd(5)} {l.text}
              </div>
            ))}
          </div>
          {kind === "serial" && (
            <form
              className="btn-row"
              style={{ marginTop: 12 }}
              onSubmit={(e) => {
                e.preventDefault();
                void run((t) => t.sendRaw?.(line) ?? Promise.resolve());
                setLine("");
              }}
            >
              <input aria-label="Serial command" value={line} onChange={(e) => setLine(e.target.value)} placeholder="STATUS, CAL_SET 0.0, ARM, MUTE, PROG 1, VOL 0.0, MPO_REQ 100.0" style={{ flex: 1, fontFamily: "var(--sol-font-mono)" }} />
              <button type="submit" className="btn small" disabled={!connected}>
                Send
              </button>
            </form>
          )}
        </Panel>

        <Panel title="Solisona Control Service" subtitle={MICRO_SUBTITLES.gattService} helpTerm="wav-logging-gatt" meta="128-bit UUIDs">
          <dl className="specs">
            <dt>Service</dt>
            <dd>{UUID.service}</dd>
            <dt>0x0001</dt>
            <dd>Status and telemetry, 20 B</dd>
            <dt>0x0002</dt>
            <dd>Control and mode, 6 B</dd>
            <dt>0x0003</dt>
            <dd>MPO ceiling, 10 B write / 12 B read</dd>
            <dt>0x0004</dt>
            <dd>8-band WDRC table, 138 B</dd>
            <dt>0x0005</dt>
            <dd>Binaural sync, 12 B</dd>
            <dt>0x0006</dt>
            <dd>Raw stream control, 16 B</dd>
            <dt>0x0007</dt>
            <dd>Stream blend, 20 B</dd>
            <dt>0x0008</dt>
            <dd>Comfort features, 12 B</dd>
            <dt>CRC</dt>
            <dd>CRC-16/CCITT-FALSE, little-endian</dd>
          </dl>
        </Panel>
      </div>

      {pending && (
        <Dialog title="Review import" onClose={() => setPending(null)}>
          <p>
            <strong>{pending.fileName}</strong> is a {pending.kind === "profile" ? "Solisona profile" : pending.kind === "audiogram" ? "audiogram" : "sim/dsp fitting table"}.
          </p>
          {pending.notes.map((n) => (
            <p key={n}>{n}</p>
          ))}
          <p>Nothing is sent to the ears. Review the fitting, then apply or commit it yourself.</p>
          <div className="btn-row">
            <button
              type="button"
              className="btn primary"
              onClick={() => {
                setProfile(pending.profile);
                setPending(null);
                notify("Imported " + pending.fileName);
              }}
            >
              Use this import
            </button>
            <button type="button" className="btn" onClick={() => setPending(null)}>
              Cancel
            </button>
          </div>
        </Dialog>
      )}
    </div>
  );
}
