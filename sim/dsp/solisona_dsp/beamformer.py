"""Dual-microphone end-fire beamformer for Solisona's 11 mm mic spacing.

Geometry: the front microphone faces the listener's front, the rear microphone
sits 11 mm behind it (the Stage 2 design uses 10 to 12 mm ports).

Modes
-----
``omni``
    Front microphone only, the same as an omnidirectional hearing-aid mic.
``cardioid``
    Delay-and-subtract, as in docs/architecture.md and the Teensy bench sketch:
    the rear microphone is delayed by the acoustic travel time between the
    microphones, tau = d / c = 11 mm / 343 m/s = 32.1 us (1.54 samples at
    48 kHz), and subtracted from the front microphone.

    Sound from behind reaches the rear mic first and the front mic tau later,
    so the delayed rear mic matches the front mic and the difference cancels.
    Sound from the front reaches the front mic first, so the two are 2*tau
    apart after the delay and the difference is a first-order high-pass.

The delay is a 3rd-order Lagrange fractional-delay FIR, because one sample at
48 kHz is 20.8 us and the Teensy sketch notes that whole-sample rounding is
too coarse.

``adaptive_gsc``
    Generalised sidelobe canceller. The upper branch is the fixed frontal
    cardioid above. The lower (blocking) branch delays the front microphone by
    tau and subtracts it from the rear microphone, ``rear(n) - front(n - tau)``.
    For sound from 0 deg the rear microphone is the front microphone delayed by
    tau, so this branch has a deep null on frontal speech and passes sound from
    the side and rear. (Delaying the rear microphone instead, as in the
    cardioid, would null the rear, not the front.) A short adaptive FIR
    (block NLMS, leakage, norm constraint) filters the blocking signal and
    subtracts it from the upper branch. Adaptation is frozen while the blocking
    branch carries little energy compared with the upper branch, i.e. when
    frontal speech dominates, so the target is not cancelled.

The difference rolls off toward low frequencies (about 6 dB/octave). A
minimum-phase compensation filter restores the frontal response toward flat,
limited to +24 dB of boost so microphone noise is not blown up. Compensation
scales front and rear equally, so it does not change the front/rear ratio.
"""

from __future__ import annotations

import numpy as np
from scipy import signal

MIC_SPACING_M = 0.011
SPEED_OF_SOUND = 343.0
MODES = ("omni", "cardioid", "adaptive_gsc")


def lagrange_fractional_delay(delay_samples: float, order: int = 3) -> np.ndarray:
    """FIR coefficients of an ``order``-order Lagrange fractional delay."""
    n = np.arange(order + 1, dtype=float)
    h = np.ones(order + 1)
    for i in range(order + 1):
        for k in range(order + 1):
            if k != i:
                h[i] *= (delay_samples - k) / (i - k)
    return h


def acoustic_delay_samples(spacing_m: float = MIC_SPACING_M, fs: int = 48000,
                           c: float = SPEED_OF_SOUND) -> float:
    return spacing_m / c * fs


