/**
 * Offline Web Audio API real-time hearing-aid audition engine for Solisona.
 *
 * Signal contract (per ear, stereo):
 *   Source (Speech / Café / Music / Uploaded File)
 *     -> [Optional Simulated Hearing Loss EQ (attenuation from audiogram)]
 *     -> Split into:
 *          Dry / Unaided path  -------------------------------> [A/B Crossfade]
 *          Fitted path -> 8-band filterbank + WDRC per band --> [A/B Crossfade]
 *     -> Mic/Stream Blend mixer (0..100% stream music)
 *     -> Tinnitus Masker mix (Off / Pink / Brown, post-WDRC, pre-MPO)
 *     -> Master Headphone Gain (starts at -18 dB with 300 ms gentle ramp-in)
 *     -> Hard MPO Limiter + soft-clip safety shaper (<= -0.4 dBFS, NaN-proof)
 *     -> Destination
 *
 * All filter frequencies are derived from ctx.sampleRate (never hardcoded).
 * All live parameter updates use 15-20 ms one-pole smoothing (click-free).
 */

import { AUDIOGRAM_FREQS, type Audiogram } from "../dsp/audiogram";
import type { BandFit, Fitting } from "../dsp/fitting";
import { appliedCeiling, MAX_MPO_DB_SPL } from "../dsp/mpo";

export type AuditionSource = "speech" | "cafe" | "music" | "file";
export type MaskerMode = 0 | 1 | 2; // 0 = Off, 1 = Pink, 2 = Brown

export interface PreviewParams {
  source: AuditionSource;
  bypass: boolean; // true = Unaided, false = Solisona NAL-NL2 Fitted
  simulateLoss: boolean;
  masterDb: number; // -30..0 dB (defaults to -18 dB)
  blendPct: number; // 0..100 (0 = mic/scene only, 100 = BT stream only)
  maskerMode: MaskerMode;
  maskerLevel: number; // 0..100
  audiogram: Audiogram;
  fitting: { left: Fitting; right: Fitting };
  mpo: { left: number; right: number };
}

export const SAFE_START_MASTER_DB = -18;
const PARAM_TAU_S = 0.015;
const CROSSFADE_TAU_S = 0.02;
const FADE_IN_S = 0.3;

export function dbToLin(db: number): number {
  if (!Number.isFinite(db)) return 0;
  return Math.pow(10, db / 20);
}

/** Map an MPO ceiling (60..110 dB SPL) to a conservative Web Audio limiter threshold (dBFS). */
export function mpoToLimiterDbfs(mpoDbSpl: number): number {
  const clamped = Math.min(MAX_MPO_DB_SPL, Math.max(60, Number.isFinite(mpoDbSpl) ? mpoDbSpl : 100));
  // 110 dB SPL -> -1.0 dBFS; 100 dB SPL -> -6.0 dBFS; 60 dB SPL -> -26.0 dBFS
  return Math.min(-1.0, Math.max(-30.0, -1.0 - (MAX_MPO_DB_SPL - clamped) * 0.5));
}

