"""NFXLMS (prediction-error) adaptive feedback cancellation.

The existing :class:`~solisona_dsp.feedback.FeedbackSuppressor` notches a
detected howl. This module instead estimates the receiver-to-microphone
leakage path with an adaptive FIR and subtracts the estimate from the signal
before the WDRC, which is the canceller planned in docs/architecture.md.

Plain LMS is biased when the wanted sound is correlated with the receiver
signal, as voiced speech and tones are. The prediction-error method fits a
low-order AR model to the canceller error and filters both the error and the
reference through that inverse model before the NLMS update, so the update is
driven by the less predictable part of the signals. A short decorrelation
delay (0.5 ms) in the forward path ahead of the receiver further separates the
incoming sound from the feedback.

See Spriet et al., "Adaptive feedback cancellation in hearing aids with linear
prediction of the desired signal", IEEE Trans. Signal Processing, 2005.
"""

from __future__ import annotations

import numpy as np


class NFXLMSCanceller:
    """Sample-by-sample prediction-error feedback canceller.

    ``cancel(d, u_now)`` returns ``d - w^T u`` and adapts ``w``. ``u_now`` is
    the newest receiver sample. The decorrelation delay is applied by the
    caller (see ``solisona_dsp.scenes.simulate_feedback_loop``).
    """

    def __init__(self, fs: int = 48000, taps: int = 64, mu: float = 0.02,
                 leakage: float = 1e-6, ar_order: int = 2,
                 ar_block: int = 96, ar_window: int = 480,
                 wmax: float = 2.0) -> None:
        self.wmax = float(wmax)
        self.p_ref = 0.0
        self.p_floor = 1e-8
        self.fs = fs
        self.taps = int(taps)
        self.mu = float(mu)
        self.leakage = float(leakage)
        self.ar_order = int(ar_order)
        self.ar_block = int(ar_block)
        self.ar_window = int(ar_window)
        self.w = np.zeros(self.taps)
        self.a = np.zeros(self.ar_order)
        self.e_hist = np.zeros(self.ar_order)
        self.u_hist = np.zeros(self.taps + self.ar_order)
        self.err_buf = np.zeros(self.ar_window)
        self.count = 0
        self.pos = 0

    def _update_ar(self) -> None:
        x = np.concatenate([self.err_buf[self.pos:], self.err_buf[:self.pos]])
        p = self.ar_order
        if float(np.dot(x, x)) < 1e-20:
            return
        X = np.lib.stride_tricks.sliding_window_view(x, p)[:-1, ::-1]
        y = x[p:]
        R = X.T @ X
        R = R + (1e-6 * np.trace(R) / p + 1e-18) * np.eye(p)
        try:
            a = np.linalg.solve(R, X.T @ y)
        except np.linalg.LinAlgError:
            return
        if p == 2:
            a[1] = float(np.clip(a[1], -0.98, 0.98))
            lim = 0.98 + a[1]
            a[0] = float(np.clip(a[0], -lim, lim))
        else:
            a = np.clip(a, -0.98, 0.98)
        self.a = 0.5 * self.a + 0.5 * a

    def cancel(self, d: float, u_now: float) -> float:
        L = self.taps
        h = self.u_hist
        h[1:] = h[:-1]
        h[0] = u_now
        ubuf = h[:L]
        e = d - float(self.w @ ubuf)

        ef = e - float(self.a @ self.e_hist)
        uf = ubuf.copy()
        for k in range(self.ar_order):
            uf -= self.a[k] * h[k + 1:k + 1 + L]

        if self.ar_order:
            self.e_hist[1:] = self.e_hist[:-1]
            self.e_hist[0] = e
        self.err_buf[self.pos] = e
        self.pos = (self.pos + 1) % self.ar_window
        self.count += 1
        if self.count >= self.ar_block:
            self.count = 0
            self._update_ar()

        # Regularise with the running reference power so a silent start or a
        # quiet passage cannot produce a huge step, and limit the coefficient norm.
        p_now = float(uf @ uf)
        self.p_ref = 0.999 * self.p_ref + 0.001 * p_now / L
        nrm = p_now + L * max(self.p_ref, self.p_floor)
        self.w = (1.0 - self.leakage) * self.w + self.mu * ef * uf / nrm
        nw = float(np.sqrt(self.w @ self.w))
        if nw > self.wmax:
            self.w *= self.wmax / nw
        return e

    @property
    def estimated_path(self) -> np.ndarray:
        return self.w.copy()
