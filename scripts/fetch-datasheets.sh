#!/usr/bin/env bash
# Re-download the public Solisona datasheet pack.
# PDFs are stored outside git, under DATASHEET_DIR (default: /workspace/solisona-datasheets).
# Each file is checked with `file` and deleted if it is not a PDF.
set -u

ROOT="${DATASHEET_DIR:-/workspace/solisona-datasheets}"
UA="Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124 Safari/537.36"
ok=0
fail=0

fetch() {
  local rel="$1"
  local url="$2"
  local dest="$ROOT/$rel"
  mkdir -p "$(dirname "$dest")"
  local tmp
  tmp="$(mktemp)"
  if ! curl -fsSL -A "$UA" --retry 2 --max-time 180 -o "$tmp" "$url"; then
    echo "FAIL download  $rel"
    rm -f "$tmp"
    fail=$((fail + 1))
    return
  fi
  if file -b "$tmp" | grep -q "PDF document"; then
    mv "$tmp" "$dest"
    echo "OK   $rel"
    ok=$((ok + 1))
  else
    echo "FAIL not a PDF $rel  ($(file -b "$tmp" | cut -c1-60))"
    rm -f "$tmp"
    fail=$((fail + 1))
  fi
}

# DSP, BLE SoCs and neural co-processors
# analog.com timed out from this environment; this is the Internet Archive copy of the ADI Rev. A PDF.
fetch "dsp-soc-npu/ADAU1787_RevA.pdf" "https://web.archive.org/web/2024/https://www.analog.com/media/en/technical-documentation/data-sheets/adau1787.pdf"
fetch "dsp-soc-npu/nRF5340_Product_Brief.pdf" "https://web.archive.org/web/20251025204846id_/https://www.nordicsemi.com/-/media/Software-and-other-downloads/Product-Briefs/nRF5340-SoC-PB.pdf"
# Landing/index PDF that lists the Product Specification versions and the package summary. Not the full PS.
fetch "dsp-soc-npu/nRF5340_Product_Specification_index.pdf" "https://kstmicro.com/upload/wp/2025/06/NRF5340-QKAA-R7.pdf"
fetch "dsp-soc-npu/Ezurio_BL54H20_nRF54H20_module_datasheet.pdf" "https://www.farnell.com/datasheets/4609109.pdf"
fetch "dsp-soc-npu/Alif_E1C_Datasheet_v1.9.pdf" "https://alifsemi.com/download/ADTS0010"
fetch "dsp-soc-npu/Apollo510_SoC_Datasheet_v1.1.0.pdf" "https://contentportal.ambiq.com/documents/20123/2877485/Apollo510-SoC-Datasheet.pdf"
fetch "dsp-soc-npu/Syntiant_NDP120_Product_Brief.pdf" "https://pub-6bab7784affa4e918cecdeaf9b754429.r2.dev/syntiant.com/products/hardware/ndp120/Syntiant-Product_Brief_NDP120.pdf"
fetch "dsp-soc-npu/onsemi_Ezairo_7160_SL_E7160-D.pdf" "https://www.onsemi.com/download/data-sheet/pdf/e7160-d.pdf"
fetch "dsp-soc-npu/onsemi_Ezairo_8300_E8300-D.pdf" "https://www.onsemi.com/download/data-sheet/pdf/e8300-d.pdf"