/** Synthesize a deterministic 6-second speech-like formant + sibilant buffer at sampleRate. */
function buildSpeechBuffer(ctx: AudioContext): AudioBuffer {
  const sr = ctx.sampleRate;
  const dur = 6.0;
  const len = Math.floor(sr * dur);
  const buf = ctx.createBuffer(2, len, sr);
  const L = buf.getChannelData(0);
  const R = buf.getChannelData(1);

  // Deterministic PRNG for sibilants & aspiration
  let seed = 0x501150a;
  const rand = () => {
    seed = (seed * 1664525 + 1013904223) >>> 0;
    return (seed / 0xffffffff) * 2 - 1;
  };

  // 3 formant resonators (2-pole resonant filters) + sibilant HPF state
  const vowels = [
    { f1: 730, f2: 1090, f3: 2440 }, // /a/
    { f1: 300, f2: 2200, f3: 3000 }, // /i/
    { f1: 530, f2: 1840, f3: 2480 }, // /e/
    { f1: 450, f2: 900, f3: 2400 },  // /o/
    { f1: 350, f2: 950, f3: 2250 },  // /u/
  ];

  let ph = 0;
  let y1a = 0, y1b = 0;
  let y2a = 0, y2b = 0;
  let y3a = 0, y3b = 0;
  let sibLp = 0;

  for (let i = 0; i < len; i++) {
    const t = i / sr;
    // Phrase & syllable cadence (~3.6 syllables/sec with natural pauses)
    const phraseEnv = Math.sin(2 * Math.PI * (t / 3.0)) > -0.7 ? 1.0 : 0.08;
    const sylPhase = (t * 3.6) % 1.0;
    const sylEnv = Math.pow(Math.sin(Math.PI * sylPhase), 1.4) * phraseEnv;

    // Natural pitch contour (115 - 165 Hz)
    const f0 = 135 + 22 * Math.sin(2 * Math.PI * 0.45 * t) + 10 * Math.sin(2 * Math.PI * 1.1 * t);
    ph = (ph + f0 / sr) % 1.0;
    // Band-limited-ish glottal pulse (soft sawtooth)
    const glottal = (2 * ph - 1) - 0.5 * Math.sin(2 * Math.PI * ph);

    const vIdx = Math.floor(t * 2.4) % vowels.length;
    const v = vowels[vIdx];

    // Resonator helper coefficients
    const res = (f: number, bw: number, x: number, s1: number, s2: number): [number, number] => {
      const fc = Math.min(f, sr * 0.42);
      const r = Math.exp((-Math.PI * bw) / sr);
      const a1 = -2 * r * Math.cos((2 * Math.PI * fc) / sr);
      const a2 = r * r;
      const y = (1 - r) * x - a1 * s1 - a2 * s2;
      return [y, s1];
    };

    [y1a, y1b] = res(v.f1, 90, glottal, y1a, y1b);
    [y2a, y2b] = res(v.f2, 130, glottal, y2a, y2b);
    [y3a, y3b] = res(v.f3, 190, glottal, y3a, y3b);

    // High-frequency consonant/sibilant bursts at syllable onsets (4-7 kHz energy)
    const noise = rand();
    sibLp = 0.65 * sibLp + 0.35 * noise;
    const hpNoise = noise - sibLp;
    const isConsonant = sylPhase < 0.16 && phraseEnv > 0.5 ? Math.sin((Math.PI * sylPhase) / 0.16) : 0;

    const voice = (0.55 * y1a + 0.38 * y2a + 0.28 * y3a) * sylEnv + 0.22 * hpNoise * isConsonant;
    // Smooth 10 ms edge fade for seamless loop
    const edge = Math.min(1, i / (0.01 * sr), (len - 1 - i) / (0.01 * sr));
    const sample = Math.tanh(voice * 1.1) * 0.22 * edge;
    L[i] = sample;
    R[i] = sample;
  }
  return buf;
}

