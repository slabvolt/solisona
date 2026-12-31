"""Dual-microphone <1 kHz magnitude-squared coherence wind-noise detector.

Physical basis
--------------
For an 11-12 mm BTE front/rear microphone spacing, acoustic far-field speech and
ambient sound below 1 kHz have wavelengths >= 0.34 m (d/lambda <= 0.035), so
front and rear pressures are strongly coherent (gamma^2 ~ 0.85-1.0). Turbulent
wind across the ports produces spatially uncorrelated low-frequency pressure
fluctuations (gamma^2 < 0.35).

When wind is detected, differential beamforming amplifies uncorrelated port
noise (+6 dB/octave low-frequency boost). This block smoothly crossfades from
the beamformed signal to the quieter omnidirectional microphone and engages a
gentle 2nd-order high-pass roll-off (200-300 Hz), with hysteresis and per-sample
attack/release smoothing to prevent false triggers on speech in quiet.

Reference: Solisona docs/clinical-dsp-pillars.md (Section 3: Wind-noise detection).
"""

from __future__ import annotations

import numpy as np
from scipy import signal

from .mpo import RECEIVER_FULL_SCALE_SPL


class WindNoiseDetector:
    """Front-rear <1 kHz coherence wind detector and smooth omni fallback."""

    def __init__(
        self,
        fs: int = 48000,
        coherence_threshold: float = 0.35,
        coherence_release: float = 0.48,
        min_freq_hz: float = 100.0,
        max_freq_hz: float = 1000.0,
        wind_hpf_hz: float = 250.0,
        psd_tau_ms: float = 40.0,
        attack_ms: float = 30.0,
        release_ms: float = 250.0,
        level_gate_db_spl: float = 38.0,
        full_scale_spl: float = RECEIVER_FULL_SCALE_SPL,
    ) -> None:
        self.fs = int(fs)
        self.coherence_threshold = float(coherence_threshold)
        self.coherence_release = float(coherence_release)
        self.min_freq_hz = float(min_freq_hz)
        self.max_freq_hz = float(max_freq_hz)
        self.wind_hpf_hz = float(wind_hpf_hz)
        self.psd_tau_ms = float(psd_tau_ms)
        self.attack_ms = float(attack_ms)
        self.release_ms = float(release_ms)
        self.level_gate_db_spl = float(level_gate_db_spl)
        self.full_scale_spl = float(full_scale_spl)

        raw_frame = max(64, int(round(0.005333 * self.fs)))
        self.frame = 1 << int(np.round(np.log2(raw_frame)))
        self.hop = self.frame // 2
        self.fft_n = self.frame * 2
        self._win = np.hanning(self.frame)

        freqs = np.fft.rfftfreq(self.fft_n, 1.0 / self.fs)
        self._band_mask = (freqs >= self.min_freq_hz) & (freqs <= self.max_freq_hz)
        if not np.any(self._band_mask):
            self._band_mask[1] = True

        self._hpf_sos = signal.butter(2, self.wind_hpf_hz, btype="highpass", fs=self.fs, output="sos")
        self._lf_sos = signal.butter(2, self.max_freq_hz, btype="lowpass", fs=self.fs, output="sos")

        self.last_coherence: np.ndarray = np.array([], dtype=float)
        self.last_wind_blend: np.ndarray = np.array([], dtype=float)
        self.last_wind_state: np.ndarray = np.array([], dtype=bool)
        self.wind_active_fraction: float = 0.0
        self.mean_coherence: float = 1.0

    def estimate_coherence(self, front: np.ndarray, rear: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        """Compute per-frame <1 kHz magnitude-squared coherence and LF level (dB SPL)."""
        f = np.asarray(front, dtype=float)
        r = np.asarray(rear, dtype=float)
        n = min(len(f), len(r))
        if n < self.frame:
            return np.array([1.0]), np.array([0.0])

        n_frames = 1 + (n - self.frame) // self.hop
        n_bins = int(np.sum(self._band_mask))
        p_ff = np.zeros(n_bins, dtype=float)
        p_rr = np.zeros(n_bins, dtype=float)
        p_fr = np.zeros(n_bins, dtype=complex)

        alpha = float(np.exp(-self.hop / (self.psd_tau_ms * 1e-3 * self.fs)))
        gamma2 = np.ones(n_frames, dtype=float)
        lf_db = np.zeros(n_frames, dtype=float)

        for k in range(n_frames):
            s = k * self.hop
            fw = f[s:s + self.frame] * self._win
            rw = r[s:s + self.frame] * self._win
            F = np.fft.rfft(fw, n=self.fft_n)[self._band_mask]
            R = np.fft.rfft(rw, n=self.fft_n)[self._band_mask]

            if k == 0:
                p_ff = np.abs(F) ** 2
                p_rr = np.abs(R) ** 2
                p_fr = F * np.conj(R)
            else:
                p_ff = alpha * p_ff + (1.0 - alpha) * (np.abs(F) ** 2)
                p_rr = alpha * p_rr + (1.0 - alpha) * (np.abs(R) ** 2)
                p_fr = alpha * p_fr + (1.0 - alpha) * (F * np.conj(R))

            weights = p_ff + p_rr
            w_sum = float(np.sum(weights))
            if w_sum > 1e-24:
                coh_bins = (np.abs(p_fr) ** 2) / (p_ff * p_rr + 1e-30)
                coh_bins = np.clip(coh_bins, 0.0, 1.0)
                gamma2[k] = float(np.sum(coh_bins * weights) / w_sum)
            else:
                gamma2[k] = 1.0

            rms = float(np.sqrt(0.5 * (np.mean(f[s:s + self.frame] ** 2) + np.mean(r[s:s + self.frame] ** 2))))
            lf_db[k] = 20.0 * np.log10(max(rms * np.sqrt(2.0), 1e-12)) + self.full_scale_spl

        return gamma2, lf_db

    def _align_delay(self, x: np.ndarray, delay_samples: int) -> np.ndarray:
        if delay_samples <= 0:
            return x.copy()
        if delay_samples >= len(x):
            return np.zeros_like(x)
        out = np.zeros_like(x)
        out[delay_samples:] = x[:-delay_samples]
        return out

    def process(
        self,
        front: np.ndarray,
        rear: np.ndarray | None,
        beamed: np.ndarray,
        beam_latency_samples: float = 0.0,
    ) -> np.ndarray:
        """Crossfade from beamed to quieter omni + LF roll-off during wind."""
        beamed = np.asarray(beamed, dtype=float)
        if rear is None:
            self.last_coherence = np.array([1.0])
            self.last_wind_blend = np.zeros_like(beamed)
            self.last_wind_state = np.zeros(1, dtype=bool)
            self.wind_active_fraction = 0.0
            self.mean_coherence = 1.0
            return beamed

        f = np.asarray(front, dtype=float)
        r = np.asarray(rear, dtype=float)
        n = len(beamed)
        gamma2, lf_db = self.estimate_coherence(f, r)

        states = np.zeros(len(gamma2), dtype=bool)
        wind_on = False
        low_streak = 0
        for k in range(len(gamma2)):
            active_level = lf_db[k] >= self.level_gate_db_spl
            if not wind_on:
                if active_level and gamma2[k] < self.coherence_threshold:
                    low_streak += 1
                    if low_streak >= 2:
                        wind_on = True
                else:
                    low_streak = 0
            else:
                if (not active_level) or (gamma2[k] > self.coherence_release):
                    wind_on = False
                    low_streak = 0
            states[k] = wind_on

        target = np.zeros(n, dtype=float)
        for k, st in enumerate(states):
            s = k * self.hop
            e = min(n, s + self.hop)
            if st:
                target[s:e] = 1.0
        if len(states) and states[-1]:
            target[len(states) * self.hop:] = 1.0

        a_att = float(np.exp(-1.0 / (self.attack_ms * 1e-3 * self.fs)))
        a_rel = float(np.exp(-1.0 / (self.release_ms * 1e-3 * self.fs)))
        blend = np.empty(n, dtype=float)
        b = 0.0
        for i in range(n):
            t = target[i]
            a = a_att if t > b else a_rel
            b = a * b + (1.0 - a) * t
            blend[i] = b

        d_int = max(0, int(round(beam_latency_samples)))
        f_al = self._align_delay(f, d_int)
        r_al = self._align_delay(r, d_int)

        f_lf = signal.sosfilt(self._lf_sos, f_al) ** 2
        r_lf = signal.sosfilt(self._lf_sos, r_al) ** 2
        a_env = float(np.exp(-1.0 / (0.050 * self.fs)))
        b_env = [1.0 - a_env]
        a_env_arr = [1.0, -a_env]
        pf = signal.lfilter(b_env, a_env_arr, f_lf)
        pr = signal.lfilter(b_env, a_env_arr, r_lf)
        rear_weight = np.clip(pf / (pf + pr + 1e-18), 0.0, 1.0)
        rear_sel = 0.5 * (1.0 + np.tanh(4.0 * (rear_weight - 0.5)))
        omni_quiet = (1.0 - rear_sel) * f_al + rear_sel * r_al

        omni_hpf = signal.sosfilt(self._hpf_sos, omni_quiet)
        out = (1.0 - blend) * beamed + blend * omni_hpf

        self.last_coherence = gamma2
        self.last_wind_blend = blend
        self.last_wind_state = states
        self.wind_active_fraction = float(np.mean(blend > 0.5))
        self.mean_coherence = float(np.mean(gamma2))
        return out
