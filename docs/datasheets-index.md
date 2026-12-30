# Solisona datasheet index

Public PDF datasheets gathered on 29 December 2026 for the Rev A.2 parts and the Rev A.3 / Rev B candidates. The PDFs themselves are **not** in git. They live on the build box at `/workspace/solisona-datasheets/`, split into `dsp-soc-npu/`, `transducers-sockets/`, `power-batteries/` and `sensors/`.

Re-download the pack with:

```bash
scripts/fetch-datasheets.sh
```

Set `DATASHEET_DIR` to choose another folder. The script uses `curl -L` and keeps a file only if `file` reports `PDF document`.

Every number below was read from the downloaded PDF with `pdftotext`, or, where the PDF is a scanned drawing, from a rendered page of that same PDF. Nothing here is copied from a search snippet.

**41 real PDFs** are in the pack. One of them, `nRF5340_Product_Specification_index.pdf`, is only the Product Specification landing page (version list plus the package summary), not the full specification.

## DSP, BLE LE Audio SoCs and neural co-processors

| Part | Status | Direct PDF URL | Local path | Key extracted specs | Solisona verdict |
| --- | --- | --- | --- | --- | --- |
| Analog Devices ADAU1787 Rev. A | Public | [analog.com ADAU1787 PDF](https://www.analog.com/media/en/technical-documentation/data-sheets/adau1787.pdf) (saved from the Internet Archive copy, because analog.com timed out here) | `dsp-soc-npu/ADAU1787_RevA.pdf` | 42-ball, 0.35 mm pitch, 2.695 × 2.320 mm WLCSP. 4 single-ended analog inputs. 8 digital microphone inputs. AVDD 1.8 V typical, IOVDD 1.1 to 1.98 V, DVDD 0.9 V typical. | Keep. Unused DMIC pins can add PDM mics without giving up the 4 analog inputs. See open question 1. |
| Nordic nRF5340 | Public product brief and PS index. Full PS PDF not retrieved (Nordic returned 403; archive copies were incomplete or rate-limited). | [Product brief, archive](https://web.archive.org/web/20251025204846id_/https://www.nordicsemi.com/-/media/Software-and-other-downloads/Product-Briefs/nRF5340-SoC-PB.pdf) | `dsp-soc-npu/nRF5340_Product_Brief.pdf`, `dsp-soc-npu/nRF5340_Product_Specification_index.pdf` | Brief and index: aQFN94 7 × 7 mm, WLCSP95 4.4 × 4.0 mm. Supply 1.7 to 5.5 V. | Keep QKAA on Rev A. Use 4.4 × 4.0 mm for CLAA, not 3.6 × 3.5 mm. See open question 2. |
| Nordic nRF54H20 | No Nordic PS PDF downloaded. Public module datasheet from Ezurio. | [Farnell BL54H20 PDF](https://www.farnell.com/datasheets/4609109.pdf) | `dsp-soc-npu/Ezurio_BL54H20_nRF54H20_module_datasheet.pdf` | Ezurio BL54H20, which uses the nRF54H20: Bluetooth 5.4, "LE Audio w/ Isochronous streams". Nordic product page lists Bluetooth LE, Thread and Matter, WLCSP 4.7 × 4.3 mm, and does not name LE Audio. | Do not switch the wearable radio on this evidence alone. See open question 3. |
| Alif Ensemble E1C | Public datasheet ADTS0010 v1.9, September 2026 | [alifsemi.com/download/ADTS0010](https://alifsemi.com/download/ADTS0010) | `dsp-soc-npu/Alif_E1C_Datasheet_v1.9.pdf` | Cortex-M55 up to 160 MHz with Helium. Ethos-U55, 128 MAC/cycle, up to 46 GOPS. Up to 2 MB SRAM, up to 1.9 MB MRAM. WLCSP120 3.9 × 3.9 mm, 0.35 mm pitch. STOP mode 700 nA at 3.3 V with LPRTC running. Dynamic consumption as low as 27 µA/MHz at 3.3 V. | Best documented small neural co-processor for Rev B. Public datasheet, no NDA mark. |
| Ambiq Apollo510 | Public datasheet v1.1.0, May 2026 | [Apollo510 PDF](https://contentportal.ambiq.com/documents/20123/2877485/Apollo510-SoC-Datasheet.pdf) | `dsp-soc-npu/Apollo510_SoC_Datasheet_v1.1.0.pdf` | Cortex-M55 with Helium. Up to 4 MB NVM, 3 MB SRAM on the block diagram. WLCSP 4.9 × 4.7 mm, BGA 6.6 × 6.6 mm. CoreMark from MRAM, buck, 1.8 V: 35.3 µW/MHz at 96 MHz, 46.8 µW/MHz at 250 MHz. Deep sleep with 160 kB TCM retained: 23.8 µW. | Viable Rev B co-processor, but larger than E1C WLCSP. No radio. Apollo4 Plus datasheet URL redirected to a login page, so it was not saved. |
| Syntiant NDP120 | Public 2-page product brief only. Full datasheet not found. | [NDP120 product brief](https://pub-6bab7784affa4e918cecdeaf9b754429.r2.dev/syntiant.com/products/hardware/ndp120/Syntiant-Product_Brief_NDP120.pdf) | `dsp-soc-npu/Syntiant_NDP120_Product_Brief.pdf` | Up to 6.4 GOPS. HiFi 3 DSP. Cortex-M0 with 48 kB SRAM. Quad PDM. 3.1 × 2.5 mm 42-ball WLBGA, 0.4 mm pitch. Also 5 × 5 mm QFN. | Small, but the brief is not a full datasheet. Treat the detailed electrical spec as not publicly posted. |
| onsemi Ezairo 7160 SL | Public datasheet E7160/D Rev. 12, May 2023 | [onsemi E7160 PDF](https://www.onsemi.com/download/data-sheet/pdf/e7160-d.pdf) | `dsp-soc-npu/onsemi_Ezairo_7160_SL_E7160-D.pdf` | SIP57 6.80 × 3.94 mm. Open-programmable hearing-aid hybrid: Ezairo 7100 DSP plus RSL10 Bluetooth 5 radio and 2 Mb EEPROM. Datasheet says < 0.7 mA at 10.24 MHz system clock for a tight MAC loop. | Datasheet is public. Open-programmable development uses the Ezairo 7100 EDK. One ordering option says to contact an onsemi representative for a special audio protocol. Not a drop-in for a hobby order without checking tool access. |
| onsemi Ezairo 8300 | Public datasheet | [onsemi E8300 PDF](https://www.onsemi.com/download/data-sheet/pdf/e8300-d.pdf) | `dsp-soc-npu/onsemi_Ezairo_8300_E8300-D.pdf` | WLCSP-87 2.643 × 3.053 × 0.354 mm, 0.255 mm pitch. Also VFBGA78. Six cores including a neural network accelerator. 4 ADCs and 2 direct digital output drivers. No radio in the hybrid. | Public datasheet. Same caveat: hearing-aid SDK access is a vendor relationship, not proven by the PDF. Very small package. |

## Transducers, microphones and RIC connectors

| Part | Status | Direct PDF URL | Local path | Key extracted specs | Solisona verdict |
| --- | --- | --- | --- | --- | --- |
| Knowles RAB-32257-000 | Public performance specification (scanned) | [Knowles RAB-32257-000 PDF](https://www.knowles.com/docs/default-source/model-downloads/rab-32257-000.pdf) | `transducers-sockets/Knowles_RAB-32257-000.pdf` | Body about 5.15 × 2.96 mm, nominal weight 0.16 g. DC resistance 22.0 Ω ±10%. Impedance 33.0 Ω ±15% at 500 Hz, **49.5 Ω ±15% at 1 kHz**. Nominal sensitivity at 1 kHz **106.2 dB SPL**, driven at 0.115 Vrms, IEC 60318-4. Response limits include a peak from 8000 to 11000 Hz. | Keep as the current receiver. The repo's 50 Ω and 105/112/118 dB figures match the portfolio table, not this model specification. DigiKey lists RAB-32257-000 (423-1383-ND). |
| Knowles ED-29689-000 | Public performance specification (scanned) | [Knowles ED-29689-000 PDF](https://www.knowles.com/docs/default-source/model-downloads/ed-29689-000.pdf) | `transducers-sockets/Knowles_ED-29689-000.pdf` | Outline about 6.30 × 4.29 mm, nominal weight 0.31 g. No damping. Impedance **10.2 Ω ±15% at 1 kHz**, 7.1 Ω at 500 Hz. DCR 3.65 Ω ±10%. Sensitivity limits listed through 4000 to 5000 Hz. | Larger and much lower impedance. The sheet does not show a clearly wider bandwidth than RAB-32257. DigiKey lists ED-29689-000. |
| Knowles FK-23451-000 | Public outline and performance sheet | [Knowles FK-23451-000 PDF](https://www.knowles.com/docs/default-source/model-downloads/fk-23451-000.pdf) | `transducers-sockets/Knowles_FK-23451-000.pdf` | About 5.00 × 2.73 mm. No damping. DC resistance 360 Ω ±10%. Impedance 630 Ω ±15% at 1 kHz. Nominal sensitivity 95.5 dB at 1 kHz. | Small CIC receiver, high impedance, lower 1 kHz sensitivity. Not the high-bandwidth RIC upgrade. |
| Knowles RVA-90020-NXX and RVA-90080-NXX | Public outline drawings only, hosted in the Tympan earpiece repo | [RVA-90020 drawing](https://raw.githubusercontent.com/Tympan/Earpiece_BTE-RIC_V1/master/Datasheets/Receiver_RVA-90020-NXX%20FK%20BLACK%20PLUG.pdf) | `transducers-sockets/Knowles_RVA-90020-NXX_outline.pdf`, `.../Knowles_RVA-90080-NXX_outline.pdf` | RIC cable assemblies, 2 contacts assigned POS and NEG. No frequency-response or impedance table in these PDFs. | Do not treat these drawings as acoustic datasheets. Tympan's BOM calls RVA-90020-NXX "118 ohm @ 1 kHz: High Bandwidth", but that note is not a measured curve in the PDF. |
| Knowles portfolio (SELTECH copy) | Public catalog PDF | [thomasnet portfolio PDF](https://cdn.thomasnet.com/ccp/30973684/351951.pdf) | `transducers-sockets/Knowles_balanced_armature_portfolio_SELTECH.pdf` | RAB-32257-000: 5.2 × 3.0 × 2.6 mm, 50 Ω, 105.5 / 112 dB SPL, max 118 dB SPL, THD 0.3% / 0.5%. | Useful comparison table. Prefer the model specification for RAB-32257-000 itself. |
| Sonion CS44 | Public overview only. No dimensional CS44 datasheet found. Live Sonion URL for the cable sheet returned 404; archive copy saved. | [Connector systems overview](https://www.sonion.com/wp-content/uploads/Connector-Systems-overview.pdf) | `transducers-sockets/Sonion_Connector_Systems_overview.pdf`, `transducers-sockets/Sonion_Cable_Assemblies_CS44.pdf` | Overview: sockets and plugs CS 43/44/45, micro connections, **3 to 5 connections**, colour coding yes. CS9X RIC plug/socket is listed separately with **8 terminals**. Cable sheet: CS 44 plug, plug dimensions according to IEC 118-12:1996. | Candidate RIC socket, but dimensions and the exact 4400-3112255 drawing are not in a public PDF. Tympan BOM buys 4400-3112255 from Sonion directly. No DigiKey/Mouser stock was verified. |
| Sonion 2300 / 2600 / 3300U / 3800 | Public overview PDFs | [2300](https://www.sonion.com/wp-content/uploads/2300-receivers-.pdf) | `transducers-sockets/Sonion_2300_receivers.pdf` and siblings | 2300: 6.30 × 4.29 × 2.96 mm. 2600: 5.25 × 3.05 × 2.55 mm, described as medium-power RIC. 3300U: 7.87 × 5.20 × 4.09 mm, super-power BTE. 3800: 7.87 × 5.60 × 4.09 mm, ultra-high power. | 2600 is the size class closest to a RIC. Sonion overviews say contact Sonion; they are not catalog parts with verified distributor stock. |
| Infineon IM73A135V01 | Public | [Infineon IM73A135 PDF](https://www.infineon.com/dgdl/Infineon-IM73A135-DataSheet-v01_00-EN.pdf?fileId=8ac78c8c7f2a768a017fadec36b84500) | `transducers-sockets/Infineon_IM73A135V01.pdf` | 4 × 3 × 1.2 mm. SNR 73 dB(A) normal mode, 71 dB(A) low-power mode. AOP 135 dB SPL normal, 130 dB SPL low power. Current 170 µA typical normal, 70 µA typical low power. Normal-mode supply 2.3 to 3.0 V. | Keep. Analog differential mic, already matched to the 4 analog ADAU1787 inputs. |
| Infineon IM69D130 | Public | [Infineon IM69D130 PDF](https://www.infineon.com/dgdl/Infineon-IM69D130-DataSheet-v01_00-EN.pdf?fileId=5546d462602a9dc801607a0e46511a2e) | `transducers-sockets/Infineon_IM69D130.pdf` | 4 × 3 × 1.2 mm. PDM. SNR 69 dB(A). AOP 130 dB SPL. Supply 1.62 to 3.6 V. Current 980 µA typical at 3.072 MHz clock. | PDM candidate for the unused ADAU1787 DMIC pins. Higher current than IM73A135. |
| Sonion VPU | Public overview. VPU14AA01 datasheet not found. | [VPU overview](https://www.sonion.com/wp-content/uploads/VPU-overview.pdf) | `transducers-sockets/Sonion_VPU_overview.pdf` | Listed parts are **VPU14DB01A** (digital, 13.9 mm³, sensitivity −12 dB/g, noise −75.5 dB/g) and **VPU17DB01** (analog, 17.8 mm³, −26.5 dB/g, noise −77 dB/g). VPU17 is described as about 25 µA. | Research only. The overview does not document VPU14AA01. |
| Syntiant SPH8878LR5H-1 | Public datasheet, Syntiant-branded | [SPH8878 PDF](https://static1.squarespace.com/static/6488b0b8150a045d2d112999/t/674f6ab9044d434ef8e36065/1733257916768/SPH8878LR5H-1_Lovato_Datasheet_RevA-1.pdf) | `transducers-sockets/Syntiant_SPH8878LR5H-1.pdf` | Analog bottom-port MEMS. SNR 67 dB(A). AOP 134 dB SPL. Supply current 250 µA typical at 2.75 V; low-power 95 µA typical at 1.8 V. | Possible analog mic, lower SNR than IM73A135. Not an in-ear feedback mic by itself. |
| Knowles FG-23329-P142 | Public cable/performance drawing | [FG-23329-P142 PDF](https://www.knowles.com/docs/default-source/model-downloads/fg-23329-p142.pdf) | `transducers-sockets/Knowles_FG-23329-P142.pdf` | Electret microphone/cable. Sensitivity nominal −54.0 dB at 1 kHz. Current drain 50 µA max. Supply 1.3 V. Output impedance 2800 to 6800 Ω. Cable diameter 1.85 ± 0.20 mm. | Tiny electret option for an in-ear or probe mic, but this PDF is the cable assembly, and Mouser marks FG-23329-D65 obsolete. |
| Knowles SPH0645 | Not downloaded | - | - | - | No public PDF was retrieved. Mouser returned HTML. |

## Power ICs and batteries

| Part | Status | Direct PDF URL | Local path | Key extracted specs | Solisona verdict |
| --- | --- | --- | --- | --- | --- |
| TI TPS61099 Rev. M | Public | [TI TPS61099 PDF](https://www.ti.com/lit/ds/symlink/tps61099.pdf) | `power-batteries/TI_TPS61099.pdf` | Boost. 600 nA IQ into VOUT, 400 nA into VIN. Input 0.7 to 5.5 V. YFF DSBGA 1.23 × 0.88 mm. | Keep. |
| TI TPS62840 / TPS62841 Rev. D | Public, both in one datasheet | [TI TPS62840 PDF](https://www.ti.com/lit/ds/symlink/tps62840.pdf) | `power-batteries/TI_TPS62840_TPS62841.pdf` | 60 nA operating IQ typical. TPS62840 output 1.8 to 3.3 V. TPS62841 output 0.8 to 1.55 V. WCSP-6 YBG 0.97 × 1.47 mm. `tps62841.pdf` alone is not a separate document (TI returned 404). | Keep. Use TPS62841 where the 0.9 V core rail is needed. |
| TI TPS7A20 Rev. H | Public | [TI TPS7A20 PDF](https://www.ti.com/lit/ds/symlink/tps7a20.pdf) | `power-batteries/TI_TPS7A20.pdf` | 300 mA LDO. Noise 7 µVRMS. IQ 6.5 µA. X2SON 1 × 1 mm. | Keep. |
| TI TPD1E10B06 Rev. G | Public | [TI TPD1E10B06 PDF](https://www.ti.com/lit/ds/symlink/tpd1e10b06.pdf) | `power-batteries/TI_TPD1E10B06.pdf` | ±30 kV contact and air-gap IEC 61000-4-2. I/O capacitance 12 pF typical. Leakage 100 nA maximum. DPY X1SON 1 × 0.6 mm. | Keep. |
| Vishay Si2329DS, document 67690 Rev. A | Public | [Vishay Si2329DS PDF](https://www.vishay.com/doc?67690) | `power-batteries/Vishay_Si2329DS.pdf` | P-channel −8 V, SOT-23, VGS ±5 V, VGS(th) −0.35 to −0.80 V max, RDS(on) 60 mΩ typ / 120 mΩ max at VGS = −1.2 V. | **Rev A.3 Q1 choice**, replaces Si2365EDS for guaranteed 0.9 V zinc-air EOL turn-on. |
| Vishay Si2365EDS, document 63199 Rev. C | Public | [Vishay Si2365EDS PDF](https://www.vishay.com/docs/63199/si2365eds.pdf) | `power-batteries/Vishay_Si2365EDS.pdf` | P-channel 20 V, SOT-23. VGS(th) up to −1.0 V max; superseded by Si2329DS for Q1. | Superseded in Rev A.3 (see note 5 below). |
| Varta CoinPower CP1254 A4 | Public preliminary datasheet, 18 February 2020 | [Ropla copy of CP1254 A4](https://www.elektronik.ropla.eu/pdf/stock/vmb/cp1254a4.pdf) | `power-batteries/Varta_CP1254_A4.pdf` | Diameter 12.1 +0.0/−0.3 mm, height 5.4 +0.2/−0.1 mm. Typical capacity 77 mAh at 0.1C, nominal 70 mAh at 0.2C, 4.3 V to 3.0 V. Charge voltage 4.30 ± 0.05 V. Standard charge 35 mA, fast 70 mA, rapid 140 mA with max charge voltage 4.00 V. Max continuous discharge 140 mA. Max pulse discharge 210 mA for 2 s. Cycle life >500 at 0.5C/0.5C, 20 °C, to >80%. PCM required. Medical use: contact Varta. | Usable coin cell (preliminary sheet); power budget and Rev A docs are aligned to 70 mAh nominal / 77 mAh typical (4.30 V charge). |
| Varta PowerOne p13 EVOLUTION | Public | [p13 EVOLUTION PDF](https://www.microbattery.com/pub/media/tech-specs/power-one/Data_Sheet_p13_EVOLUTION.pdf) | `power-batteries/Varta_PowerOne_p13_EVOLUTION.pdf` | Zinc-air PR48. 1.45 V. IEC standard capacity 315 mAh. IEC wireless capacity 300 mAh. Impedance max 7.5 Ω at 1 kHz. Standard test pulse: 3 mA base, 12 mA for 100 ms. | Size 13 reference. |
| Rayovac Premium 13 | Public | [Rayovac size 13 PDF](https://rayovac.com/wp-content/uploads/2023/06/rov_premium_size_13.pdf) | `power-batteries/Rayovac_Premium_Size_13_PR48.pdf` | PR48, 1.45 V. Impedance < 7.5 Ω at 1 kHz. Standard: 91 h, 3 mA background, 12 mA 100 ms pulse. Wireless streaming: 71 h, 3 mA background for 45 min, 5 mA for 15 min. | Size 13 reference. |
| Maxell Zinc Air 13 | Public | [Maxell 13 PDF](https://www.mega-piles.com/docs/pdf/906.pdf) | `power-batteries/Maxell_Zinc_Air_13_PR48.pdf` | PR48, 1.45 V. Typical capacity 300 mAh. IEC standard 280 mAh. IEC wireless 260 mAh. Impedance max 7.5 Ω at 1 kHz. | Size 13 reference. |
| Varta PowerOne p675 EVOLUTION | Public | [p675 EVOLUTION PDF](https://www.microbattery.com/pub/media/tech-specs/power-one/Data_Sheet_p675_EVOLUTION.pdf) | `power-batteries/Varta_PowerOne_p675_EVOLUTION.pdf` | Zinc-air PR44. 1.45 V. IEC standard capacity 620 mAh. IEC high-drain capacity 570 mAh. Impedance max 4 Ω at 1 kHz. High-drain test: 8 mA base, 24 mA for 100 ms. | Size 675 reference. |
| Rayovac Premium 675 | Public | [Rayovac size 675 PDF](https://rayovac.com/wp-content/uploads/2023/06/rov_premium_size_675.pdf) | `power-batteries/Rayovac_Premium_Size_675_PR44.pdf` | PR44, 1.45 V. Impedance < 4.0 Ω at 1 kHz. Standard: 111 h, 5 mA background, 15 mA 100 ms pulse. High drain: 59 h, 8 mA background, 24 mA 100 ms pulse. | Size 675 reference. |

## Motion sensor

| Part | Status | Direct PDF URL | Local path | Key extracted specs | Solisona verdict |
| --- | --- | --- | --- | --- | --- |
| Bosch BMI270 | Public, BST-BMI270-DS000-08 | [Bosch BMI270 PDF](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf) | `sensors/Bosch_BMI270.pdf` | LGA-14, 2.5 × 3.0 mm, height 0.83 mm. VDD 1.71 to 3.6 V. Normal IMU current 685 µA typical. Suspend 3.5 µA. Accel-only low-power down to 4 µA. | Rev B IMU candidate. Fine for occasional motion use if duty-cycled; 685 µA continuous is large next to the hearing-aid budget. |

## Verified answers to open questions

### 1. ADAU1787 unused digital-mic pins and simultaneous analog + PDM channels

From ADAU1787 Rev. A, Table 12 and the digital-microphone section:

| Ball | Mnemonic | Function |
| --- | --- | --- |
| B5 | DMIC01/MP9 | Digital microphone stereo input, channels 0 and 1 |
| B3 | DMIC23/MP10 | Digital microphone stereo input, channels 2 and 3 |
| B4 | DMIC_CLK0/MP7 | Digital microphone clock output 0 |
| C2 | DMIC_CLK1/MP8 | Digital microphone clock output 1 |
| D7 | MICBIAS0 | Electret / MEMS supply bias, not a data pin |
| E6 | MICBIAS1 | Second bias output |

The features list says **4 single-ended analog inputs** and **8 digital microphone inputs**. The datasheet also says the digital microphone signals and the ADCs are completely independent and do not share decimation filters.

Channels 0 to 3 use the dedicated DMIC01 and DMIC23 pins, two channels per pin. Channels 4/5 and 6/7 can be placed on multipurpose pins: "Any MPx pin can be used as the digital microphone input for Digital Microphone Channel 4 / Digital Microphone Channel 5 or Digital Microphone Channel 6 / Digital Microphone Channel 7."

So the chip can take **4 analog inputs and 8 PDM channels at the same time**, which is 12 microphone channels, provided two spare multipurpose pins are free for DMIC45 and DMIC67. On Rev A.2, serial port 0 is the I²S link, so those pins are not spare. Serial port 1 pins C3, C4, C5 and D5 are unused and are multipurpose pins, so they are the practical place for the extra PDM data lines.

MICBIAS0 and MICBIAS1 are 1.63 V or 1.18 V depending on MBIASx_LEVEL, and the datasheet says they can supply digital or analog MEMS microphones that have separate supply pins.

### 2. nRF5340-CLAA WLCSP package dimensions

[ADR-004](decisions/0004-wearable-pcb-stackup-and-board-partition.md) records CLAA as WLCSP-95, 4.4 × 4.0 mm, 0.35 mm pitch.

Nordic's Product Specification mechanical chapter, [Mechanical specifications](https://docs.nordicsemi.com/bundle/ps_nrf5340/page/chapters/mec_spec.html), titles the drawing **"CLAA WLCSP 4.4 x 4.0 mm package"** and gives nominal **D = 4.390 mm** and **E = 3.994 mm**, pitch 0.35 mm. The same page gives D2 = 3.85 mm and E2 = 3.5 mm, which are ball-array dimensions, not the package outline. The downloaded product brief and the PS index PDF both say **"WLCSP95 package, 4.4x4.0 mm"** and **"aQFN94 package, 7x7 mm"**.

The full Product Specification PDF was not saved. The mechanical table above is from Nordic's official HTML rendition of that specification, and the package summary is in the downloaded PDFs.

### 3. nRF54H20 LE Audio status

The downloaded Ezurio BL54H20 module datasheet, for a module built on the nRF54H20, lists **"LE Audio w/ Isochronous streams"** and **"LE Audio/Isochronous Channels"**.

Nordic's own nRF54H20 product page lists Bluetooth Low Energy, Thread and Matter, and does not name LE Audio. A Nordic nRF54H20 Product Specification PDF was not downloaded.

Verdict: the module vendor's public datasheet says the nRF54H20 supports LE Audio isochronous channels. That is not the same as a Nordic PS confirmation, and it is not a reason to replace the nRF5340 before the LE Audio stack support is checked in nRF Connect SDK.

### 4. Best publicly purchasable high-bandwidth RIC receiver and detachable RIC socket

**Receiver.** The best documented receiver that is also listed by a catalog distributor is still **Knowles RAB-32257-000**. Its model specification gives 49.5 Ω ±15% at 1 kHz and 106.2 dB SPL nominal at 1 kHz, with response limits through an 8 to 11 kHz peak. DigiKey lists it as 423-1383-ND.

**ED-29689-000** is also listed by DigiKey, but it is larger (about 6.30 × 4.29 mm) and 10.2 Ω at 1 kHz. Its sheet does not demonstrate a wider bandwidth than the RAB.

**RVA-90020-NXX** is the Tympan high-bandwidth RIC assembly, but the downloaded PDFs are outline drawings only. No public acoustic datasheet for that assembly was found, and no distributor stock was verified.

**Socket.** Sonion's public connector overview lists **CS 43/44/45 sockets with 3 to 5 connections**. It does not give CS44 dimensions. The Tympan BOM names the PCB-pin socket **Sonion 4400-3112255**, sourced from Sonion, not from DigiKey. If a later in-ear microphone needs more conductors, the same overview lists **CS9X RIC plug/socket with 8 terminals**.

### 5. Si2365EDS thresholds, RDS(on), and zinc-air pulse current

From Vishay document 63199, Rev. C, 1 July 2013:

| Parameter | Min | Typ | Max |
| --- | --- | --- | --- |
| VGS(th), VDS = VGS, ID = −250 µA | −0.4 V | not tabulated | −1.0 V |
| RDS(on) at VGS = −4.5 V, ID = −4 A | - | 0.0265 Ω | 0.0320 Ω |
| RDS(on) at VGS = −2.5 V, ID = −4 A | - | 0.0340 Ω | 0.0410 Ω |
| RDS(on) at VGS = −1.8 V, ID = −2 A | - | 0.0465 Ω | 0.0675 Ω |

The table does **not** specify RDS(on) at VGS = −1.2 V or −0.9 V. The typical RDS(on) versus VGS curve is plotted at ID = 4 A, and the 25 °C trace leaves the top of the 0.080 Ω scale below about 1.5 V. So those two gate voltages are outside the guaranteed RDS(on) data.

The typical threshold-voltage curve at 25 °C and 250 µA is about 0.53 V in magnitude. The guaranteed maximum magnitude is 1.0 V. The Rev A.2 note that the reverse-polarity FET must have |VGS(th)| ≤ 0.7 V was stricter than this datasheet maximum, so a Si2365EDS at the datasheet maximum could fail at 0.9 V EOL. **Resolved in Rev A.3:** `Q1` is now **Vishay `Si2329DS-T1-GE3`** (Doc 67690, drop-in SOT-23, `VGS(th)_max = -0.80 V`, `RDS(on) <= 120 mΩ @ -1.2 V`, verified in Slabvolt at worst-case `-0.80 V` passing `0.8946 V` from a `0.90 V` EOL cell).

**Zinc-air pulse current.** None of the downloaded Size 13 or Size 675 datasheets states an absolute maximum pulse current for a BLE transmit burst. They only state the IEC test pulses:

- Size 13, Rayovac: 12 mA for 100 ms on a 3 mA background. Wireless-streaming test uses a 5 mA level for 15 minutes, not a millisecond radio burst.
- Size 13, Varta p13: standard discharge note, 3 mA base load and 12 mA / 100 ms.
- Size 675, Rayovac: 15 mA for 100 ms on a 5 mA background; high-drain test 24 mA for 100 ms on an 8 mA background.
- Size 675, Varta p675: high-drain test, 8 mA base and 24 mA / 100 ms.

Impedance is max 7.5 Ω at 1 kHz for Size 13 and max 4 Ω at 1 kHz for Size 675. A BLE TX pulse above those IEC test currents is not ruled in or ruled out by these sheets. It has to be measured on the cell.

## Not obtained

- Full Nordic nRF5340 Product Specification PDF.
- Nordic nRF54H20 Product Specification PDF.
- Apollo4 Plus datasheet (login redirect).
- Syntiant NDP120 full datasheet (only the product brief is public).
- Sonion CS44 dimensional drawing and a VPU14AA01 datasheet.
- Knowles SPH0645 datasheet.
- Knowles RVA acoustic performance sheets.
