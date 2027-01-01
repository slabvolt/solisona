// Plain-language explainer copy deck adopted verbatim from @Social (/workspace/solisona-explainer-copy.json, v1.0.0)
// Clinically verified against audiologist standards and WCAG 2.2 AA.

export type GlossaryCategory =
  | "Hearing Basics"
  | "Daily Controls"
  | "Fitting & DSP"
  | "Safety";

export type AppScreenId = "daily" | "fitting" | "wdrc" | "device";

export type GlossaryTermId =
  | "db-hl"
  | "pta-4"
  | "who-grade"
  | "nal-nl2"
  | "insertion-gain"
  | "wdrc"
  | "mpo"
  | "iec-711"
  | "acclimatisation"
  | "ldl"
  | "stream-blend"
  | "auto-duck"
  | "tinnitus-masker"
  | "gain-brightness"
  | "own-voice-venting"
  | "wav-logging-gatt";

export interface GlossaryTerm {
  id: GlossaryTermId;
  term: string;
  shortSubtitle: string;
  category: GlossaryCategory;
  screen: AppScreenId;
  tooltip: string;
  detail: string;
}

export interface TourLink {
  label: string;
  screen: AppScreenId;
  targetId: string;
}

export interface TourStep {
  id: string;
  step: number;
  screen: AppScreenId;
  targetId: string;
  title: string;
  summary: string;
  actionLabel: string;
  secondary?: TourLink;
}

export interface DemoChecklistItem {
  id: string;
  title: string;
  description: string;
  screen: AppScreenId;
  targetId: string;
  cta: string;
}

export const GLOSSARY_CATEGORIES: readonly GlossaryCategory[] = [
  "Hearing Basics",
  "Daily Controls",
  "Fitting & DSP",
  "Safety",
] as const;

export const MICRO_SUBTITLES = {
  dailyControl: "Everyday volume and sound balance",
  streamBlend: "Room sound vs streamed audio",
  comfort: "Wind, own-voice, and relief noise",
  pair: "Left and right sync",
  programs: "Listening presets",
  volumeTone: "Quick trim and tilt",
  diagnosticRecording: "Hardware link and raw recordings",
  link: "Active connection",
  audiogram: "Your hearing map by pitch",
  thresholds: "Per-frequency hearing levels",
  abComparison: "Compare two fittings",
  applyFitting: "Send settings to ears",
  pta4: "Four-frequency speech average",
  nalNl2: "Starting gain formula for speech",
  insertionGain: "Boost at soft, medium, loud",
  acclimatisation: "Gradual break-in over weeks",
  gainBrightness: "Tune loudness and sharpness live",
  headphonePreview: "Hear unaided vs fitted live",
  wdrc: "Quiet boost, loud sound control",
  inputOutput: "Quiet-to-loud gain curve",
  bandTable: "All 8 frequency bands",
  mpoCeiling: "Hard maximum volume safety cap",
  deviceLogging: "Hardware link and raw recordings",
  calibration: "Physical ear-simulator check",
  safetyEligibility: "Age and medical red flags",
  profileBackup: "Offline JSON save and restore",
  gattService: "Bluetooth Low Energy controls",
} as const;

export const DEMO_WELCOME = {
  badge: "Demo Mode",
  headline: "Try simulated hearing aids",
  description: "Explore the controls and listen live on headphones in your browser. Test clips are included.",
  body: "Pre-bench research only. Verify maximum volume (MPO) on a physical IEC 711 coupler before in-ear use.",
  startLabel: "Start 60-second tour",
  hearLabel: "Hear it live",
  skipLabel: "Skip",
} as const;

export const PREVIEW_GUIDE = {
  steps: [
    { title: "Press Play.", detail: "Put on headphones and turn off Silent mode on phones." },
    { title: "Compare Unaided and Fitted.", detail: "Drag the audiogram or 2D pad while listening." },
    { title: "Turn on Hearing-loss simulation", detail: "if you have normal hearing." },
  ],
  note: "Your browser processes built-in Speech, Café and Music test clips, not your microphone.",
} as const;

