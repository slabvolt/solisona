"""Synthetic binaural test scenes and WAV helpers."""

from __future__ import annotations

import wave
from pathlib import Path

import numpy as np
from scipy import signal

from .beamformer import acoustic_delay_samples
from .mpo import spl_to_peak

FS = 48000


def fractional_delay(x: np.ndarray, delay_samples: float) -> np.ndarray:
    """Delay ``x`` by a possibly fractional number of samples (FFT phase shift)."""
    n = len(x)
    spec = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(n)
    return np.fft.irfft(spec * np.exp(-2j * np.pi * freqs * delay_samples), n=n)


def mic_pair(source: np.ndarray, angle_deg: float, fs: int = FS) -> tuple[np.ndarray, np.ndarray]:
    """Free-field front and rear microphone signals for a source at ``angle_deg``.

    0 deg is in front. The rear microphone is delayed relative to the front
    microphone by tau * cos(angle).
    """
    tau = acoustic_delay_samples(fs=fs)
    rel = tau * np.cos(np.deg2rad(angle_deg))
    return source.copy(), fractional_delay(source, rel)


def _speech_like(n: int, fs: int, rng: np.random.Generator) -> np.ndarray:
    """Formant-filtered pulse train with syllable-rate amplitude modulation."""
    t = np.arange(n) / fs
    f0 = 130.0 + 15.0 * np.sin(2 * np.pi * 0.7 * t)
    phase = 2 * np.pi * np.cumsum(f0) / fs
    buzz = signal.sawtooth(phase, width=0.5)
    # Vowel formants that move slowly.
    y = np.zeros(n)
    for f, bw, g in ((700, 130, 1.0), (1220, 160, 0.6), (2600, 220, 0.35)):
        b, a = signal.iirpeak(f, f / bw, fs=fs)
        y += g * signal.lfilter(b, a, buzz)
    syll = 0.55 + 0.45 * np.sin(2 * np.pi * 3.5 * t) ** 2
    # Short gaps between phrases.
    gate = ((t % 1.6) < 1.25).astype(float)
    y *= syll * gate
    y += 0.002 * rng.standard_normal(n)
    y /= np.max(np.abs(y)) + 1e-12
    return y


def _pink(n: int, rng: np.random.Generator) -> np.ndarray:
    white = rng.standard_normal(n)
    spec = np.fft.rfft(white)
    freqs = np.fft.rfftfreq(n)
    scale = np.ones_like(freqs)
    scale[1:] = 1.0 / np.sqrt(freqs[1:])
    y = np.fft.irfft(spec * scale, n=n)
    y /= np.max(np.abs(y)) + 1e-12
    return y


def make_demo_scene(seconds: float = 5.0, fs: int = FS, seed: int = 7) -> dict[str, np.ndarray]:
    """Binaural scene: front speech, rear babble, a feedback whistle, a door slam.

    Returns four microphone channels scaled so that 0 dBFS peak = 118 dB SPL:
    left_front, left_rear, right_front, right_rear, plus the clean front speech.
    """
    rng = np.random.default_rng(seed)
    n = int(round(seconds * fs))
    t = np.arange(n) / fs

    speech = _speech_like(n, fs, rng) * spl_to_peak(68.0)
    babble = _pink(n, rng)
    # Babble-like amplitude flutter.
    babble *= 0.6 + 0.4 * np.sin(2 * np.pi * 2.3 * t + 0.4) ** 2
    babble *= spl_to_peak(64.0) / (np.max(np.abs(babble)) + 1e-12)

    whistle = np.zeros(n)
    w0, w1 = int(2.2 * fs), int(3.1 * fs)
    tw = t[w0:w1] - t[w0]
    whistle[w0:w1] = spl_to_peak(78.0) * np.sin(2 * np.pi * 3150.0 * tw) * np.minimum(1.0, tw / 0.15)

    slam = np.zeros(n)
    s0 = int(3.8 * fs)
    ts = np.arange(n - s0) / fs
    slam[s0:] = np.exp(-ts / 0.012) * np.sin(2 * np.pi * 180.0 * ts)
    slam[s0] += 1.0
    slam *= 0.98 / (np.max(np.abs(slam)) + 1e-12)  # almost full scale

    front_src = speech + whistle + slam
    rear_src = babble + 0.35 * whistle + 0.8 * slam

    lf, lr_from_front = mic_pair(front_src, 0.0, fs)
    rf_front, rr_front = mic_pair(front_src, 0.0, fs)
    lf_rear, lr_rear = mic_pair(rear_src, 180.0, fs)
    rf_rear, rr_rear = mic_pair(rear_src, 180.0, fs)

    # Small head shadow: the far ear hears the front source slightly quieter.
    left_front = lf + lf_rear
    left_rear = lr_from_front + lr_rear
    right_front = 0.9 * rf_front + rf_rear
    right_rear = 0.9 * rr_front + rr_rear
    return {
        "left_front": left_front,
        "left_rear": left_rear,
        "right_front": right_front,
        "right_rear": right_rear,
        "speech": speech,
        "fs": fs,
    }


