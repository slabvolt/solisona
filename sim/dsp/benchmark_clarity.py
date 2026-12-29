#!/usr/bin/env python3
"""Clarity HASPI v2 / HAAQI benchmark: fixed cardioid + notch vs adaptive GSC + NFXLMS.

Run with a Python that has pyclarity installed, for example:

    /workspace/solisona-clarity-venv/bin/python benchmark_clarity.py

Writes output/clarity_benchmark.json, output/solisona-clarity-benchmark.png,
output/demo_restaurant_baseline.wav and output/demo_restaurant_upgraded.wav.
"""

from __future__ import annotations

import json
import sys
import time
from pathlib import Path

import numpy as np
from scipy import signal

sys.path.insert(0, str(Path(__file__).resolve().parent))

from solisona_dsp.audiogram import PRESETS, fit_audiogram  # noqa: E402
from solisona_dsp.beamformer import AdaptiveGSC, Beamformer  # noqa: E402
from solisona_dsp.mpo import spl_to_peak  # noqa: E402
from solisona_dsp.pipeline import PipelineConfig, SolisonaDSP, highpass_sos  # noqa: E402
from solisona_dsp.scenes import (_pink, _speech_like, fractional_delay,  # noqa: E402
                                 mic_pair, simulate_feedback_loop, write_wav)

FS = 48000
OUT = Path(__file__).resolve().parent / "output"
SECONDS = 4.0


def rms(x: np.ndarray) -> float:
    return float(np.sqrt(np.mean(np.asarray(x) ** 2)))


def db_ratio(a: np.ndarray, b: np.ndarray) -> float:
    return 10 * np.log10((np.mean(np.asarray(a) ** 2) + 1e-30) / (np.mean(np.asarray(b) ** 2) + 1e-30))


def babble(n: int, rng: np.random.Generator) -> np.ndarray:
    """Restaurant-like babble: several modulated speech-like voices plus pink noise."""
    y = np.zeros(n)
    for k in range(4):
        v = _speech_like(n, FS, rng)
        y += np.roll(v, int(rng.integers(0, n))) * (0.6 + 0.4 * rng.random())
    y += 0.5 * _pink(n, rng)
    return y / (rms(y) + 1e-12)


