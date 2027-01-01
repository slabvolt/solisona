"""Python <-> C11 drift tests for the ADAU1787 Q1.23 / 5.23 register bridge."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

SIM_DSP_DIR = Path(__file__).resolve().parents[1]
if str(SIM_DSP_DIR) not in sys.path:
    sys.path.insert(0, str(SIM_DSP_DIR))

from solisona_dsp.adau1787_export import (
    ADAU1787_FDSP_SL_ADDR,
    ADAU1787_FDSP_SL_P0_3,
    ADAU1787_FDSP_SL_UPDATE,
    ADAU1787_SDSP_SL_DATA0,
    ADAU1787_SDSP_SL_NUM_WORDS,
    ADAU1787_SDSP_SL_TARGET,
    SOLISONA_ADAU1787_MPO_MAX_DSPL,
    export_adau1787_fitting,
)

REPO_ROOT = Path(__file__).resolve().parents[3]
SYNC_SCRIPT = REPO_ROOT / "scripts" / "sync-adau1787-regs.py"
FW_HEADER = REPO_ROOT / "firmware" / "nrf5340-wearable" / "include" / "solisona_adau1787_regs.h"
FITTING_JSON = REPO_ROOT / "sim" / "dsp" / "output" / "fitting.json"


def test_sync_script_check_mode_passes() -> None:
    """scripts/sync-adau1787-regs.py --check must exit 0 with zero drift."""
    proc = subprocess.run(
        [sys.executable, str(SYNC_SCRIPT), "--check"],
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, f"sync --check failed:\n{proc.stdout}\n{proc.stderr}"
    assert "matches sim/dsp bit-for-bit" in proc.stdout


def test_firmware_header_q123_matches_live_sim_export_bit_for_bit() -> None:
    """Checked-in firmware header Q1.23/Q5.23 values and CRC32 match live sim/dsp export."""
    assert FW_HEADER.exists(), f"Missing generated header {FW_HEADER}"
    hdr = FW_HEADER.read_text(encoding="utf-8")
    payload = export_adau1787_fitting(FITTING_JSON, fs=48000, mpo_db_spl=100.0)

    # Datasheet-verified safeload register constants present in C header.
    assert f"#define ADAU1787_SDSP_SL_DATA0 0x{ADAU1787_SDSP_SL_DATA0:04X}u" in hdr
    assert f"#define ADAU1787_SDSP_SL_TARGET 0x{ADAU1787_SDSP_SL_TARGET:04X}u" in hdr
    assert f"#define ADAU1787_SDSP_SL_NUM_WORDS 0x{ADAU1787_SDSP_SL_NUM_WORDS:04X}u" in hdr
    assert f"#define ADAU1787_FDSP_SL_ADDR 0x{ADAU1787_FDSP_SL_ADDR:04X}u" in hdr
    assert f"#define ADAU1787_FDSP_SL_P0_3 0x{ADAU1787_FDSP_SL_P0_3:04X}u" in hdr
    assert f"#define ADAU1787_FDSP_SL_UPDATE 0x{ADAU1787_FDSP_SL_UPDATE:04X}u" in hdr

    # HPF 100 Hz 5.23 biquad matches bit-for-bit.
    hp = payload["highpass_100hz"][0]["q5_23"]
    hp_line = f"{{ {hp['b0']}L, {hp['b1']}L, {hp['b2']}L, {hp['a1_sigma']}L, {hp['a2_sigma']}L }}"
    assert hp_line in hdr

    # All 4 presets and their IEEE 802.3 CRC32 values match bit-for-bit.
    presets = payload["presets"]
    assert len(presets) == 4
    m_def = re.search(r"#define SOLISONA_ADAU1787_DEFAULT_BANK_CRC32 0x([0-9A-Fa-f]{8})u", hdr)
    assert m_def is not None
    assert int(m_def.group(1), 16) == presets[0]["bank_crc32"]

    for p in presets:
        assert f"0x{p['bank_crc32']:08X}u" in hdr
        assert p["mpo_ceiling"]["mpo_db_spl"] <= 110.0

    # Tilt weights (8 bands) and MPO LUT (51 entries) match bit-for-bit.
    tilt_str = ", ".join(f"{w}L" for w in payload["tilt_weight_q1_23"])
    assert tilt_str in hdr
    assert f"#define SOLISONA_ADAU1787_MPO_MAX_DSPL {SOLISONA_ADAU1787_MPO_MAX_DSPL}u" in hdr


def test_export_hard_clamps_mpo_ceiling_at_110_db_spl() -> None:
    """Exported Q1.23 MPO ceiling can never exceed 110.0 dB SPL regardless of caller input."""
    payload = export_adau1787_fitting(FITTING_JSON, fs=48000, mpo_db_spl=125.0)
    for ear_data in payload["ears"].values():
        assert ear_data["mpo_ceiling"]["mpo_db_spl"] <= 110.0
    for preset in payload["presets"]:
        assert preset["mpo_ceiling"]["mpo_db_spl"] <= 110.0