def write_wav(path: str | Path, data: np.ndarray, fs: int = FS) -> None:
    """Write float audio in [-1, 1] as 16-bit PCM. ``data`` is (n,) or (n, ch)."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    x = np.asarray(data, dtype=float)
    if x.ndim == 1:
        channels = 1
        frames = x
    else:
        channels = x.shape[1]
        frames = x
    pcm = np.clip(np.round(frames * 32767.0), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(channels)
        wf.setsampwidth(2)
        wf.setframerate(fs)
        wf.writeframes(pcm.tobytes())


def read_wav(path: str | Path) -> tuple[int, np.ndarray]:
    """Read a PCM WAV as float in [-1, 1]. Returns (fs, samples) with shape (n, ch)."""
    with wave.open(str(path), "rb") as wf:
        fs = wf.getframerate()
        ch = wf.getnchannels()
        sw = wf.getsampwidth()
        raw = wf.readframes(wf.getnframes())
    if sw == 2:
        x = np.frombuffer(raw, dtype="<i2").astype(float) / 32768.0
    elif sw == 3:
        a = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        v = (a[:, 0].astype(np.int32) | (a[:, 1].astype(np.int32) << 8) | (a[:, 2].astype(np.int32) << 16))
        v = np.where(v >= 1 << 23, v - (1 << 24), v)
        x = v.astype(float) / float(1 << 23)
    elif sw == 4:
        x = np.frombuffer(raw, dtype="<i4").astype(float) / float(1 << 31)
    elif sw == 1:
        x = (np.frombuffer(raw, dtype=np.uint8).astype(float) - 128.0) / 128.0
    else:
        raise ValueError(f"unsupported sample width {sw}")
    return fs, x.reshape(-1, ch)


def feedback_path_ir(fs: int = FS, delay_ms: float = 1.5, length: int = 160) -> np.ndarray:
    """Receiver-to-microphone leakage through a vent, unit peak gain.

    A pure delay of ``delay_ms`` (about 1.5 ms for a BTE vent and the ear
    canal) followed by a short resonance around 3 kHz, the region where
    hearing-aid feedback usually oscillates, plus a weaker 1.2 kHz mode.
    """
    d = int(round(delay_ms * 1e-3 * fs))
    t = np.arange(length - d) / fs
    tail = (np.exp(-t / 0.0006) * np.sin(2 * np.pi * 3100.0 * t)
            + 0.45 * np.exp(-t / 0.0012) * np.sin(2 * np.pi * 1250.0 * t + 0.7))
    h = np.zeros(length)
    h[d:] = tail
    # Normalise so the peak magnitude response is 1 (0 dB at the worst frequency).
    H = np.abs(np.fft.rfft(h, 4096)).max()
    return h / H


try:  # numba is optional; the pure-Python path gives identical results.
    from numba import njit as _njit
except Exception:  # pragma: no cover
    _njit = None


def _sosfilt_df2t(sos: np.ndarray, x: np.ndarray, zi: np.ndarray) -> np.ndarray:
    y = np.empty_like(x)
    for n in range(len(x)):
        v = x[n]
        for s in range(sos.shape[0]):
            b0, b1, b2, a0, a1, a2 = sos[s]
            out = b0 * v + zi[s, 0]
            zi[s, 0] = b1 * v - a1 * out + zi[s, 1]
            zi[s, 1] = b2 * v - a2 * out
            v = out
        y[n] = v
    return y


if _njit is not None:
    _sosfilt_df2t = _njit(cache=False)(_sosfilt_df2t)


class _StreamingSOS:
    """Transposed direct-form II cascade, same convention as scipy sosfilt."""

    def __init__(self, sos: np.ndarray) -> None:
        self.sos = np.ascontiguousarray(np.asarray(sos, dtype=float))
        self.zi = np.zeros((self.sos.shape[0], 2))

    def __call__(self, x: np.ndarray) -> np.ndarray:
        if _njit is not None:
            return _sosfilt_df2t(self.sos, np.ascontiguousarray(x, dtype=float), self.zi)
        y, self.zi = signal.sosfilt(self.sos, np.ascontiguousarray(x, dtype=float), zi=self.zi)
        return y


class _StreamingFIR:
    def __init__(self, h: np.ndarray) -> None:
        self.h = np.asarray(h, dtype=float)
        self.zi = np.zeros(max(0, len(self.h) - 1))

    def __call__(self, x: np.ndarray) -> np.ndarray:
        if len(self.h) == 1:
            return self.h[0] * x
        y, self.zi = signal.lfilter(self.h, [1.0], x, zi=self.zi)
        return y


class _StreamingFilterbank:
    """Block-wise version of wdrc.Filterbank with state between blocks."""

    def __init__(self, fs: int) -> None:
        from .wdrc import CROSSOVERS_HZ, lr4

        self.cross = list(CROSSOVERS_HZ)
        self.tree = [(_StreamingSOS(lr4(fc, "low", fs)), _StreamingSOS(lr4(fc, "high", fs)))
                     for fc in self.cross]
        self.comp = {(k, j): (_StreamingSOS(lr4(self.cross[j], "low", fs)),
                              _StreamingSOS(lr4(self.cross[j], "high", fs)))
                     for k in range(len(self.cross)) for j in range(k + 1, len(self.cross))}

    def split(self, x: np.ndarray) -> np.ndarray:
        rem = x
        bands = []
        for lo, hi in self.tree:
            bands.append(lo(rem))
            rem = hi(rem)
        bands.append(rem)
        for k in range(len(self.cross)):
            for j in range(k + 1, len(self.cross)):
                lo, hi = self.comp[(k, j)]
                bands[k] = lo(bands[k]) + hi(bands[k])
        return np.vstack(bands)


def simulate_feedback_loop(source: np.ndarray, fitting, method: str = "none",
                          forward_gain_db: float = 0.0, path_gain_db: float = -20.0,
                          fs: int = FS, block: int = 32, mpo_db_spl: float = 100.0,
                          decorrelation_ms: float = 0.5, nfxlms_mu: float = 0.025,
                          bulk_delay_ms: float = 1.0,
                          path_ir: np.ndarray | None = None,
                          ar_order: int = 4,
                          tonal_guard: bool = True,
                          freeze_adaptation: bool = False,
                          taps: int = 96) -> dict[str, object]:
    """Closed-loop simulation of one ear with acoustic feedback.

    ``source`` is the sound arriving at the microphone. In each block the
    microphone signal is ``source + path_gain * F * receiver``, with F from
    :func:`feedback_path_ir`. The block is shorter than the feedback delay, so
    the loop only uses receiver samples that have already been produced.

    Chain: 100 Hz high-pass, NFXLMS canceller (``nfxlms`` only), 8-band WDRC,
    notch suppressor (``notch`` only), extra forward gain, decorrelation delay
    (``nfxlms`` only), hard MPO limiter.

    The canceller reference is delayed by ``bulk_delay_ms`` so that its 64 taps
    (1.33 ms) straddle the feedback arrival instead of being spent on the
    silent part of the path delay.

    ``method`` is ``none``, ``notch`` or ``nfxlms``.
    """
    from .feedback import FeedbackSuppressor
    from .mpo import MPOLimiter
    from .nfxlms import NFXLMSCanceller
    from .pipeline import highpass_sos
    from .wdrc import LevelDetector, WDRC, gain_for_level

    if method not in ("none", "notch", "nfxlms", "pem_afc", "nlms"):
        raise ValueError("method must be none, notch, nfxlms, pem_afc or nlms")
    use_canc = method in ("nfxlms", "pem_afc", "nlms")
    eff_ar = 0 if method == "nlms" else ar_order
    x = np.asarray(source, dtype=float)
    n = len(x)
    h = feedback_path_ir(fs) if path_ir is None else np.asarray(path_ir, dtype=float)
    h = np.asarray(h, dtype=float) * 10 ** (path_gain_db / 20.0)
    Lh = len(h)
    hp = _StreamingSOS(highpass_sos(fs))
    fb = _StreamingFilterbank(fs)
    wdrc = WDRC(fitting, fs=fs)
    dets = [LevelDetector(fs, wdrc.attack_ms, wdrc.release_ms) for _ in fitting.bands]
    notch = FeedbackSuppressor(fs=fs, enabled=(method == "notch"))
    canc = (
        NFXLMSCanceller(
            fs=fs,
            taps=taps,
            mu=nfxlms_mu,
            ar_order=eff_ar,
            tonal_guard=tonal_guard,
            freeze_adaptation=freeze_adaptation,
        )
        if use_canc
        else None
    )
    lim = MPOLimiter(mpo_db_spl)
    g = 10 ** (forward_gain_db / 20.0)
    dec = int(round(decorrelation_ms * 1e-3 * fs)) if use_canc else 0
    dec_buf = np.zeros(dec)
    bulk = int(round(bulk_delay_ms * 1e-3 * fs))

    mic = np.zeros(n)
    out = np.zeros(n)
    rx = np.zeros(Lh + 1)  # rx[k] = receiver output k samples ago (rx[0] unused: path starts later)
    ref = np.zeros((canc.taps if canc else 1) + bulk + 2)
    for s in range(0, n, block):
        e = min(n, s + block)
        m = e - s
        # Feedback depends only on receiver samples before this block, because
        # the path delay is longer than the block.
        prev = out[max(0, s - Lh):s]
        if len(prev):
            # conv[len(prev) + i] is the feedback arriving at sample s + i.
            conv = signal.fftconvolve(prev, h)
            seg = conv[len(prev):len(prev) + m]
            fbs = np.zeros(m)
            fbs[:len(seg)] = seg
        else:
            fbs = np.zeros(m)
        mic[s:e] = x[s:e] + fbs
        d = hp(mic[s:e])
        if canc is not None:
            idx = np.arange(s, e) - 1 - bulk
            u_blk = np.where(idx >= 0, out[np.maximum(idx, 0)], 0.0)
            d = canc.cancel_block(d, u_blk)
        bands = fb.split(d)
        y = np.zeros(m)
        for b, band in enumerate(fitting.bands):
            rms = dets[b].process(bands[b])
            level = 20 * np.log10(np.maximum(rms * np.sqrt(2.0), 1e-12)) + wdrc.full_scale_spl
            y += bands[b] * 10 ** (gain_for_level(level, band, wdrc.expansion_ratio) / 20.0)
        if method == "notch":
            y = notch.process(y)
        y = y * g
        if dec:
            yd = np.concatenate([dec_buf, y])
            y = yd[:m]
            dec_buf = yd[m:]
        out[s:e] = lim.process(y)
    return {"mic": mic, "output": out, "canceller": canc}

def make_wind_noise(
    seconds: float = 2.0,
    fs: int = FS,
    seed: int = 11,
    level_db_spl: float = 78.0,
    asymmetry_db: float = 6.0,
) -> tuple[np.ndarray, np.ndarray]:
    """Generate uncorrelated turbulent wind noise (<1 kHz) for front and rear mics.

    Rear mic is sheltered by asymmetry_db relative to the front mic.
    """
    rng = np.random.default_rng(seed)
    n = int(round(seconds * fs))
    sos = signal.butter(2, 450.0, btype="lowpass", fs=fs, output="sos")
    f_w = signal.sosfilt(sos, rng.standard_normal(n))
    r_w = signal.sosfilt(sos, rng.standard_normal(n))
    # Slow wind-gust envelope
    t = np.arange(n) / fs
    gust = 0.65 + 0.35 * np.sin(2.0 * np.pi * 0.9 * t + 0.3) ** 2
    f_w *= gust
    r_w *= gust
    rms_f = float(np.sqrt(np.mean(f_w ** 2))) + 1e-12
    rms_r = float(np.sqrt(np.mean(r_w ** 2))) + 1e-12
    target_rms = spl_to_peak(level_db_spl) / np.sqrt(2.0)
    f_w = f_w * (target_rms / rms_f)
    r_w = r_w * (target_rms * 10.0 ** (-asymmetry_db / 20.0) / rms_r)
    return f_w, r_w


def make_music_signal(
    seconds: float = 3.0,
    fs: int = FS,
    seed: int = 19,
    level_db_spl: float = 105.0,
    style: str = "produced",
) -> np.ndarray:
    """Synthetic polyphonic music signal calibrated to level_db_spl RMS."""
    rng = np.random.default_rng(seed)
    n = int(round(seconds * fs))
    t = np.arange(n) / fs
    # Four-bar chord progression (C major -> A minor -> F major -> G major)
    chords = [
        (261.63, 329.63, 392.00, 523.25),
        (220.00, 261.63, 329.63, 440.00),
        (174.61, 220.00, 261.63, 349.23),
        (196.00, 246.94, 293.66, 392.00),
    ]
    y = np.zeros(n, dtype=float)
    seg_len = max(1, n // len(chords))
    for idx, freqs in enumerate(chords):
        s = idx * seg_len
        e = n if idx == len(chords) - 1 else (idx + 1) * seg_len
        ts = t[s:e] - t[s]
        env = np.minimum(1.0, ts / 0.02) * np.exp(-ts / (1.8 if style == 'produced' else 0.45))
        chord = np.zeros(e - s, dtype=float)
        for f0 in freqs:
            for h, amp in ((1, 1.0), (2, 0.45), (3, 0.22), (4, 0.10)):
                chord += amp * np.sin(2.0 * np.pi * f0 * h * ts)
        y[s:e] += chord * env
    if style == 'live':
        # Add sharper acoustic transient plucks (higher crest factor)
        for beat in np.arange(0.15, seconds, 0.5):
            b0 = int(beat * fs)
            blen = min(int(0.12 * fs), n - b0)
            if blen > 0:
                tb = np.arange(blen) / fs
                y[b0:b0 + blen] += 2.2 * np.exp(-tb / 0.025) * np.sin(2.0 * np.pi * 880.0 * tb)
    y += 1e-4 * rng.standard_normal(n)
    rms = float(np.sqrt(np.mean(y ** 2))) + 1e-12
    target_rms = spl_to_peak(level_db_spl) / np.sqrt(2.0)
    return y * (target_rms / rms)