/** Synthesize a 6-second café / restaurant buffer (speech + pink babble/clatter at ~+3 dB SNR). */
function buildCafeBuffer(ctx: AudioContext, speechBuf: AudioBuffer): AudioBuffer {
  const sr = ctx.sampleRate;
  const len = speechBuf.length;
  const buf = ctx.createBuffer(2, len, sr);
  const sL = speechBuf.getChannelData(0);
  const L = buf.getChannelData(0);
  const R = buf.getChannelData(1);

  let seedL = 0xcafe001;
  let seedR = 0xcafe002;
  const randL = () => { seedL = (seedL * 1664525 + 1013904223) >>> 0; return (seedL / 0xffffffff) * 2 - 1; };
  const randR = () => { seedR = (seedR * 1664525 + 1013904223) >>> 0; return (seedR / 0xffffffff) * 2 - 1; };

  // Paul Kellet pink filter states per ear for decorrelated stereo café ambience
  let b0L = 0, b1L = 0, b2L = 0, b0R = 0, b1R = 0, b2R = 0;
  for (let i = 0; i < len; i++) {
    const t = i / sr;
    const wL = randL();
    const wR = randR();
    b0L = 0.997 * b0L + wL * 0.029;
    b1L = 0.985 * b1L + wL * 0.032;
    b2L = 0.950 * b2L + wL * 0.048;
    const pinkL = b0L + b1L + b2L + wL * 0.015;

    b0R = 0.997 * b0R + wR * 0.029;
    b1R = 0.985 * b1R + wR * 0.032;
    b2R = 0.950 * b2R + wR * 0.048;
    const pinkR = b0R + b1R + b2R + wR * 0.015;

    const chatterMod = 0.75 + 0.25 * Math.sin(2 * Math.PI * 1.7 * t) * Math.cos(2 * Math.PI * 0.6 * t);
    const edge = Math.min(1, i / (0.01 * sr), (len - 1 - i) / (0.01 * sr));
    L[i] = (sL[i] + pinkL * 0.38 * chatterMod) * edge;
    R[i] = (sL[i] + pinkR * 0.38 * chatterMod) * edge;
  }
  return buf;
}

/** Synthesize a 8-second stereo musical chord progression with rich harmonics (200 Hz - 6 kHz). */
function buildMusicBuffer(ctx: AudioContext): AudioBuffer {
  const sr = ctx.sampleRate;
  const dur = 8.0;
  const len = Math.floor(sr * dur);
  const buf = ctx.createBuffer(2, len, sr);
  const L = buf.getChannelData(0);
  const R = buf.getChannelData(1);

  const chords = [
    [261.63, 329.63, 392.0, 493.88, 587.33], // Cmaj9
    [220.0, 261.63, 329.63, 392.0, 493.88],  // Am9
    [174.61, 220.0, 261.63, 329.63, 440.0],  // Fmaj7
    [196.0, 246.94, 293.66, 329.63, 392.0],  // G6
  ];

  for (let i = 0; i < len; i++) {
    const t = i / sr;
    const bar = Math.floor(t / 2.0) % chords.length;
    const localT = t % 2.0;
    const env = Math.min(1, localT / 0.04) * Math.exp(-localT * 0.85);
    const chord = chords[bar];
    let sL = 0;
    let sR = 0;
    for (let n = 0; n < chord.length; n++) {
      const f = chord[n];
      // Fundamental + 2nd, 3rd, 5th harmonics so high-frequency gain is clearly audible
      const wave =
        0.55 * Math.sin(2 * Math.PI * f * t) +
        0.24 * Math.sin(2 * Math.PI * f * 2 * t) +
        0.13 * Math.sin(2 * Math.PI * f * 3 * t) +
        0.08 * Math.sin(2 * Math.PI * f * 5 * t);
      const pan = (n / (chord.length - 1)) * 0.6 - 0.3;
      sL += wave * (0.5 - pan * 0.5);
      sR += wave * (0.5 + pan * 0.5);
    }
    const edge = Math.min(1, i / (0.01 * sr), (len - 1 - i) / (0.01 * sr));
    L[i] = (sL / chord.length) * env * 0.32 * edge;
    R[i] = (sR / chord.length) * env * 0.32 * edge;
  }
  return buf;
}