class Beamformer:
    def __init__(self, mode: str = "cardioid", fs: int = 48000,
                 spacing_m: float = MIC_SPACING_M, compensate: bool = True,
                 max_boost_db: float = 24.0) -> None:
        if mode not in MODES:
            raise ValueError(f"mode must be one of {MODES}")
        self.mode = mode
        self.fs = fs
        self.spacing_m = spacing_m
        self.compensate = compensate
        self.max_boost_db = max_boost_db
        self.delay_samples = acoustic_delay_samples(spacing_m, fs)
        self.delay_fir = lagrange_fractional_delay(self.delay_samples)
        self.comp_fir = self._design_compensation() if compensate else np.array([1.0])

    # -- responses ---------------------------------------------------------
    def _delay_response(self, freqs: np.ndarray) -> np.ndarray:
        w = 2 * np.pi * freqs / self.fs
        n = np.arange(len(self.delay_fir))
        return np.exp(-1j * w[:, None] * n[None, :]) @ self.delay_fir

    def response(self, freqs: np.ndarray, angle_deg: float) -> np.ndarray:
        """Complex free-field response for a plane wave from ``angle_deg``.

        0 deg is straight ahead, 180 deg is straight behind.
        """
        freqs = np.asarray(freqs, dtype=float)
        if self.mode == "omni":
            return np.ones_like(freqs, dtype=complex)
        tau = self.delay_samples
        w = 2 * np.pi * freqs / self.fs
        # Rear mic signal relative to front mic: delayed by tau*cos(theta).
        rear = np.exp(-1j * w * tau * np.cos(np.deg2rad(angle_deg)))
        h = 1.0 - rear * self._delay_response(freqs)
        if self.compensate:
            h = h * self._fir_response(self.comp_fir, freqs)
        return h

    def _fir_response(self, h: np.ndarray, freqs: np.ndarray) -> np.ndarray:
        w = 2 * np.pi * np.asarray(freqs) / self.fs
        n = np.arange(len(h))
        return np.exp(-1j * w[:, None] * n[None, :]) @ h

    def front_to_rear_db(self, freqs: np.ndarray) -> np.ndarray:
        """How many dB louder a front source is than the same source behind."""
        f = np.abs(self.response(freqs, 0.0))
        r = np.abs(self.response(freqs, 180.0))
        return 20 * np.log10(np.maximum(f, 1e-12) / np.maximum(r, 1e-12))

    def _design_compensation(self, n_fft: int = 2048) -> np.ndarray:
        freqs = np.fft.rfftfreq(n_fft, 1 / self.fs)
        saved_mode, saved_comp = self.mode, self.compensate
        self.mode, self.compensate = "cardioid", False
        mag = np.abs(self.response(freqs, 0.0))
        self.mode, self.compensate = saved_mode, saved_comp
        target = 1.0 / np.maximum(mag, 10 ** (-self.max_boost_db / 20))
        # Do not boost below the 100 Hz high-pass corner more than at the corner.
        target[freqs < 100.0] = target[np.argmin(np.abs(freqs - 100.0))]
        # Smooth in log frequency to avoid a sharp corner at the boost limit.
        logf = np.log(np.maximum(freqs, 20.0))
        kernel = np.exp(-0.5 * (np.linspace(-3, 3, 31)) ** 2)
        kernel /= kernel.sum()
        smooth = np.convolve(np.pad(target, 15, mode="edge"), kernel, mode="valid")
        # Linear-phase FIR, then convert to minimum phase for low latency.
        lin = signal.firwin2(255, freqs / (self.fs / 2), smooth ** 2)  # minimum_phase returns sqrt magnitude
        mp = signal.minimum_phase(lin, method="homomorphic", n_fft=4096)
        return mp

    # -- processing --------------------------------------------------------
    def process(self, front: np.ndarray, rear: np.ndarray | None = None) -> np.ndarray:
        front = np.asarray(front, dtype=float)
        if self.mode == "omni" or rear is None:
            return front.copy()
        if self.mode == "adaptive_gsc":
            gsc = AdaptiveGSC(fs=self.fs, spacing_m=self.spacing_m, compensate=self.compensate)
            self.gsc = gsc
            return gsc.process(front, rear)
        rear = np.asarray(rear, dtype=float)
        delayed_rear = signal.lfilter(self.delay_fir, [1.0], rear)
        y = front - delayed_rear
        if self.compensate:
            y = signal.lfilter(self.comp_fir, [1.0], y)
        return y

    def latency_samples(self) -> float:
        """Approximate delay of the beamformer for frontal sound, in samples."""
        if self.mode == "omni":
            return 0.0
        # The difference front - rear(t - tau) has a group delay near tau for the
        # frontal high-pass shape at low frequency, plus compensation delay.
        comp = 0.0
        if self.compensate:
            h = self.comp_fir
            w, gd = signal.group_delay((h, [1.0]), w=[1000 * 2 * np.pi / self.fs], fs=2 * np.pi)
            comp = float(gd[0])
        return float(self.delay_samples + comp)


