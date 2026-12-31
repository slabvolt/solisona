"""PEM-AFC (Prediction-Error-Method Adaptive Feedback Cancellation) with tonal freeze guard.

Estimates the receiver-to-microphone acoustic leakage path with an adaptive FIR
filter and subtracts the estimate before the WDRC.

Plain NLMS is biased when the desired signal is spectrally coloured or tonal
(voiced speech, sustained musical notes), causing entrainment and hollow
ringing. The prediction-error method fits a causal AR(p) (p = 2..4) whitening
pre-filter to the canceller error via Levinson-Durbin recursion with guaranteed
minimum-phase reflection-coefficient clamping, and filters both the error and
the reference through that inverse model before the NLMS update.

A tonal-entrainment freeze guard monitors narrowband periodicity (spectral
flatness + peak concentration) of the error buffer and freezes weight updates
on stationary pure tones / musical notes while allowing adaptation to run
during broadband speech or runaway feedback oscillation.

References:
- Spriet et al., "Adaptive feedback cancellation in hearing aids with linear
  prediction of the desired signal", IEEE Trans. Signal Processing, 2005.
- Solisona docs/clinical-dsp-pillars.md (Section 3: AFC & wind noise).
"""

from __future__ import annotations

import numpy as np


def _levinson_durbin_ar(x: np.ndarray, order: int, max_refl: float = 0.95) -> np.ndarray:
    """Fit a guaranteed-stable AR(order) predictor using Levinson-Durbin.

    Returns predictor coefficients a[0..order-1] such that
    x_hat[n] = sum_{k=1..order} a[k-1] * x[n-k]. Clamping every reflection
    coefficient |k_m| <= max_refl < 1 guarantees all poles of 1 / A(z)
    lie strictly inside the unit circle for any order.
    """
    if order <= 0:
        return np.zeros(0, dtype=float)
    n = len(x)
    if n <= order:
        return np.zeros(order, dtype=float)
    win = np.hanning(n)
    xw = x * win
    r0 = float(np.dot(xw, xw))
    if r0 < 1e-20:
        return np.zeros(order, dtype=float)
    r = np.empty(order + 1, dtype=float)
    r[0] = r0 * (1.0 + 1e-5)
    for lag in range(1, order + 1):
        r[lag] = float(np.dot(xw[lag:], xw[:-lag]))

    a = np.zeros(order, dtype=float)
    err = r[0]
    for m in range(1, order + 1):
        acc = r[m]
        for j in range(1, m):
            acc -= a[j - 1] * r[m - j]
        if err <= 1e-24:
            break
        k = float(np.clip(acc / err, -max_refl, max_refl))
        a_prev = a[: m - 1].copy()
        a[m - 1] = k
        for j in range(1, m):
            a[j - 1] = a_prev[j - 1] - k * a_prev[m - 1 - j]
        err *= max(1e-12, 1.0 - k * k)
    return a


try:  # numba is optional; cancel() is the reference implementation.
    from numba import njit as _njit
except Exception:  # pragma: no cover
    _njit = None


def _cancel_segment(d, u, start, stop, w, a, e_hist, h, err_buf, ints, floats,
                    p_floor, mu, leakage, wmax, alpha_p, tonal_guard, ar_window):
    """Process samples [start, stop), none of which recomputes the AR model."""
    L = len(w)
    P = len(a)
    out = np.empty(stop - start)
    uf = np.empty(L)
    for i in range(start, stop):
        for k in range(len(h) - 1, 0, -1):
            h[k] = h[k - 1]
        h[0] = u[i]
        dot = 0.0
        for k in range(L):
            dot += w[k] * h[k]
        e = d[i] - dot
        ef = e
        for k in range(P):
            ef -= a[k] * e_hist[k]
        for k in range(L):
            v = h[k]
            for j in range(P):
                v -= a[j] * h[j + 1 + k]
            uf[k] = v
        for k in range(P - 1, 0, -1):
            e_hist[k] = e_hist[k - 1]
        if P > 0:
            e_hist[0] = e
        err_buf[ints[0]] = e
        ints[0] = (ints[0] + 1) % len(err_buf)
        ints[1] += 1
        ints[2] += 1
        out[i - start] = e
        if ints[4] != 0 or (tonal_guard and ints[2] < ar_window):
            ints[3] += 1
            continue
        p_now = 0.0
        for k in range(L):
            p_now += uf[k] * uf[k]
        floats[0] = alpha_p * floats[0] + (1.0 - alpha_p) * (p_now / L)
        nrm = p_now + L * max(floats[0], p_floor)
        nw2 = 0.0
        for k in range(L):
            w[k] = (1.0 - leakage) * w[k] + mu * ef * uf[k] / nrm
            nw2 += w[k] * w[k]
        nw = np.sqrt(nw2)
        if nw > wmax:
            for k in range(L):
                w[k] *= wmax / nw
    return out