/** Synthesize a 4-second stereo pink or brown noise buffer for the tinnitus masker. */
function buildMaskerBuffer(ctx: AudioContext, kind: "pink" | "brown"): AudioBuffer {
  const sr = ctx.sampleRate;
  const len = Math.floor(sr * 4.0);
  const buf = ctx.createBuffer(2, len, sr);
  let seed = kind === "pink" ? 0x11112222 : 0x33334444;
  const rand = () => { seed = (seed * 1664525 + 1013904223) >>> 0; return (seed / 0xffffffff) * 2 - 1; };

  for (let ch = 0; ch < 2; ch++) {
    const out = buf.getChannelData(ch);
    let b0 = 0, b1 = 0, b2 = 0, last = 0;
    for (let i = 0; i < len; i++) {
      const w = rand();
      let v: number;
      if (kind === "pink") {
        b0 = 0.997 * b0 + w * 0.029;
        b1 = 0.985 * b1 + w * 0.032;
        b2 = 0.950 * b2 + w * 0.048;
        v = (b0 + b1 + b2 + w * 0.015) * 0.65;
      } else {
        last = (last + 0.02 * w) / 1.02;
        v = last * 2.2;
      }
      const edge = Math.min(1, i / (0.02 * sr), (len - 1 - i) / (0.02 * sr));
      out[i] = Math.max(-0.5, Math.min(0.5, v)) * edge;
    }
  }
  return buf;
}

interface EarChain {
  lossFilters: BiquadFilterNode[];
  bandFilters: BiquadFilterNode[];
  bandComps: DynamicsCompressorNode[];
  bandGains: GainNode[];
  dryGain: GainNode;
  wetGain: GainNode;
  earOut: GainNode;
}

export class AudioPreviewEngine {
  private ctx: AudioContext | null = null;
  private running = false;
  private currentSource: AuditionSource = "speech";

  private speechBuf: AudioBuffer | null = null;
  private cafeBuf: AudioBuffer | null = null;
  private musicBuf: AudioBuffer | null = null;
  private userBuf: AudioBuffer | null = null;
  private pinkBuf: AudioBuffer | null = null;
  private brownBuf: AudioBuffer | null = null;

  private sceneSrcNode: AudioBufferSourceNode | null = null;
  private streamSrcNode: AudioBufferSourceNode | null = null;
  private maskerSrcNode: AudioBufferSourceNode | null = null;

  private sceneBus: GainNode | null = null;
  private streamBus: GainNode | null = null;
  private maskerGain: GainNode | null = null;
  private masterGain: GainNode | null = null;
  private limiter: DynamicsCompressorNode | null = null;
  private inAnalyser: AnalyserNode | null = null;
  private outAnalyser: AnalyserNode | null = null;
  private meterBuf = new Float32Array(256);

  private ears: { left: EarChain; right: EarChain } | null = null;

  isRunning(): boolean {
    return this.running;
  }

  hasUserFile(): boolean {
    return this.userBuf !== null;
  }

  async loadUserAudioFile(file: File): Promise<string> {
    const arrayBuf = await file.arrayBuffer();
    const ctx = this.ensureContext();
    this.userBuf = await ctx.decodeAudioData(arrayBuf.slice(0));
    if (this.running && this.currentSource === "file") {
      this.restartSceneSource("file");
    }
    return file.name;
  }

  private ensureContext(): AudioContext {
    if (!this.ctx) {
      const Ctor = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      this.ctx = new Ctor();
    }
    return this.ctx;
  }