export const TOUR_STEPS: readonly TourStep[] = [
  {
    id: "demo-mode",
    step: 1,
    screen: "daily",
    targetId: "section-daily-head",
    title: "Simulated hearing aids",
    summary: "These hearing aids are simulated in your browser. Move a slider to try them without hardware.",
    actionLabel: "Show Daily",
  },
  {
    id: "daily-control",
    step: 2,
    screen: "daily",
    targetId: "section-stream-blend",
    title: "Everyday sound",
    summary: "Mix room sound with calls or music. Use Comfort to soften wind noise and your own voice.",
    actionLabel: "Show Blend",
    secondary: { label: "Comfort", screen: "daily", targetId: "section-comfort" },
  },
  {
    id: "audiogram-fitting",
    step: 3,
    screen: "fitting",
    targetId: "section-audiogram",
    title: "Read your audiogram",
    summary: "Blue X is your left ear and red O is your right ear. Low pitches are on the left, high pitches on the right.",
    actionLabel: "Show audiogram",
    secondary: { label: "2D pad", screen: "fitting", targetId: "section-fine-tune" },
  },
  {
    id: "hear-it-live",
    step: 4,
    screen: "fitting",
    targetId: "section-audio-preview",
    title: "Preview with headphones",
    summary: "Compare Unaided and Fitted sound. MPO caps volume. Pre-bench research only: test physical hardware on an IEC 711 coupler before in-ear use.",
    actionLabel: "Show preview",
    secondary: { label: "MPO safety", screen: "wdrc", targetId: "section-mpo-ceiling" },
  },
];