if _njit is not None:
    _cancel_segment = _njit(cache=False)(_cancel_segment)


class NFXLMSCanceller:
    """Sample-by-sample PEM-AFC feedback canceller with tonal freeze guard.

    cancel(d, u_now) returns d - w^T u and conditionally adapts w.
    u_now is the newest (bulk-delayed) receiver sample.
    """

    def __init__(
        self,
        fs: int = 48000,
        taps: int = 96,
        mu: float = 0.025,
        leakage: float = 1e-6,
        ar_order: int = 4,
        ar_block_ms: float = 2.0,
        ar_window_ms: float = 10.0,
        ar_block: int | None = None,
        ar_window: int | None = None,
        wmax: float = 2.0,
        tonal_guard: bool = True,
        tonal_flatness_threshold: float = 0.008,
        tonal_peak_ratio_threshold: float = 0.90,
        tonal_hold_blocks: int = 12,
        freeze_adaptation: bool = False,
    ) -> None:
        self.fs = int(fs)
        self.taps = int(taps)
        self.mu = float(mu)
        self.leakage = float(leakage)
        self.ar_order = int(ar_order)
        self.ar_block = int(ar_block) if ar_block is not None else max(16, int(round(ar_block_ms * 1e-3 * self.fs)))
        self.ar_window = int(ar_window) if ar_window is not None else max(64, int(round(ar_window_ms * 1e-3 * self.fs)))
        self.wmax = float(wmax)

        self.tonal_guard = bool(tonal_guard)
        self.tonal_flatness_threshold = float(tonal_flatness_threshold)
        self.tonal_peak_ratio_threshold = float(tonal_peak_ratio_threshold)
        self.tonal_hold_blocks = int(tonal_hold_blocks)
        self.freeze_adaptation = bool(freeze_adaptation)

        self._fft_n = 1 << int(np.ceil(np.log2(max(256, self.ar_window))))
        self._win = np.hanning(self.ar_window)
        freqs = np.fft.rfftfreq(self._fft_n, 1.0 / self.fs)
        self._tonal_mask = freqs >= 200.0
        self._alpha_p = float(np.exp(-1.0 / (0.020 * self.fs)))

        self.p_floor = 1e-8
        self.reset()

    def reset(self) -> None:
        self.w = np.zeros(self.taps, dtype=float)
        self.a = np.zeros(self.ar_order, dtype=float)
        self.e_hist = np.zeros(self.ar_order, dtype=float)
        self.u_hist = np.zeros(self.taps + self.ar_order, dtype=float)
        self.err_buf = np.zeros(self.ar_window, dtype=float)
        self.p_ref = 0.0
        self.count = 0
        self.pos = 0

        self.frozen = bool(self.freeze_adaptation)
        self._tonal_streak = 0
        self._hold_left = 0
        self._rms_fast = 0.0
        self._rms_slow = 0.0
        self.spectral_flatness = 1.0
        self.peak_ratio = 0.0
        self.frozen_samples = 0
        self.total_samples = 0

    def _update_ar_and_tonality(self) -> None:
        x = np.concatenate([self.err_buf[self.pos:], self.err_buf[:self.pos]])
        energy = float(np.dot(x, x))
        if energy < 1e-20:
            self.spectral_flatness = 1.0
            self.peak_ratio = 0.0
            return

        if self.ar_order > 0:
            a_new = _levinson_durbin_ar(x, self.ar_order, max_refl=0.95)
            self.a = 0.5 * self.a + 0.5 * a_new

        block_rms = float(np.sqrt(energy / len(x)))
        block_dt = self.ar_block / self.fs
        a_fast = float(np.exp(-block_dt / 0.015))
        a_slow = float(np.exp(-block_dt / 0.120))
        if self._rms_slow == 0.0:
            self._rms_fast = block_rms
            self._rms_slow = block_rms
        else:
            self._rms_fast = a_fast * self._rms_fast + (1.0 - a_fast) * block_rms
            self._rms_slow = a_slow * self._rms_slow + (1.0 - a_slow) * block_rms

        spec = np.abs(np.fft.rfft(x * self._win, n=self._fft_n)) ** 2
        p = spec[self._tonal_mask]
        p_sum = float(np.sum(p))
        if p_sum <= 1e-24:
            self.spectral_flatness = 1.0
            self.peak_ratio = 0.0
            return

        mean_p = p_sum / len(p)
        geo_p = float(np.exp(np.mean(np.log(p + 1e-30))))
        sf = geo_p / (mean_p + 1e-30)

        pk_idx = int(np.argmax(p))
        lo = max(0, pk_idx - 1)
        hi = min(len(p), pk_idx + 2)
        pr = float(np.sum(p[lo:hi]) / (p_sum + 1e-30))

        self.spectral_flatness = sf
        self.peak_ratio = pr

        if self.freeze_adaptation:
            self.frozen = True
            return

        if not self.tonal_guard:
            self.frozen = False
            return

        # Distinguish stationary external music tones from rapidly growing
        # closed-loop feedback howling: a growing oscillation overrides the
        # freeze so the canceller can converge and stop the howl.
        growing_howl = (self._rms_fast > 1.75 * max(self._rms_slow, 1e-7)) and (block_rms > 1e-4)
        is_tonal = (sf < self.tonal_flatness_threshold) and (pr > self.tonal_peak_ratio_threshold)

        if is_tonal and not growing_howl:
            self._tonal_streak += 1
            if self._tonal_streak >= 2:
                self._hold_left = self.tonal_hold_blocks
                self.frozen = True
        else:
            self._tonal_streak = 0
            if growing_howl:
                self._hold_left = 0
                self.frozen = False
            elif self._hold_left > 0:
                self._hold_left -= 1
                self.frozen = True
            else:
                self.frozen = False

    def cancel(self, d: float, u_now: float) -> float:
        L = self.taps
        h = self.u_hist
        h[1:] = h[:-1]
        h[0] = u_now
        ubuf = h[:L]
        e = d - float(self.w @ ubuf)

        if self.ar_order > 0:
            ef = e - float(self.a @ self.e_hist)
            uf = ubuf.copy()
            for k in range(self.ar_order):
                uf -= self.a[k] * h[k + 1:k + 1 + L]
            self.e_hist[1:] = self.e_hist[:-1]
            self.e_hist[0] = e
        else:
            ef = e
            uf = ubuf

        self.err_buf[self.pos] = e
        self.pos = (self.pos + 1) % self.ar_window
        self.count += 1
        if self.count >= self.ar_block:
            self.count = 0
            self._update_ar_and_tonality()

        self.total_samples += 1
        if self.freeze_adaptation or self.frozen or (self.tonal_guard and self.total_samples < self.ar_window):
            self.frozen_samples += 1
            return e

        p_now = float(uf @ uf)
        self.p_ref = self._alpha_p * self.p_ref + (1.0 - self._alpha_p) * (p_now / L)
        nrm = p_now + L * max(self.p_ref, self.p_floor)
        self.w = (1.0 - self.leakage) * self.w + self.mu * ef * uf / nrm
        nw = float(np.sqrt(self.w @ self.w))
        if nw > self.wmax:
            self.w *= self.wmax / nw
        return e

    def cancel_block(self, d: np.ndarray, u: np.ndarray) -> np.ndarray:
        """Process a block whose reference samples are already known."""
        d = np.ascontiguousarray(d, dtype=float)
        u = np.ascontiguousarray(u, dtype=float)
        if _njit is None:
            return np.array([self.cancel(float(d[i]), float(u[i])) for i in range(len(d))], dtype=float)
        out = np.empty(len(d), dtype=float)
        ints = np.array([self.pos, self.count, self.total_samples, self.frozen_samples, 0], dtype=np.int64)
        floats = np.array([self.p_ref], dtype=float)
        i = 0
        n = len(d)
        while i < n:
            before_update = self.ar_block - self.count - 1
            if before_update <= 0:
                out[i] = self.cancel(float(d[i]), float(u[i]))
                ints[:] = (self.pos, self.count, self.total_samples, self.frozen_samples, 0)
                floats[0] = self.p_ref
                i += 1
                continue
            stop = min(n, i + before_update)
            ints[4] = 1 if (self.freeze_adaptation or self.frozen) else 0
            out[i:stop] = _cancel_segment(
                d, u, i, stop, self.w, self.a, self.e_hist, self.u_hist, self.err_buf,
                ints, floats, self.p_floor, self.mu, self.leakage, self.wmax,
                self._alpha_p, self.tonal_guard, self.ar_window,
            )
            self.pos, self.count = int(ints[0]), int(ints[1])
            self.total_samples, self.frozen_samples = int(ints[2]), int(ints[3])
            self.p_ref = float(floats[0])
            i = stop
        return out

    @property
    def estimated_path(self) -> np.ndarray:
        return self.w.copy()

    @property
    def ar_coeffs(self) -> np.ndarray:
        return self.a.copy()

    @property
    def frozen_fraction(self) -> float:
        return self.frozen_samples / max(1, self.total_samples)


# Explicit alias for the four-pillar PEM-AFC specification.
PEMAFCCanceller = NFXLMSCanceller