  private buildEarChain(ctx: AudioContext, input: AudioNode, channelIndex: number, splitter: ChannelSplitterNode): EarChain {
    const sr = ctx.sampleRate;
    const maxF = sr * 0.44;

    // Optional simulated hearing-loss EQ chain (8 peaking filters in series)
    const lossFilters: BiquadFilterNode[] = AUDIOGRAM_FREQS.map((f) => {
      const biq = ctx.createBiquadFilter();
      biq.type = f === 250 ? "lowshelf" : f === 8000 ? "highshelf" : "peaking";
      biq.frequency.value = Math.min(f, maxF);
      biq.Q.value = 1.1;
      biq.gain.value = 0;
      return biq;
    });

    splitter.connect(lossFilters[0], channelIndex);
    for (let i = 0; i < lossFilters.length - 1; i++) {
      lossFilters[i].connect(lossFilters[i + 1]);
    }
    const postLoss = lossFilters[lossFilters.length - 1];

    // Parallel 8-band filterbank + WDRC dynamics compressor
    const wetSum = ctx.createGain();
    // Normalize 8 parallel bandpass filters to ~unity broadband throughput
    wetSum.gain.value = 0.62;

    const bandFilters: BiquadFilterNode[] = [];
    const bandComps: DynamicsCompressorNode[] = [];
    const bandGains: GainNode[] = [];

    AUDIOGRAM_FREQS.forEach((f) => {
      const bp = ctx.createBiquadFilter();
      bp.type = "bandpass";
      bp.frequency.value = Math.min(f, maxF);
      bp.Q.value = 1.35;

      const comp = ctx.createDynamicsCompressor();
      comp.attack.value = 0.005;
      comp.release.value = 0.08;
      comp.knee.value = 6;
      comp.threshold.value = -24;
      comp.ratio.value = 1.5;

      const gain = ctx.createGain();
      gain.gain.value = 1.0;

      postLoss.connect(bp);
      bp.connect(comp);
      comp.connect(gain);
      gain.connect(wetSum);

      bandFilters.push(bp);
      bandComps.push(comp);
      bandGains.push(gain);
    });

    const dryGain = ctx.createGain();
    dryGain.gain.value = 0;
    postLoss.connect(dryGain);

    const wetGain = ctx.createGain();
    wetGain.gain.value = 1;
    wetSum.connect(wetGain);

    const earOut = ctx.createGain();
    dryGain.connect(earOut);
    wetGain.connect(earOut);

    void input;
    return { lossFilters, bandFilters, bandComps, bandGains, dryGain, wetGain, earOut };
  }

  async start(params: PreviewParams): Promise<void> {
    if (this.running) {
      this.update(params);
      return;
    }
    const ctx = this.ensureContext();
    if (ctx.state === "suspended") await ctx.resume();

    if (!this.speechBuf) this.speechBuf = buildSpeechBuffer(ctx);
    if (!this.cafeBuf) this.cafeBuf = buildCafeBuffer(ctx, this.speechBuf);
    if (!this.musicBuf) this.musicBuf = buildMusicBuffer(ctx);
    if (!this.pinkBuf) this.pinkBuf = buildMaskerBuffer(ctx, "pink");
    if (!this.brownBuf) this.brownBuf = buildMaskerBuffer(ctx, "brown");

    // Scene bus -> input analyser -> stereo splitter -> L/R EarChains -> merger
    this.sceneBus = ctx.createGain();
    this.inAnalyser = ctx.createAnalyser();
    this.inAnalyser.fftSize = 256;
    this.sceneBus.connect(this.inAnalyser);

    const splitter = ctx.createChannelSplitter(2);
    this.inAnalyser.connect(splitter);

    const leftChain = this.buildEarChain(ctx, this.inAnalyser, 0, splitter);
    const rightChain = this.buildEarChain(ctx, this.inAnalyser, 1, splitter);
    this.ears = { left: leftChain, right: rightChain };

    const merger = ctx.createChannelMerger(2);
    leftChain.earOut.connect(merger, 0, 0);
    rightChain.earOut.connect(merger, 0, 1);

    // Stream bus (for Mic/Stream Blend audition)
    this.streamBus = ctx.createGain();
    this.streamBus.gain.value = 0;

    // Tinnitus masker bus
    this.maskerGain = ctx.createGain();
    this.maskerGain.gain.value = 0;

    // Master gain (safety start: fade in from 0 to masterDb over 300 ms)
    this.masterGain = ctx.createGain();
    const now = ctx.currentTime;
    this.masterGain.gain.setValueAtTime(0.0001, now);
    this.masterGain.gain.linearRampToValueAtTime(dbToLin(params.masterDb), now + FADE_IN_S);

    // Hard MPO brickwall limiter + soft-clip safety wave shaper
    this.limiter = ctx.createDynamicsCompressor();
    this.limiter.attack.value = 0.001;
    this.limiter.release.value = 0.05;
    this.limiter.knee.value = 0;
    this.limiter.ratio.value = 20;

    const shaper = ctx.createWaveShaper();
    const curve = new Float32Array(256);
    for (let i = 0; i < 256; i++) {
      const x = (i * 2) / 255 - 1;
      curve[i] = 0.95 * Math.tanh(x * 1.15);
    }
    shaper.curve = curve;

    this.outAnalyser = ctx.createAnalyser();
    this.outAnalyser.fftSize = 256;

    merger.connect(this.masterGain);
    this.streamBus.connect(this.masterGain);
    this.maskerGain.connect(this.masterGain);
    this.masterGain.connect(this.limiter);
    this.limiter.connect(shaper);
    shaper.connect(this.outAnalyser);
    this.outAnalyser.connect(ctx.destination);

    // Start looping sources
    this.running = true;
    this.restartSceneSource(params.source);
    this.startStreamSource();
    this.restartMaskerSource(params.maskerMode);
    this.update(params, true);
  }