export const GLOSSARY_TERMS: readonly GlossaryTerm[] = [
  {
    "id": "db-hl",
    "term": "dB HL (Decibels Hearing Level)",
    "shortSubtitle": "Hearing level by pitch",
    "category": "Hearing Basics",
    "screen": "fitting",
    "tooltip": "Decibels Hearing Level measures how loud a tone must be before you barely hear it. Zero is average young-adult hearing; higher numbers mean you need more volume at that pitch.",
    "detail": "Zero dB HL is average young-adult hearing. Higher numbers mean more hearing loss at that pitch, plotted lower down on an audiogram chart. Blue X marks the left ear and red O marks the right ear."
  },
  {
    "id": "pta-4",
    "term": "PTA-4 (Pure-Tone Average)",
    "shortSubtitle": "Speech-band average",
    "category": "Hearing Basics",
    "screen": "fitting",
    "tooltip": "Pure-Tone Average across four core speech pitches (500, 1000, 2000, and 4000 Hz). It gives a single-number summary of how easily you hear everyday conversation.",
    "detail": "Averages your hearing thresholds at 500, 1000, 2000, and 4000 Hz, where most spoken vowels and consonants live."
  },
  {
    "id": "who-grade",
    "term": "WHO Hearing Grade",
    "shortSubtitle": "Hearing category",
    "category": "Hearing Basics",
    "screen": "fitting",
    "tooltip": "The World Health Organization hearing category based on your better ear's PTA-4 score. It groups hearing from normal through mild, moderate, severe, and profound loss.",
    "detail": "Uses your better ear's PTA-4 score to classify hearing into normal, mild, moderate, moderately severe, severe, or profound categories."
  },
  {
    "id": "nal-nl2",
    "term": "NAL-NL2",
    "shortSubtitle": "Starting prescription formula",
    "category": "Fitting & DSP",
    "screen": "fitting",
    "tooltip": "An established hearing-aid prescription formula that converts an audiogram into starting volume targets for each pitch. Its goal is clear, comfortable speech without over-boosting background noise.",
    "detail": "Developed by the National Acoustic Laboratories, NAL-NL2 turns your audiogram into target amplification across pitches so speech stays clear and comfortable."
  },
  {
    "id": "insertion-gain",
    "term": "Insertion Gain (50 / 65 / 80 dB SPL)",
    "shortSubtitle": "Boost at soft, medium, and loud levels",
    "category": "Fitting & DSP",
    "screen": "fitting",
    "tooltip": "The extra volume the aid adds at three everyday sound levels: 50 dB SPL for quiet voices, 65 dB SPL for normal conversation, and 80 dB SPL for loud spaces. Soft sounds get the most boost while loud sounds get very little.",
    "detail": "Shows three curves on the fitting chart: 50 dB SPL (soft speech, highest boost), 65 dB SPL (normal conversation, medium boost), and 80 dB SPL (loud rooms, minimal boost)."
  },
  {
    "id": "wdrc",
    "term": "WDRC (Wide Dynamic Range Compression)",
    "shortSubtitle": "Loudness shaping across 8 bands",
    "category": "Fitting & DSP",
    "screen": "wdrc",
    "tooltip": "Wide Dynamic Range Compression boosts quiet sounds like whispers and holds back loud sounds like clattering dishes across eight pitch bands. It keeps everyday sounds comfortable instead of too faint or too sharp.",
    "detail": "Splits incoming sound into eight frequency bands, lifts quiet detail, and compresses loud peaks so both whispers and busy rooms stay comfortable."
  },
  {
    "id": "mpo",
    "term": "MPO (Maximum Power Output)",
    "shortSubtitle": "Hard maximum volume cap",
    "category": "Safety",
    "screen": "wdrc",
    "tooltip": "Maximum Power Output is the hard volume ceiling at the very end of the audio chain (capped at 110 dB SPL, default 100 dB SPL). No microphone or streamed sound can pass above this limit.",
    "detail": "Caps final output at 110 dB SPL maximum (100 dB SPL default) for both microphones and streamed audio so sudden loud spikes cannot overdrive the receiver."
  },
  {
    "id": "iec-711",
    "term": "IEC 711 Coupler Check",
    "shortSubtitle": "Physical ear-simulator check",
    "category": "Safety",
    "screen": "device",
    "tooltip": "A standardized physical ear simulator (coupler) that measures real sound pressure at the eardrum. Solisona firmware refuses to arm real hardware output until an IEC 711 coupler calibration confirms the MPO safety cap.",
    "detail": "An IEC 711 coupler mimics the acoustics of a human ear canal. Solisona bench firmware boots muted and blocks arming real output until a measured coupler offset confirms the MPO ceiling."
  },
  {
    "id": "acclimatisation",
    "term": "Acclimatisation",
    "shortSubtitle": "Gradual break-in",
    "category": "Fitting & DSP",
    "screen": "fitting",
    "tooltip": "Full prescription volume can sound sharp or tinny when your brain is used to quieter sound. Acclimatisation starts at a gentler percentage and ramps toward 100% over your first weeks of wear.",
    "detail": "Starts below 100% of your full target gain and steps up over your first weeks of wear while your brain adjusts to hearing high-frequency detail again."
  },
  {
    "id": "ldl",
    "term": "LDL (Loudness Discomfort Level)",
    "shortSubtitle": "Uncomfortably loud limit",
    "category": "Hearing Basics",
    "screen": "fitting",
    "tooltip": "Loudness Discomfort Level is the volume where a sound starts feeling uncomfortably loud for you. Setting it keeps the maximum output cap safely below what bothers your ears.",
    "detail": "Marks your personal upper comfort boundary so the hearing aid's maximum output ceiling stays below what feels harsh or painful."
  },
  {
    "id": "stream-blend",
    "term": "Mic / Stream Blend",
    "shortSubtitle": "Room vs streamed audio",
    "category": "Daily Controls",
    "screen": "daily",
    "tooltip": "Balances how much you hear from the room microphones versus Bluetooth phone calls or music. Slide toward Room to stay aware of people nearby, or toward Stream to focus on a call.",
    "detail": "Lets you hear people in the room alongside phone calls or music, instead of cutting off the outside world completely."
  },
  {
    "id": "auto-duck",
    "term": "Auto-duck",
    "shortSubtitle": "Automatic room dip on calls",
    "category": "Daily Controls",
    "screen": "daily",
    "tooltip": "Automatically turns down the room microphones while a phone call or music is playing, then brings the room back once the stream stops.",
    "detail": "Dips background room sound during streamed audio and smoothly brings it back when playback pauses."
  },
  {
    "id": "tinnitus-masker",
    "term": "Tinnitus Masker",
    "shortSubtitle": "Gentle background relief sound",
    "category": "Daily Controls",
    "screen": "daily",
    "tooltip": "Plays soft pink or brown background noise so ringing in the ears feels less noticeable in quiet rooms. It runs before the MPO limiter, so it obeys the same hard volume ceiling.",
    "detail": "Adds a steady, gentle background sound in quiet environments to make tinnitus less prominent. Routed before the MPO safety limiter."
  },
  {
    "id": "gain-brightness",
    "term": "2D Gain × Brightness Pad",
    "shortSubtitle": "Tune by feel",
    "category": "Fitting & DSP",
    "screen": "fitting",
    "tooltip": "A live touch pad for tuning by ear instead of numbers. Move up or down for overall loudness, and left or right to shift between warmer low tones and crisper high consonants.",
    "detail": "Vertical movement changes overall volume; horizontal movement tilts the frequency balance between warmer lows and brighter, crisper highs."
  },
  {
    "id": "own-voice-venting",
    "term": "Own-Voice / Venting",
    "shortSubtitle": "Reduce booming self-voice",
    "category": "Daily Controls",
    "screen": "daily",
    "tooltip": "Closed ear tips can make your own voice boom inside your head, known as the occlusion effect. This low-tone trim softens that boominess without dulling other people's voices.",
    "detail": "Trims low frequencies that build up behind a closed ear tip (the occlusion effect) so speaking feels more natural."
  },
  {
    "id": "wav-logging-gatt",
    "term": "3-ch WAV Logging & GATT (0x0004 / 0x0008)",
    "shortSubtitle": "Bench audio capture and BLE control",
    "category": "Fitting & DSP",
    "screen": "device",
    "tooltip": "Saves three synced audio tracks to microSD (front mic, rear mic, and the exact post-limiter speaker feed) for bench DSP research. GATT addresses like 0x0004 and 0x0008 are the Bluetooth Low Energy control channels this app uses to update hardware settings.",
    "detail": "Bench hardware can record three uncompressed WAV channels (front mic, rear mic, post-limiter output) to microSD. GATT characteristics are the numbered Bluetooth Low Energy slots the companion app writes to when changing live settings."
  }
] as const;