def moving_pair(src: np.ndarray, angles: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Rear mic for a source whose angle changes: time-varying fractional delay."""
    from solisona_dsp.beamformer import acoustic_delay_samples
    tau = acoustic_delay_samples(fs=FS)
    rel = tau * np.cos(np.deg2rad(angles))
    idx = np.arange(len(src)) - rel
    rear = np.interp(idx, np.arange(len(src)), src, left=0.0, right=0.0)
    return src.copy(), rear


def run_chain(front: np.ndarray, rear: np.ndarray, preset: str, beam: str, fb: str) -> np.ndarray:
    dsp = SolisonaDSP(PipelineConfig(audiogram=PRESETS[preset], beamformer_mode=beam,
                                     feedback_mode=fb))
    return dsp.left.process(front, rear)["output"]


def beam_components(front_t, rear_t, front_n, rear_n, mode: str):
    """Beamformer outputs of the target and interferer parts separately."""
    hp = highpass_sos(FS)
    ft, rt, fn, rn = (signal.sosfilt(hp, z) for z in (front_t, rear_t, front_n, rear_n))
    if mode == "adaptive_gsc":
        g = AdaptiveGSC(fs=FS)
        g.process(ft + fn, rt + rn)
        return g.apply_block_weights(ft, rt), g.apply_block_weights(fn, rn)
    b = Beamformer(mode, fs=FS)
    return b.process(ft, rt), b.process(fn, rn)


# -- Clarity scoring ---------------------------------------------------------
def clarity_audiogram(preset: str):
    from clarity.utils.audiogram import Audiogram
    ag = PRESETS[preset]
    freqs = np.array([250, 500, 1000, 2000, 4000, 6000], dtype=float)
    levels = np.interp(freqs, np.asarray(ag.frequencies if hasattr(ag, "frequencies") else
                                         [250, 500, 1000, 2000, 3000, 4000, 6000, 8000], float),
                       np.asarray(ag.left, float))
    return Audiogram(levels=levels, frequencies=freqs)


def score(ref: np.ndarray, proc: np.ndarray, aud) -> dict[str, float]:
    from clarity.evaluator.haaqi.haaqi import compute_haaqi
    from clarity.evaluator.haspi.haspi import haspi_v2
    r24 = signal.resample_poly(ref, 1, 2)
    p24 = signal.resample_poly(proc, 1, 2)
    # Digital peak 1.0 = 118 dB SPL, so an RMS of 1.0 is 118 dB SPL.
    haspi, _ = haspi_v2(r24, 24000, p24, 24000, aud, level1=118.0)
    haaqi = compute_haaqi(p24, r24, 24000, 24000, aud, equalisation=1, level1=118.0)
    return {"haspi_v2": round(float(haspi), 4), "haaqi": round(float(haaqi), 4)}


def align(ref: np.ndarray, x: np.ndarray, max_lag: int = 480) -> np.ndarray:
    """Shift x back by the lag that best matches ref (removes processing delay)."""
    n = len(ref)
    best, lag = -np.inf, 0
    for L in range(0, max_lag):
        c = float(np.dot(ref[:n - L], x[L:]))
        if c > best:
            best, lag = c, L
    return np.concatenate([x[lag:], np.zeros(lag)])


def main() -> None:
    t0 = time.time()
    OUT.mkdir(exist_ok=True)
    n = int(SECONDS * FS)
    rng = np.random.default_rng(11)
    speech = _speech_like(n, FS, rng)
    speech *= spl_to_peak(68.0) / (np.max(np.abs(speech)) + 1e-12)
    noise = babble(n, rng)
    noise *= rms(speech) / rms(noise)  # 0 dB SNR at the front microphone
    results: dict = {"sample_rate_hz": FS, "seconds": SECONDS,
                     "scoring": "pyclarity HASPI v2 and HAAQI v1, signals resampled to 24 kHz, left ear"}

    presets = ("mild-sloping-hf", "moderate-cookie-bite")
    tf, tr = mic_pair(speech, 0.0)

    # Scene A: restaurant interferer at 120 degrees, 0 dB SNR.
    nf, nr = mic_pair(noise, 120.0)
    fa, ra = tf + nf, tr + nr
    scene_a: dict = {}
    for preset in presets:
        aud = clarity_audiogram(preset)
        outs = {
            "raw_noisy": fa,
            "baseline_cardioid_notch": run_chain(fa, ra, preset, "cardioid", "notch"),
            "upgraded_gsc_nfxlms": run_chain(fa, ra, preset, "adaptive_gsc", "nfxlms"),
        }
        scene_a[preset] = {k: score(speech, align(speech, v), aud) for k, v in outs.items()}
        if preset == "mild-sloping-hf":
            wavs = outs
    rej = {}
    for mode in ("cardioid", "adaptive_gsc"):
        yt, yn = beam_components(tf, tr, nf, nr, mode)
        rej[mode] = db_ratio(yt, yn) - db_ratio(tf, nf)
    scene_a["off_axis_rejection_db"] = {
        "cardioid": round(rej["cardioid"], 2),
        "adaptive_gsc": round(rej["adaptive_gsc"], 2),
        "improvement": round(rej["adaptive_gsc"] - rej["cardioid"], 2),
        "definition": "output target-to-interferer ratio minus input SNR, beamformer only, angle 120 deg",
    }
    results["scene_a_restaurant_120deg_0db"] = scene_a

    gain = 0.6 / max(np.max(np.abs(wavs["baseline_cardioid_notch"])), np.max(np.abs(wavs["upgraded_gsc_nfxlms"])))
    write_wav(OUT / "demo_restaurant_baseline.wav", wavs["baseline_cardioid_notch"] * gain, FS)
    write_wav(OUT / "demo_restaurant_upgraded.wav", wavs["upgraded_gsc_nfxlms"] * gain, FS)

    # Scene B: interferer moving from 90 to 150 degrees.
    angles = np.linspace(90.0, 150.0, n)
    mf, mr = moving_pair(noise, angles)
    fb_, rb_ = tf + mf, tr + mr
    scene_b: dict = {}
    for preset in presets:
        aud = clarity_audiogram(preset)
        scene_b[preset] = {
            "raw_noisy": score(speech, align(speech, fb_), aud),
            "baseline_cardioid_notch": score(speech, align(speech, run_chain(fb_, rb_, preset, "cardioid", "notch")), aud),
            "upgraded_gsc_nfxlms": score(speech, align(speech, run_chain(fb_, rb_, preset, "adaptive_gsc", "nfxlms")), aud),
        }
    rejb = {}
    for mode in ("cardioid", "adaptive_gsc"):
        yt, yn = beam_components(tf, tr, mf, mr, mode)
        rejb[mode] = db_ratio(yt, yn) - db_ratio(tf, mf)
    scene_b["off_axis_rejection_db"] = {
        "cardioid": round(rejb["cardioid"], 2),
        "adaptive_gsc": round(rejb["adaptive_gsc"], 2),
        "improvement": round(rejb["adaptive_gsc"] - rejb["cardioid"], 2),
    }
    results["scene_b_moving_90_to_150deg"] = scene_b

    # Scene C: closed-loop acoustic feedback, added stable gain.
    src = speech.copy()
    src[int(3.3 * FS):] = 0.0  # silent tail: a howl keeps ringing
    path_gain_db = -15.0

    def howls(o: np.ndarray) -> bool:
        tail = o[int(3.55 * FS):]
        return 20 * np.log10(np.max(np.abs(tail)) + 1e-15) + 118.0 > 45.0

    scene_c: dict = {"path_gain_db": path_gain_db, "feedback_delay_ms": 1.5}
    for preset in presets:
        fit = fit_audiogram(PRESETS[preset])["left"]
        aud = clarity_audiogram(preset)
        msg = {}
        for method in ("none", "notch", "nfxlms"):
            lo, hi = -6, 40  # lo stable, hi unstable assumed; checked
            if howls(simulate_feedback_loop(src, fit, method, lo, path_gain_db)["output"]):
                lo = -20
            while hi - lo > 1:
                mid = (lo + hi) // 2
                if howls(simulate_feedback_loop(src, fit, method, mid, path_gain_db)["output"]):
                    hi = mid
                else:
                    lo = mid
            msg[method] = lo
        entry = {
            "max_stable_extra_gain_db": {"uncompensated": msg["none"], "notch": msg["notch"], "nfxlms": msg["nfxlms"]},
            "added_stable_gain_db": {"notch": msg["notch"] - msg["none"], "nfxlms": msg["nfxlms"] - msg["none"]},
        }
        # Scores at the highest gain that is stable without compensation.
        g_eval = msg["none"]
        scores = {}
        for method, name in (("none", "uncompensated"), ("notch", "notch"), ("nfxlms", "nfxlms")):
            o = simulate_feedback_loop(src, fit, method, g_eval, path_gain_db)["output"]
            scores[name] = score(speech, align(speech, o), aud)
        entry["scores_at_uncompensated_msg"] = {"extra_gain_db": g_eval, **scores}
        # Scores for NFXLMS at its own higher stable gain.
        o = simulate_feedback_loop(src, fit, "nfxlms", msg["nfxlms"], path_gain_db)["output"]
        entry["nfxlms_scores_at_own_msg"] = {"extra_gain_db": msg["nfxlms"], **score(speech, align(speech, o), aud)}
        scene_c[preset] = entry
    results["scene_c_closed_loop_feedback"] = scene_c
    results["runtime_s"] = round(time.time() - t0, 1)

    (OUT / "clarity_benchmark.json").write_text(json.dumps(results, indent=2) + "\n")
    plot(results)
    print(json.dumps(results, indent=2))


def plot(res: dict) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    ink, base_c, up_c, raw_c, notch_c = "#1f2933", "#1f4e79", "#2a9d8f", "#8d99ae", "#e09f3e"
    fig, axes = plt.subplots(2, 2, figsize=(13, 8.6), dpi=140)
    fig.patch.set_facecolor("#f7f7f5")
    for ax in axes.ravel():
        ax.set_facecolor("#fbfbfa")
        ax.grid(axis="y", color="#e1e1dc", lw=0.8)
        ax.set_axisbelow(True)
        for sp in ("top", "right"):
            ax.spines[sp].set_visible(False)

    def grouped(ax, title, groups, series, colors):
        x = np.arange(len(groups))
        w = 0.8 / len(series)
        for i, (name, vals) in enumerate(series):
            bars = ax.bar(x + (i - (len(series) - 1) / 2) * w, vals, w * 0.92, label=name, color=colors[i])
            for b, v in zip(bars, vals):
                ax.text(b.get_x() + b.get_width() / 2, v + 0.015, f"{v:.2f}", ha="center", va="bottom", fontsize=8, color=ink)
        ax.set_xticks(x, groups)
        ax.set_ylim(0, 1.12)
        ax.set_title(title, loc="left", fontsize=11, color=ink, fontweight="bold")
        ax.legend(frameon=False, fontsize=8, loc="upper right", ncol=3)

    keys = ["raw_noisy", "baseline_cardioid_notch", "upgraded_gsc_nfxlms"]
    labels = ["Raw noisy", "Baseline: cardioid + notch", "Upgraded: GSC + NFXLMS"]
    cols = [raw_c, base_c, up_c]
    for ax, scene, title in ((axes[0, 0], "scene_a_restaurant_120deg_0db", "Scene A: restaurant interferer at 120°, 0 dB SNR"),
                             (axes[0, 1], "scene_b_moving_90_to_150deg", "Scene B: interferer moving 90° → 150°")):
        groups, series = [], [[], [], []]
        for preset in ("mild-sloping-hf", "moderate-cookie-bite"):
            for metric in ("haspi_v2", "haaqi"):
                groups.append(("mild sloping" if preset.startswith("mild") else "cookie bite") +
                              "\n" + ("HASPI v2" if metric == "haspi_v2" else "HAAQI"))
                for j, k in enumerate(keys):
                    series[j].append(res[scene][preset][k][metric])
        grouped(ax, title, groups, list(zip(labels, series)), cols)

    ax = axes[1, 0]
    groups, vals_n, vals_f = [], [], []
    for preset in ("mild-sloping-hf", "moderate-cookie-bite"):
        a = res["scene_c_closed_loop_feedback"][preset]["added_stable_gain_db"]
        groups.append("mild sloping" if preset.startswith("mild") else "cookie bite")
        vals_n.append(a["notch"])
        vals_f.append(a["nfxlms"])
    x = np.arange(len(groups))
    for i, (name, vals, c) in enumerate((("Single notch", vals_n, notch_c), ("NFXLMS", vals_f, up_c))):
        bars = ax.bar(x + (i - 0.5) * 0.36, vals, 0.33, label=name, color=c)
        for b, v in zip(bars, vals):
            ax.text(b.get_x() + b.get_width() / 2, v + 0.15, f"{v:+.0f} dB", ha="center", fontsize=9, color=ink)
    ax.set_xticks(x, groups)
    ax.set_ylabel("Added stable gain vs uncompensated (dB)")
    ax.set_ylim(0, max(vals_n + vals_f + [1]) * 1.35)
    ax.set_title("Scene C: closed-loop feedback, added stable gain", loc="left", fontsize=11, color=ink, fontweight="bold")
    ax.legend(frameon=False, fontsize=8)

    ax = axes[1, 1]
    a = res["scene_a_restaurant_120deg_0db"]["off_axis_rejection_db"]
    b = res["scene_b_moving_90_to_150deg"]["off_axis_rejection_db"]
    x = np.arange(2)
    for i, (name, vals, c) in enumerate((("Fixed cardioid", [a["cardioid"], b["cardioid"]], base_c),
                                         ("Adaptive GSC", [a["adaptive_gsc"], b["adaptive_gsc"]], up_c))):
        bars = ax.bar(x + (i - 0.5) * 0.36, vals, 0.33, label=name, color=c)
        for bb, v in zip(bars, vals):
            ax.text(bb.get_x() + bb.get_width() / 2, v + 0.2, f"{v:.1f} dB", ha="center", fontsize=9, color=ink)
    ax.set_xticks(x, ["A: 120° interferer", "B: moving 90° → 150°"])
    ax.set_ylabel("Interferer rejection (dB)")
    ax.set_ylim(0, max(a["adaptive_gsc"], b["adaptive_gsc"], a["cardioid"], b["cardioid"], 1) * 1.3)
    ax.set_title("Off-axis interferer rejection, beamformer only", loc="left", fontsize=11, color=ink, fontweight="bold")
    ax.legend(frameon=False, fontsize=8)

    fig.suptitle("Solisona DSP: Clarity benchmark of adaptive GSC beamformer and NFXLMS feedback cancellation",
                 fontsize=13, color=ink, fontweight="bold", x=0.02, ha="left")
    fig.text(0.02, 0.012, "Research simulator, not a medical device. Synthetic speech-like target and babble. Left ear.",
             fontsize=8, color="#555555")
    fig.tight_layout(rect=(0, 0.03, 1, 0.95))
    fig.savefig(OUT / "solisona-clarity-benchmark.png", facecolor=fig.get_facecolor())


if __name__ == "__main__":
    main()