  private restartSceneSource(source: AuditionSource): void {
    if (!this.ctx || !this.sceneBus) return;
    if (this.sceneSrcNode) {
      try { this.sceneSrcNode.stop(); } catch {}
      this.sceneSrcNode.disconnect();
    }
    this.currentSource = source;
    const buf =
      source === "cafe"
        ? this.cafeBuf
        : source === "music"
          ? this.musicBuf
          : source === "file" && this.userBuf
            ? this.userBuf
            : this.speechBuf;
    if (!buf) return;
    const node = this.ctx.createBufferSource();
    node.buffer = buf;
    node.loop = true;
    node.connect(this.sceneBus);
    node.start();
    this.sceneSrcNode = node;
  }

  private startStreamSource(): void {
    if (!this.ctx || !this.streamBus || !this.musicBuf) return;
    const node = this.ctx.createBufferSource();
    node.buffer = this.musicBuf;
    node.loop = true;
    node.connect(this.streamBus);
    node.start();
    this.streamSrcNode = node;
  }

  private restartMaskerSource(mode: MaskerMode): void {
    if (!this.ctx || !this.maskerGain) return;
    if (this.maskerSrcNode) {
      try { this.maskerSrcNode.stop(); } catch {}
      this.maskerSrcNode.disconnect();
      this.maskerSrcNode = null;
    }
    if (mode === 0) return;
    const buf = mode === 2 ? this.brownBuf : this.pinkBuf;
    if (!buf) return;
    const node = this.ctx.createBufferSource();
    node.buffer = buf;
    node.loop = true;
    node.connect(this.maskerGain);
    node.start();
    this.maskerSrcNode = node;
  }

  private lastMaskerMode: MaskerMode = 0;