class AdaptiveGSC:
    """Adaptive generalised sidelobe canceller on the 11 mm end-fire pair.

    Upper branch: fixed cardioid (frontal target preserved, rear nulled).
    Blocking branch: rear - front delayed by tau (frontal target nulled).
    Canceller: ``taps``-tap FIR adapted with block NLMS.
    """

    def __init__(self, fs: int = 48000, spacing_m: float = MIC_SPACING_M,
                 compensate: bool = True, taps: int = 20, block: int = 32,
                 mu: float = 0.35, leakage: float = 2e-4, wmax: float = 1.5,
                 freeze_ratio_db: float = -3.0) -> None:
        self.fs = fs
        self.fixed = Beamformer("cardioid", fs=fs, spacing_m=spacing_m, compensate=False)
        self.comp = Beamformer("cardioid", fs=fs, spacing_m=spacing_m, compensate=compensate)
        self.compensate = compensate
        self.taps = int(taps)
        self.block = int(block)
        self.mu = float(mu)
        self.leakage = float(leakage)
        self.wmax = float(wmax)
        self.freeze_ratio = 10 ** (freeze_ratio_db / 10.0)
        self.weights = np.zeros(self.taps)
        self.frozen_fraction = 0.0

    def branches(self, front: np.ndarray, rear: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        front = np.asarray(front, dtype=float)
        rear = np.asarray(rear, dtype=float)
        d = self.fixed.process(front, rear)
        delayed_front = signal.lfilter(self.fixed.delay_fir, [1.0], front)
        u = rear - delayed_front
        return d, u

    def process(self, front: np.ndarray, rear: np.ndarray) -> np.ndarray:
        d, u = self.branches(front, rear)
        n = len(d)
        L, B = self.taps, self.block
        # Reference history: column k of U is u(n - k).
        up = np.concatenate([np.zeros(L - 1), u])
        U = np.lib.stride_tricks.sliding_window_view(up, L)[:, ::-1]
        w = np.zeros(L)
        y = np.empty(n)
        self.block_weights = np.zeros((int(np.ceil(n / B)), L))
        frozen = 0
        blocks = 0
        eps = 1e-12
        for s in range(0, n, B):
            e = slice(s, min(n, s + B))
            Ub = U[e]
            eb = d[e] - Ub @ w
            y[e] = eb
            self.block_weights[blocks] = w
            blocks += 1
            pu = float(np.mean(u[e] ** 2))
            pd = float(np.mean(d[e] ** 2))
            if pu < self.freeze_ratio * pd:
                frozen += 1
                w = (1.0 - self.leakage) * w
                continue
            norm = float(np.sum(Ub * Ub)) / max(1, len(eb)) + eps + 1e-9
            grad = Ub.T @ eb / max(1, len(eb))
            w = (1.0 - self.leakage) * w + self.mu * grad / norm
            nw = float(np.sqrt(w @ w))
            if nw > self.wmax:
                w *= self.wmax / nw
        self.weights = w
        self.frozen_fraction = frozen / max(1, blocks)
        if self.compensate:
            y = signal.lfilter(self.comp.comp_fir, [1.0], y)
        return y

    def latency_samples(self) -> float:
        return self.comp.latency_samples()

    def apply_block_weights(self, front: np.ndarray, rear: np.ndarray) -> np.ndarray:
        """Filter another signal pair with the weights learned by the last ``process``.

        Used to separate the target and interferer parts of an output for
        measurement. The weights are the ones used for each block.
        """
        d, u = self.branches(front, rear)
        n = len(d)
        L, B = self.taps, self.block
        up = np.concatenate([np.zeros(L - 1), u])
        U = np.lib.stride_tricks.sliding_window_view(up, L)[:, ::-1]
        y = np.empty(n)
        for k, s in enumerate(range(0, n, B)):
            e = slice(s, min(n, s + B))
            y[e] = d[e] - U[e] @ self.block_weights[k]
        if self.compensate:
            y = signal.lfilter(self.comp.comp_fir, [1.0], y)
        return y
