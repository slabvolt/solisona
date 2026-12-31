"""CLI wrapper to export Solisona fitting.json to ADAU1787 Q1.23 JSON & C header.

Usage:
    python adau1787_export.py --fitting output/fitting.json \
        --out-json output/adau1787_regs.json \
        --out-header output/solisona_adau1787_regs.h
"""

from __future__ import annotations

import argparse
from pathlib import Path

from solisona_dsp.adau1787_export import write_adau1787_export


def main() -> None:
    p = argparse.ArgumentParser(description='Export Solisona fitting to ADAU1787 Q1.23 / 5.23 registers.')
    p.add_argument('--fitting', type=Path, default=Path('output/fitting.json'))
    p.add_argument('--out-json', type=Path, default=Path('output/adau1787_regs.json'))
    p.add_argument('--out-header', type=Path, default=Path('output/solisona_adau1787_regs.h'))
    p.add_argument('--fs', type=int, default=48000)
    p.add_argument('--mpo', type=float, default=100.0)
    p.add_argument('--no-expansion', action='store_true', help='Disable low-level expansion (EIN test mode)')
    args = p.parse_args()
    payload = write_adau1787_export(
        args.fitting,
        json_path=args.out_json,
        header_path=args.out_header,
        fs=args.fs,
        mpo_db_spl=args.mpo,
        expansion_enabled=not args.no_expansion,
    )
    print(
        f"Exported ADAU1787 Q1.23/5.23 tables ({len(payload['ears'])} ears, "
        f"{len(payload['filterbank_crossovers']) * 4 + 1} biquads) -> {args.out_json}, {args.out_header}"
    )


if __name__ == '__main__':
    main()