  update(params: PreviewParams, skipMasterRamp = false): void {
    if (!this.running || !this.ctx || !this.ears || !this.sceneBus || !this.streamBus || !this.maskerGain || !this.masterGain || !this.limiter) {
      return;
    }
    const now = this.ctx.currentTime;

    if (params.source !== this.currentSource) {
      this.restartSceneSource(params.source);
    }
    if (params.maskerMode !== this.lastMaskerMode) {
      this.lastMaskerMode = params.maskerMode;
      this.restartMaskerSource(params.maskerMode);
    }

    // Update L/R simulated loss, 8-band WDRC, and click-free A/B crossfade
    const applyEar = (chain: EarChain, hl: number[], bands: BandFit[]) => {
      for (let i = 0; i < AUDIOGRAM_FREQS.length; i++) {
        // Simulated hearing loss attenuation (gentle, safe, up to -30 dB)
        const lossAtten = params.simulateLoss ? -Math.min(30, Math.max(0, hl[i] - 15) * 0.55) : 0;
        chain.lossFilters[i].gain.setTargetAtTime(lossAtten, now, PARAM_TAU_S);

        // WDRC band parameters from NAL-NL2 fitting
        const b = bands[i];
        // Map kneepoint (50 dB SPL nominal) to dBFS (-32 dBFS nominal)
        const threshDbfs = Math.max(-50, Math.min(-6, -32 + (b.kneepoint_db_spl - 50) * 0.6));
        chain.bandComps[i].threshold.setTargetAtTime(threshDbfs, now, PARAM_TAU_S);
        chain.bandComps[i].ratio.setTargetAtTime(Math.max(1.0, Math.min(4.0, b.compression_ratio)), now, PARAM_TAU_S);

        // Apply conversational insertion gain (capped safely for headphone comfort at +24 dB)
        const gainDb = Math.min(24, Math.max(-6, b.gain_conv_db * 0.75));
        chain.bandGains[i].gain.setTargetAtTime(dbToLin(gainDb), now, PARAM_TAU_S);
      }

      chain.dryGain.gain.setTargetAtTime(params.bypass ? 1.0 : 0.0, now, CROSSFADE_TAU_S);
      chain.wetGain.gain.setTargetAtTime(params.bypass ? 0.0 : 1.0, now, CROSSFADE_TAU_S);
    };

    applyEar(this.ears.left, params.audiogram.left, params.fitting.left.bands);
    applyEar(this.ears.right, params.audiogram.right, params.fitting.right.bands);

    // Mic/Stream Blend
    const blend = Math.max(0, Math.min(1, params.blendPct / 100));
    this.sceneBus.gain.setTargetAtTime(Math.cos(blend * Math.PI * 0.5), now, PARAM_TAU_S);
    this.streamBus.gain.setTargetAtTime(Math.sin(blend * Math.PI * 0.5) * 0.75, now, PARAM_TAU_S);

    // Tinnitus masker
    const maskerLin = params.maskerMode === 0 ? 0 : (Math.max(0, Math.min(100, params.maskerLevel)) / 100) * 0.25;
    this.maskerGain.gain.setTargetAtTime(maskerLin, now, PARAM_TAU_S);

    // Master volume
    if (!skipMasterRamp) {
      const clampedMaster = Math.max(-36, Math.min(0, params.masterDb));
      this.masterGain.gain.setTargetAtTime(dbToLin(clampedMaster), now, PARAM_TAU_S);
    }

    // Hard MPO limiter threshold derived from strictest effective ear ceiling
    const effL = appliedCeiling(params.mpo.left, params.fitting.left.bands.map((b) => b.mpo_db_spl));
    const effR = appliedCeiling(params.mpo.right, params.fitting.right.bands.map((b) => b.mpo_db_spl));
    const limThresh = mpoToLimiterDbfs(Math.min(effL, effR));
    this.limiter.threshold.setTargetAtTime(limThresh, now, PARAM_TAU_S);
  }

  getLevelsDbfs(): { input: number; output: number } {
    if (!this.running || !this.inAnalyser || !this.outAnalyser) return { input: -60, output: -60 };
    const measure = (an: AnalyserNode) => {
      an.getFloatTimeDomainData(this.meterBuf);
      let sum = 0;
      for (let i = 0; i < this.meterBuf.length; i++) sum += this.meterBuf[i] * this.meterBuf[i];
      const rms = Math.sqrt(sum / this.meterBuf.length);
      return rms > 1e-6 ? Math.max(-60, Math.min(0, 20 * Math.log10(rms))) : -60;
    };
    return { input: measure(this.inAnalyser), output: measure(this.outAnalyser) };
  }

  stop(): void {
    if (!this.running) return;
    this.running = false;
    try { this.sceneSrcNode?.stop(); } catch {}
    try { this.streamSrcNode?.stop(); } catch {}
    try { this.maskerSrcNode?.stop(); } catch {}
    this.sceneSrcNode?.disconnect();
    this.streamSrcNode?.disconnect();
    this.maskerSrcNode?.disconnect();
    this.sceneSrcNode = null;
    this.streamSrcNode = null;
    this.maskerSrcNode = null;
    this.lastMaskerMode = 0;
  }

  dispose(): void {
    this.stop();
    if (this.ctx) {
      void this.ctx.close();
      this.ctx = null;
    }
  }
}
