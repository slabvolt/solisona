#!/usr/bin/env python3
"""Single-source-of-truth ADAU1787 Q1.23 / 5.23 register header sync & drift check.

Generates firmware/nrf5340-wearable/include/solisona_adau1787_regs.h directly from
sim/dsp/solisona_dsp/adau1787_export.py and sim/dsp/output/fitting.json.

Usage:
    python3 scripts/sync-adau1787-regs.py          # regenerate firmware header (+ sim/dsp output)
    python3 scripts/sync-adau1787-regs.py --check  # fail non-zero if checked-in header drifts by 1 bit
"""

from __future__ import annotations

import argparse
import difflib
import json
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SIM_DSP_DIR = REPO_ROOT / "sim" / "dsp"
DEFAULT_FITTING = SIM_DSP_DIR / "output" / "fitting.json"
DEFAULT_FW_HEADER = REPO_ROOT / "firmware" / "nrf5340-wearable" / "include" / "solisona_adau1787_regs.h"
DEFAULT_SIM_HEADER = SIM_DSP_DIR / "output" / "solisona_adau1787_regs.h"
DEFAULT_SIM_JSON = SIM_DSP_DIR / "output" / "adau1787_regs.json"

if str(SIM_DSP_DIR) not in sys.path:
    sys.path.insert(0, str(SIM_DSP_DIR))

from solisona_dsp.adau1787_export import export_adau1787_fitting, render_c_header  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Sync or verify firmware/nrf5340-wearable/include/solisona_adau1787_regs.h from sim/dsp."
    )
    parser.add_argument("--fitting", type=Path, default=DEFAULT_FITTING)
    parser.add_argument("--header", type=Path, default=DEFAULT_FW_HEADER)
    parser.add_argument("--sim-header", type=Path, default=DEFAULT_SIM_HEADER)
    parser.add_argument("--sim-json", type=Path, default=DEFAULT_SIM_JSON)
    parser.add_argument("--fs", type=int, default=48000)
    parser.add_argument("--mpo", type=float, default=100.0)
    parser.add_argument("--check", action="store_true", help="Exit non-zero if checked-in header differs.")
    args = parser.parse_args()

    payload = export_adau1787_fitting(args.fitting, fs=args.fs, mpo_db_spl=args.mpo)
    expected_header = render_c_header(payload)

    if args.check:
        if not args.header.exists():
            print(f"DRIFT: missing firmware header {args.header}", file=sys.stderr)
            return 1
        actual = args.header.read_text(encoding="utf-8")
        if actual != expected_header:
            diff = list(
                difflib.unified_diff(
                    actual.splitlines(),
                    expected_header.splitlines(),
                    fromfile=str(args.header),
                    tofile="expected(sim/dsp)",
                    lineterm="",
                )
            )
            print("DRIFT DETECTED in solisona_adau1787_regs.h:", file=sys.stderr)
            for line in diff[:40]:
                print(line, file=sys.stderr)
            return 1
        print(f"OK: {args.header} matches sim/dsp bit-for-bit ({len(expected_header)} bytes).")
        return 0

    args.header.parent.mkdir(parents=True, exist_ok=True)
    args.header.write_text(expected_header, encoding="utf-8")
    if args.sim_header is not None:
        args.sim_header.parent.mkdir(parents=True, exist_ok=True)
        args.sim_header.write_text(expected_header, encoding="utf-8")
    if args.sim_json is not None:
        args.sim_json.parent.mkdir(parents=True, exist_ok=True)
        args.sim_json.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    print(f"Synced ADAU1787 Q1.23/5.23 header -> {args.header} ({len(expected_header)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
