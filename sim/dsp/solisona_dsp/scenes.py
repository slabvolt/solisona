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
