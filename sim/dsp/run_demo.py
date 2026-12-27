#!/usr/bin/env python3
"""Run the Solisona DSP simulator and write demo audio, plots and a fitting table.

Examples:
    python run_demo.py
    python run_demo.py --preset moderate-cookie-bite --mode omni --mpo 95
    python run_demo.py --audiogram my_audiogram.json --input recording.wav

Research simulator only. Not a medical device.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from solisona_dsp.audiogram import PRESETS, load_audiogram, save_audiogram  # noqa: E402
from solisona_dsp.beamformer import Beamformer  # noqa: E402
from solisona_dsp.mpo import peak_to_db_spl, spl_to_peak  # noqa: E402
from solisona_dsp.pipeline import PipelineConfig, SolisonaDSP  # noqa: E402
from solisona_dsp.scenes import make_demo_scene, read_wav, write_wav  # noqa: E402
from solisona_dsp.wdrc import gain_for_level  # noqa: E402

FS = 48000


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Solisona software DSP simulator")
    p.add_argument("--preset", default="mild-sloping-hf", choices=sorted(PRESETS))
    p.add_argument("--audiogram", type=Path, help="Audiogram JSON (overrides --preset)")
    p.add_argument("--input", type=Path, help="Input WAV: mono, stereo (L/R ears) or 4-ch (LF, LR, RF, RR)")
    p.add_argument("--mode", default="cardioid", choices=("omni", "cardioid"))
    p.add_argument("--mpo", type=float, default=100.0, help="User MPO cap in dB SPL (default 100)")
    p.add_argument("--no-feedback", action="store_true")
    p.add_argument("--seconds", type=float, default=5.0)
    p.add_argument("--outdir", type=Path, default=HERE / "output")
    p.add_argument("--no-plot", action="store_true")
    return p.parse_args()


def load_input(path: Path) -> dict[str, np.ndarray]:
    fs, x = read_wav(path)
    if fs != FS:
        from scipy import signal
        g = np.gcd(fs, FS)
        x = signal.resample_poly(x, FS // g, fs // g, axis=0)
    ch = x.shape[1]
    if ch == 1:
        return {"left_front": x[:, 0], "left_rear": None, "right_front": x[:, 0], "right_rear": None}
    if ch == 2:
        return {"left_front": x[:, 0], "left_rear": None, "right_front": x[:, 1], "right_rear": None}
    if ch >= 4:
        return {"left_front": x[:, 0], "left_rear": x[:, 1], "right_front": x[:, 2], "right_rear": x[:, 3]}
    raise ValueError("input WAV must have 1, 2 or 4 channels")


def dashboard(dsp: SolisonaDSP, scene: dict, result: dict, path: Path) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig = plt.figure(figsize=(14.5, 10.2), dpi=160)
    gs = fig.add_gridspec(2, 2, hspace=0.62, wspace=0.28, left=0.07, right=0.97, top=0.90, bottom=0.07)

    # 1. Audiogram and insertion gain.
    ax = fig.add_subplot(gs[0, 0])
    ag = dsp.cfg.audiogram
    fit = dsp.fittings["left"]
    f = ag.freqs
    ax.plot(f, ag.left, "o-", color="#1f4e79", lw=2, label="Left threshold (dB HL)")
    ax.set_xscale("log")
    ax.set_xticks(f)
    ax.set_xticklabels([str(int(v)) for v in f])
    ax.set_xlim(200, 10000)
    ax.invert_yaxis()
    ax.set_ylim(90, -10)
    ax.set_xlabel("Frequency (Hz)")
    ax.set_ylabel("Hearing level (dB HL)", color="#1f4e79")
    ax2 = ax.twinx()
    for level, style, color, name in (
        ("soft", "s--", "#2a9d8f", "Gain, 50 dB SPL"),
        ("conv", "^-", "#e09f3e", "Gain, 65 dB SPL"),
        ("loud", "d:", "#c44536", "Gain, 80 dB SPL"),
    ):
        ax2.plot(f, fit.gains(level), style, color=color, lw=1.8, label=name)
    ax2.set_ylabel("Insertion gain (dB)")
    ax2.set_ylim(-5, 45)
    h1, l1 = ax.get_legend_handles_labels()
    h2, l2 = ax2.get_legend_handles_labels()
    ax.legend(h1 + h2, l1 + l2, loc="upper center", bbox_to_anchor=(0.5, -0.16), fontsize=8, ncol=2, framealpha=0.95)
    ax.set_title(f"Audiogram and fitted insertion gain\n{ag.name}, left ear", fontsize=11)
    ax.grid(True, which="both", alpha=0.3)

    # 2. WDRC input-output curve for the 4 kHz band, plus brick-wall ceiling.
    ax = fig.add_subplot(gs[0, 1])
    band = fit.bands[5]
    levels = np.linspace(20, 110, 400)
    out = levels + gain_for_level(levels, band)
    ceiling = dsp.left.limiter.ceiling_db_spl
    out_limited = np.minimum(out, ceiling)
    ax.plot(levels, levels, color="#888888", ls="--", lw=1.2, label="Unity gain")
    ax.plot(levels, out, color="#1f4e79", lw=2.2, label="4 kHz band WDRC")
    ax.plot(levels, out_limited, color="#c44536", lw=2.4, label="After hard MPO limiter")
    ax.axhline(ceiling, color="#c44536", ls=":", lw=1.4)
    ax.text(22, ceiling + 1.6, f"MPO ceiling {ceiling:.0f} dB SPL", color="#c44536", fontsize=9)
    for L, name in ((50, "soft"), (65, "conv."), (80, "loud")):
        ax.axvline(L, color="#bbbbbb", lw=0.8)
        ax.text(L + 0.6, 24, name, fontsize=8, color="#555555", rotation=90, va="bottom")
    ax.set_xlim(20, 110)
    ax.set_ylim(20, 120)
    ax.set_xlabel("Input level (dB SPL)")
    ax.set_ylabel("Output level (dB SPL)")
    ax.set_title("WDRC input-output curve, 4 kHz band\nwith hard MPO brick-wall ceiling", fontsize=11)
    ax.legend(loc="lower right", fontsize=8)
    ax.grid(True, alpha=0.3)

    # 3. Beamformer polar response.
    ax = fig.add_subplot(gs[1, 0], projection="polar")
    angles = np.linspace(0, 360, 361)
    freqs_show = (500.0, 1000.0, 2000.0, 4000.0)
    colors = ("#1f4e79", "#2a9d8f", "#e09f3e", "#c44536")
    bf = Beamformer("cardioid", fs=FS)
    for freq, color in zip(freqs_show, colors):
        mag = np.array([abs(bf.response([freq], a)[0]) for a in angles])
        ref = abs(bf.response([freq], 0.0)[0])
        db = 20 * np.log10(np.maximum(mag / ref, 1e-6))
        db = np.maximum(db, -40)
        ax.plot(np.deg2rad(angles), db + 40, color=color, lw=1.8, label=f"{int(freq)} Hz")
    ax.set_theta_zero_location("N")
    ax.set_theta_direction(-1)
    ax.set_ylim(0, 40)
    ax.set_yticks([0, 10, 20, 30, 40])
    ax.set_yticklabels([])
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.08), fontsize=8, ncol=4)
    ax.set_title("Cardioid beamformer, 11 mm end-fire\nrelative to front (0°); rings every 10 dB from -40 dB at centre", fontsize=11, pad=14)

    # 4. Transient before and after limiter.
    ax = fig.add_subplot(gs[1, 1])
    pre = result["left"]["pre_limiter"]
    post = result["left"]["output"]
    fs = FS
    # Find the largest excursion.
    peak_i = int(np.argmax(np.abs(pre)))
    a = max(0, peak_i - int(0.012 * fs))
    b = min(len(pre), peak_i + int(0.030 * fs))
    tt = (np.arange(a, b) - peak_i) / fs * 1000.0
    ax.plot(tt, pre[a:b], color="#8d99ae", lw=1.3, label="Before MPO limiter")
    ax.plot(tt, post[a:b], color="#c44536", lw=1.6, label="After MPO limiter")
    c = dsp.left.limiter.ceiling_amplitude
    ax.axhline(c, color="#1f4e79", ls="--", lw=1.1, label=f"± ceiling ({ceiling:.0f} dB SPL)")
    ax.axhline(-c, color="#1f4e79", ls="--", lw=1.1)
    ax.set_xlabel("Time relative to peak (ms)")
    ax.set_ylabel("Amplitude (0 dBFS peak = 118 dB SPL)")
    ax.set_title(
        "Loud transient before and after the hard MPO limiter\n"
        f"peak before {peak_to_db_spl(np.max(np.abs(pre))):.1f} dB SPL, "
        f"after {peak_to_db_spl(np.max(np.abs(post))):.1f} dB SPL",
        fontsize=11,
    )
    ax.legend(loc="upper right", fontsize=8)
    ax.grid(True, alpha=0.3)

    fig.suptitle("Solisona DSP simulator  ·  48 kHz  ·  research model, not a medical device", fontsize=14, fontweight="bold")
    fig.savefig(path, dpi=160)
    plt.close(fig)


def main() -> None:
    args = parse_args()
    outdir = args.outdir
    outdir.mkdir(parents=True, exist_ok=True)

    audiogram = load_audiogram(args.audiogram) if args.audiogram else PRESETS[args.preset]
    cfg = PipelineConfig(
        beamformer_mode=args.mode,
        feedback_enabled=not args.no_feedback,
        mpo_db_spl=args.mpo,
        audiogram=audiogram,
    )
    dsp = SolisonaDSP(cfg)

    if args.input:
        scene = load_input(args.input)
        scene["fs"] = FS
    else:
        scene = make_demo_scene(args.seconds, FS)

    result = dsp.process(
        scene["left_front"], scene.get("left_rear"),
        scene["right_front"], scene.get("right_rear"),
    )

    raw = np.asarray(scene["left_front"], dtype=float)
    processed = result["left"]["output"]
    # Listening copies: normalise the raw file to -1 dBFS so it is audible,
    # and apply the same playback gain to the processed file so the comparison
    # keeps the gain the DSP applied. The processed file is then peak-limited
    # only for playback if the shared gain would clip the WAV, which it does not
    # because the MPO ceiling is far below full scale.
    playback = 10 ** (-1.0 / 20.0) / max(np.max(np.abs(raw)), 1e-9)
    raw_play = np.clip(raw * playback, -1, 1)
    proc_play = np.clip(processed * playback, -1, 1)
    write_wav(outdir / "demo_raw_noisy.wav", raw_play, FS)
    write_wav(outdir / "demo_processed_solisona.wav", proc_play, FS)

    fitting_path = outdir / "fitting.json"
    fitting_path.write_text(json.dumps({
        "left": dsp.fittings["left"].to_dict(),
        "right": dsp.fittings["right"].to_dict(),
    }, indent=2) + "\n")
    save_audiogram(audiogram, outdir / "audiogram_used.json")

    latency = dsp.latency_report()
    summary = {
        "audiogram": audiogram.name,
        "beamformer": args.mode,
        "mpo_ceiling_db_spl": dsp.left.limiter.ceiling_db_spl,
        "left_peak_before_limiter_db_spl": peak_to_db_spl(float(np.max(np.abs(result["left"]["pre_limiter"])))),
        "left_peak_after_limiter_db_spl": peak_to_db_spl(float(np.max(np.abs(result["left"]["output"])))),
        "right_peak_after_limiter_db_spl": peak_to_db_spl(float(np.max(np.abs(result["right"]["output"])))),
        "latency": latency,
        "feedback_detections_left": len(dsp.left.feedback.detected_freqs),
    }
    (outdir / "demo_summary.json").write_text(json.dumps(summary, indent=2) + "\n")

    if not args.no_plot:
        dashboard(dsp, scene, result, outdir / "solisona-dsp-dashboard.png")

    print(json.dumps(summary, indent=2))
    print(f"Wrote outputs to {outdir}")


if __name__ == "__main__":
    main()