export const DEMO_CHECKLIST: readonly DemoChecklistItem[] = [
  {
    "id": "check-1",
    "title": "Pick a sample audiogram",
    "description": "Open Fitting Studio and choose a preset hearing curve (or drag a blue X / red O point) to see the gain lines update.",
    "screen": "fitting",
    "targetId": "section-audiogram",
    "cta": "Open audiogram"
  },
  {
    "id": "check-2",
    "title": "Drag the 2D Gain × Brightness pad",
    "description": "Slide up for more volume or right for crisper consonants, and watch all eight WDRC bands respond live.",
    "screen": "fitting",
    "targetId": "section-fine-tune",
    "cta": "Try 2D pad"
  },
  {
    "id": "check-3",
    "title": "Flip Unaided vs Fitted on headphones",
    "description": "Use Headphone Preview to hear the difference immediately in your browser.",
    "screen": "fitting",
    "targetId": "section-audio-preview",
    "cta": "Open preview"
  },
  {
    "id": "check-4",
    "title": "Test Blend and Comfort in Daily Control",
    "description": "Balance room mics against streamed audio, then try Wind reduction, Own-Voice trim, or the Tinnitus Masker.",
    "screen": "daily",
    "targetId": "section-stream-blend",
    "cta": "Open Daily controls"
  }
] as const;

const GLOSSARY_MAP: Record<GlossaryTermId, GlossaryTerm> = Object.fromEntries(
  GLOSSARY_TERMS.map((t) => [t.id, t]),
) as Record<GlossaryTermId, GlossaryTerm>;

export function getGlossaryTerm(id: GlossaryTermId): GlossaryTerm {
  return GLOSSARY_MAP[id];
}

export function filterGlossaryTerms(
  query: string,
  category: GlossaryCategory | "All" = "All",
): GlossaryTerm[] {
  const q = query.trim().toLowerCase();
  return GLOSSARY_TERMS.filter((item) => {
    if (category !== "All" && item.category !== category) return false;
    if (!q) return true;
    return (
      item.term.toLowerCase().includes(q) ||
      item.shortSubtitle.toLowerCase().includes(q) ||
      item.tooltip.toLowerCase().includes(q) ||
      item.detail.toLowerCase().includes(q) ||
      item.category.toLowerCase().includes(q)
    );
  });
}

export const TOUR_DISMISSED_KEY = "solisona.tourDismissed";

export function readTourDismissed(storage?: Pick<Storage, "getItem"> | null): boolean {
  try {
    const store = storage ?? (typeof localStorage !== "undefined" ? localStorage : null);
    return store?.getItem(TOUR_DISMISSED_KEY) === "1";
  } catch {
    return false;
  }
}

export function writeTourDismissed(
  dismissed: boolean,
  storage?: Pick<Storage, "setItem" | "removeItem"> | null,
): void {
  try {
    const store = storage ?? (typeof localStorage !== "undefined" ? localStorage : null);
    if (!store) return;
    if (dismissed) {
      store.setItem(TOUR_DISMISSED_KEY, "1");
    } else {
      store.removeItem(TOUR_DISMISSED_KEY);
    }
  } catch {
    // ignore storage errors in restricted contexts
  }
}
