"""Causal adaptive-notch feedback suppressor (research stub).

Acoustic feedback howl is a narrow, sustained tone. This block watches for
that condition and places a narrow notch on the tone. It is a simplified
stand-in for the adaptive feedback canceller in docs/architecture.md, which
estimates the receiver-to-microphone leakage path and subtracts it. A notch
also removes that frequency from the wanted sound, so it is only engaged
while a howl is detected and is released afterwards.

How it works:

1. Every few milliseconds, a causal history of the input is windowed and
   transformed. A howl is declared when one narrow peak above 1.5 kHz holds
   most of the energy between 300 Hz and 10 kHz. Voiced speech spreads its
   energy over harmonics, so it does not trip the detector.
2. A second-order notch is tuned to that peak.
3. The notch depth ramps in over a few milliseconds and ramps out when the
   howl stops.

The audio path has no block delay: every sample is filtered as it arrives.
"""

from __future__ import annotations

import numpy as np


class FeedbackSuppressor:
    def __init__(self, fs: int = 48000, enabled: bool = True,
                 max_notch_db: float = 30.0, hop_ms: float = 4.0,
                 history_ms: float = 42.0, share_threshold: float = 0.70,
                 fmin: float = 1500.0, min_level_dbfs: float = -55.0) -> None:
        self.fs = fs
        self.enabled = enabled
        self.max_depth = 1.0 - 10 ** (-max_notch_db / 20.0)
        self.hop = max(1, int(round(hop_ms * 1e-3 * fs)))
        self.hist = int(round(history_ms * 1e-3 * fs))
        self.share_threshold = share_threshold
        self.fmin = fmin
        self.min_level = 10 ** (min_level_dbfs / 20.0)
        self.reset()

    def reset(self) -> None:
        self.buf = np.zeros(self.hist)
        self.pos = 0
        self.count = 0
        self.depth = 0.0
        self.target_depth = 0.0
        self.freq = 3000.0
        self.z1 = 0.0
        self.z2 = 0.0
        self.howl_active = False
        self.detected_freqs: list[float] = []
        self.hang = 0
        self.hang_hops = int(round(0.150 / (self.hop / self.fs)))
        self.a_up = float(np.exp(-1.0 / (0.003 * self.fs)))
        self.a_dn = float(np.exp(-1.0 / (0.040 * self.fs)))

    def _miss(self) -> None:
        # Hold the notch through short drop-outs caused by syllables.
        if self.hang > 0:
            self.hang -= 1
            self.target_depth = self.max_depth
            self.howl_active = True
            return
        self.target_depth = 0.0
        self.howl_active = False

    def _detect(self) -> None:
        x = np.concatenate([self.buf[self.pos:], self.buf[:self.pos]])
        x = x - np.mean(x)
        rms = float(np.sqrt(np.mean(x * x)))
        if rms < self.min_level:
            self._miss()
            return
        spec = np.abs(np.fft.rfft(x * np.hanning(len(x)), n=8192)) ** 2
        freqs = np.fft.rfftfreq(8192, 1.0 / self.fs)
        sel = (freqs > 300.0) & (freqs < 10000.0)
        p = spec[sel]
        f = freqs[sel]
        if p.sum() <= 0:
            self._miss()
            return
        k = int(np.argmax(p))
        share = float(p[max(0, k - 4):k + 5].sum() / p.sum())
        if share >= self.share_threshold and f[k] >= self.fmin:
            self.freq = float(f[k])
            self.target_depth = self.max_depth
            self.howl_active = True
            self.detected_freqs.append(self.freq)
            self.hang = self.hang_hops
        else:
            self._miss()

    def process(self, x: np.ndarray) -> np.ndarray:
        x = np.asarray(x, dtype=float)
        if not self.enabled:
            return x.copy()
        y = np.empty_like(x)
        r = 0.94
        for n in range(len(x)):
            xn = x[n]
            self.buf[self.pos] = xn
            self.pos = (self.pos + 1) % self.hist
            self.count += 1
            if self.count >= self.hop:
                self.count = 0
                self._detect()

            a = self.a_up if self.target_depth > self.depth else self.a_dn
            self.depth = a * self.depth + (1 - a) * self.target_depth

            c = -2.0 * np.cos(2 * np.pi * self.freq / self.fs)
            yn = xn + self.z1
            self.z1 = c * xn - r * c * yn + self.z2
            self.z2 = xn - (r * r) * yn
            y[n] = (1.0 - self.depth) * xn + self.depth * yn
        return y

    @property
    def latency_samples(self) -> int:
        return 0