# Transducers, microphones and RIC connectors
fetch "transducers-sockets/Knowles_RAB-32257-000.pdf" "https://www.knowles.com/docs/default-source/model-downloads/rab-32257-000.pdf"
fetch "transducers-sockets/Knowles_ED-29689-000.pdf" "https://www.knowles.com/docs/default-source/model-downloads/ed-29689-000.pdf"
fetch "transducers-sockets/Knowles_FK-23451-000.pdf" "https://www.knowles.com/docs/default-source/model-downloads/fk-23451-000.pdf"
fetch "transducers-sockets/Knowles_RAB-32033-000.pdf" "https://www.knowles.com/docs/default-source/default-document-library/datasheet-119ba1a731dff6ddbb37cff0000940c19b7de1a731dff6ddbb37cff0000940c19.pdf"
fetch "transducers-sockets/Knowles_balanced_armature_portfolio_SELTECH.pdf" "https://cdn.thomasnet.com/ccp/30973684/351951.pdf"
fetch "transducers-sockets/Knowles_RVA-90020-NXX_outline.pdf" "https://raw.githubusercontent.com/Tympan/Earpiece_BTE-RIC_V1/master/Datasheets/Receiver_RVA-90020-NXX%20FK%20BLACK%20PLUG.pdf"
fetch "transducers-sockets/Knowles_RVA-90080-NXX_outline.pdf" "https://raw.githubusercontent.com/Tympan/Earpiece_BTE-RIC_V1/master/Datasheets/Receiver_RVA--90080-NXX%20TEC.pdf"
fetch "transducers-sockets/Sonion_Connector_Systems_overview.pdf" "https://www.sonion.com/wp-content/uploads/Connector-Systems-overview.pdf"
fetch "transducers-sockets/Sonion_Cable_Assemblies_CS44.pdf" "https://web.archive.org/web/2024/https://www.sonion.com/wp-content/uploads/Cable_assemblies_DS.pdf"
fetch "transducers-sockets/Sonion_2300_receivers.pdf" "https://www.sonion.com/wp-content/uploads/2300-receivers-.pdf"
fetch "transducers-sockets/Sonion_2600_receivers.pdf" "https://www.sonion.com/wp-content/uploads/2600-receivers-1.pdf"
fetch "transducers-sockets/Sonion_3300U_receivers.pdf" "https://www.sonion.com/wp-content/uploads/3300U-receivers-overview.pdf"
fetch "transducers-sockets/Sonion_3800_receivers.pdf" "https://www.sonion.com/wp-content/uploads/3800-receivers-overview.pdf"
fetch "transducers-sockets/Sonion_Steel_Series_RIC.pdf" "https://www.sonion.com/wp-content/uploads/Steel-Series-RIC.pdf"
fetch "transducers-sockets/Infineon_IM73A135V01.pdf" "https://www.infineon.com/dgdl/Infineon-IM73A135-DataSheet-v01_00-EN.pdf?fileId=8ac78c8c7f2a768a017fadec36b84500"
fetch "transducers-sockets/Infineon_IM69D130.pdf" "https://www.infineon.com/dgdl/Infineon-IM69D130-DataSheet-v01_00-EN.pdf?fileId=5546d462602a9dc801607a0e46511a2e"
fetch "transducers-sockets/Sonion_VPU_overview.pdf" "https://www.sonion.com/wp-content/uploads/VPU-overview.pdf"
fetch "transducers-sockets/Sonion_Bone_Conduction_Sensor_overview.pdf" "https://www.sonion.com/wp-content/uploads/Bone-Conduction-Sensor-overview.pdf"
fetch "transducers-sockets/Syntiant_SPH8878LR5H-1.pdf" "https://static1.squarespace.com/static/6488b0b8150a045d2d112999/t/674f6ab9044d434ef8e36065/1733257916768/SPH8878LR5H-1_Lovato_Datasheet_RevA-1.pdf"
fetch "transducers-sockets/Knowles_FG-23329-P142.pdf" "https://www.knowles.com/docs/default-source/model-downloads/fg-23329-p142.pdf"

# Power ICs and batteries
fetch "power-batteries/TI_TPS61099.pdf" "https://www.ti.com/lit/ds/symlink/tps61099.pdf"
fetch "power-batteries/TI_TPS62840_TPS62841.pdf" "https://www.ti.com/lit/ds/symlink/tps62840.pdf"
fetch "power-batteries/TI_TPS7A20.pdf" "https://www.ti.com/lit/ds/symlink/tps7a20.pdf"
fetch "power-batteries/TI_TPD1E10B06.pdf" "https://www.ti.com/lit/ds/symlink/tpd1e10b06.pdf"
fetch "power-batteries/Vishay_Si2329DS.pdf" "https://www.vishay.com/doc?67690"
fetch "power-batteries/Vishay_Si2365EDS.pdf" "https://www.vishay.com/docs/63199/si2365eds.pdf"
fetch "power-batteries/Varta_CP1254_A4.pdf" "https://www.elektronik.ropla.eu/pdf/stock/vmb/cp1254a4.pdf"
fetch "power-batteries/Varta_PowerOne_p13_EVOLUTION.pdf" "https://www.microbattery.com/pub/media/tech-specs/power-one/Data_Sheet_p13_EVOLUTION.pdf"
fetch "power-batteries/Varta_PowerOne_p675_EVOLUTION.pdf" "https://www.microbattery.com/pub/media/tech-specs/power-one/Data_Sheet_p675_EVOLUTION.pdf"
fetch "power-batteries/Rayovac_Premium_Size_13_PR48.pdf" "https://rayovac.com/wp-content/uploads/2023/06/rov_premium_size_13.pdf"
fetch "power-batteries/Rayovac_Premium_Size_675_PR44.pdf" "https://rayovac.com/wp-content/uploads/2023/06/rov_premium_size_675.pdf"
fetch "power-batteries/Maxell_Zinc_Air_13_PR48.pdf" "https://www.mega-piles.com/docs/pdf/906.pdf"

# Sensors
fetch "sensors/Bosch_BMI270.pdf" "https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf"

echo
echo "Downloaded $ok PDF(s), $fail failure(s), into $ROOT"
if [ "$fail" -ne 0 ]; then
  exit 1
fi
