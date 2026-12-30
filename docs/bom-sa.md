# Bill of materials (South Africa)

Prices are in South African rand (ZAR), with US dollar prices converted at **1 USD = R17.74**. Supplier pages were checked on **27 December 2026**. Prices exclude courier fees within South Africa and international shipping. Import VAT and customs charges on overseas orders are estimated at 20%.

Nothing here has been ordered.

## Budget summary

| Stage | Contents | Estimate (ZAR) |
| --- | --- | --- |
| Buy first | Starter bench tools | R3,369.59 |
| Buy first | Teensy 4.1 + 2x 40-pin headers, 4x INMP441, Behringer UMC22 (local) | R2,130.24 |
| Buy first | 2x Knowles RAB receivers, Audio Shield Rev D, IEC 711 coupler ($133.96, plus estimated 20% import) | R2,851.74 |
| **Buy first total** | | **R8,351.57** |
| Buy next | 2x nRF5340 Audio DK ($345.14, plus estimated 20% import) | R7,347.34 |
| **Both stages** | | **R15,698.91** |

Without the TS101 19 V power supply, which is not needed if a USB-C PD laptop charger is available, the buy-first total is R7,922.57.

The international subtotal of $133.96 is below DigiKey's $150 free-shipping threshold. Adding one or both nRF5340 Audio DK boards to the same DigiKey order passes that threshold.

## Stage 1 bench tools

| Item | Role | Qty | Supplier | Price (ZAR) | Stock on 27 Dec 2026 | Fallback |
| --- | --- | --- | --- | --- | --- | --- |
| [Miniware TS101 soldering iron](https://www.diyelectronics.co.za/store/soldering-irons/4796-miniware-ts101-smart-soldering-iron.html) | Fine-tip soldering | 1 | DIY Electronics | R1,259.10 | In stock | [Pinecil V2](https://copaceticdesignsa.com/product/pinecil-smart-mini-portable-soldering-ironversion-2/), Copacetic Design, R923.58, in stock |
| [TS100/TS101 19 V 2.1 A power supply](https://www.diyelectronics.co.za/store/wall-adapters/2558-ts100ts101-power-supply-19v-21a-universal-dc-psu.html) | Iron power, skip if using USB-C PD | 1 | DIY Electronics | R429.00 | In stock | USB-C PD charger |
| [60/40 leaded solder, 0.5 mm, 500 g](https://www.communica.co.za/products/solder-60t2-50) | Solder | 1 | Communica | R433.05 | In stock | |
| [No-clean flux, 50 g](https://www.diyelectronics.co.za/store/solder-flux/1816-solder-flux-50-gram-no-clean.html) | Flux | 1 | DIY Electronics | R26.00 | In stock | |
| [Soldering iron tip cleaner](https://www.diyelectronics.co.za/store/solder-accessories/1828-solder-iron-tip-cleaner.html) | Tip cleaning | 1 | DIY Electronics | R59.00 | In stock | |
| [Pro'sKit solder wick, 2 mm x 1.5 m](https://www.diyelectronics.co.za/store/solder-accessories/2870-solderwick-proskit-2mm-x-15m.html) | Desoldering | 1 | DIY Electronics | R26.00 | In stock | |
| [6-piece precision tweezer set](https://www.diyelectronics.co.za/store/smd-tools/554-6-piece-precision-tweezer-set.html) | Handling small parts | 1 | DIY Electronics | R69.95 | In stock | |
| [Pro'sKit 1PK-209 micro flush cutters](https://www.communica.co.za/products/prk-1pk-209) | Cutting leads | 1 | Communica | R220.00 | In stock | |
| [Pro'sKit CP-108 wire stripper, 10-30 AWG](https://www.communica.co.za/products/prk-cp-108) | Stripping fine wire | 1 | Communica | R110.00 | In stock | |
| [UNI-T UT33D+ multimeter](https://www.communica.co.za/products/uni-t-ut33d) | Voltage and continuity checks | 1 | Communica | R326.09 | In stock | |
| [Heat-resistant silicone mat, 450 x 300 mm](https://www.diyelectronics.co.za/store/prototyping/2089-heat-resistant-silicone-mat-450-x-300mm.html) | Bench surface | 1 | DIY Electronics | R160.55 | In stock | |
| [Helping hands, 3 arms](https://www.diyelectronics.co.za/store/solder-accessories/5382-helping-hands-soldering-station-3-arms-blue.html) | Holding boards and wires | 1 | DIY Electronics | R194.00 | In stock | |
| [Breadboard, large, 830 points](https://www.diyelectronics.co.za/store/prototyping/259-breadboard-large.html) | Prototyping | 1 | DIY Electronics | R19.95 | In stock | |
| [Male-to-male jumpers, 40 pcs](https://www.diyelectronics.co.za/store/connectors-wiring/1168-dupont-jumper-cables-male-to-male-40pcs-21cm.html) | Prototyping | 1 | DIY Electronics | R16.95 | In stock | |
| [Male-to-female jumpers, 40 pcs](https://www.diyelectronics.co.za/store/connectors-wiring/258-male-to-female-breadboard-jumpers-40pcs-21cm.html) | Prototyping | 1 | DIY Electronics | R19.95 | In stock | |
| **Subtotal** | | | | **R3,369.59** | | |

The PiShop listing for the Teensy 4.1 below is the without-headers version (R549.90 vs R749.90 with pre-soldered headers), so two breakaway 40-pin 2.54 mm male header strips (R4.34 total) are included in the Stage 1 audio and DSP kit below to solder onto the Teensy.

## Stage 1 audio and DSP kit

| Item | Role | Qty | Supplier | Unit price | Line total | Stock on 27 Dec 2026 |
| --- | --- | --- | --- | --- | --- | --- |
| [Teensy 4.1 (without headers)](https://www.pishop.co.za/store/teensy-41-without-headers) | Bench DSP, 600 MHz Cortex-M7, two I2S ports, microSD | 1 | PiShop SA | R549.90 | R549.90 | 24 in stock |
| [40-pin 2.54 mm straight male pin header](https://www.diyelectronics.co.za/store/prototyping/2318-40-pin-254mm-straight-sil-pin-header-male.html) | Breakaway headers for Teensy 4.1 (2x 24-pin needed) | 2 | DIY Electronics | R2.17 | R4.34 | Shipped within 1 day |
| [Teensy Audio Adapter Board Rev D, SparkFun 15845](https://www.digikey.co.za/en/products/detail/sparkfun-electronics/15845/11205992) | SGTL5000 codec, stereo headphone output for the receivers | 1 | DigiKey | R170.29 | R170.29 | 1,523 in stock |
| [INMP441 I2S MEMS microphone module](https://www.diyelectronics.co.za/store/audio/5380-inmp441-omnidirectional-mems-microphone-module.html) | Two microphones per ear for beamforming | 4 | DIY Electronics | R119.00 | R476.00 | Listed as shipped within 1 day |
| [Knowles RAB-32257-000 balanced armature receiver](https://www.digikey.com/en/products/detail/knowles/RAB-32257-000/4895297) | Receiver, 48 ohm, one per ear | 2 | DigiKey | $22.44 (R398.09) | $44.88 (R796.17) | 79 in stock |

The INMP441 is a bench microphone only. Its listed frequency response is 60 Hz to 15 kHz and its SNR is 61 dBA, which is below the hearing-aid microphones planned for Stage 2.

## Acoustic safety kit

| Item | Role | Qty | Supplier | Price | Stock on 27 Dec 2026 |
| --- | --- | --- | --- | --- | --- |
| [IEC 711 / 318-4 occluded ear simulator clone](https://www.thanksbuyer.com/products/iec711-318-4-artificial-ear-occluded-ear-simulator-frequency-response-curve-tester-with-3-5mm-cable) | Measures receiver output and the MPO ceiling before in-ear use | 1 | ThanksBuyer | $79.48 (R1,409.98) | In stock |
| [Behringer UMC22 USB audio interface](https://www.stationvibration.co.za/products/behringer-umc22-audio-interface) | Records the coupler microphone into a PC | 1 | Station Vibration | R1,100.00 | In stock |
| [Room EQ Wizard (REW)](https://www.roomeqwizard.com/) | Free measurement software for frequency response and level | 1 | Download | Free | |

A clone coupler is not a calibrated reference. Its readings need a calibration check against a known source before the MPO ceiling is trusted. A 3.5 mm to 6.35 mm adapter may be needed for the UMC22 input.

## Buy next: wireless kit

| Item | Role | Qty | Supplier | Unit price | Line total | Stock on 27 Dec 2026 |
| --- | --- | --- | --- | --- | --- | --- |
| [Nordic nRF5340 Audio DK](https://www.digikey.com/en/products/detail/nordic-semiconductor-asa/NRF5340-AUDIO-DK/16399476) | LE Audio development for binaural sync, calls, music, and raw audio | 2 | DigiKey | $172.57 (R3,061.39) | $345.14 (R6,122.78) | 248 in stock |

## Stage 2 wearable core BOM

Core silicon and transducers for one ear. Passives, crystals, antenna, connectors, battery contacts, PCB fabrication, assembly, and the shell are not included yet.

| Item | Role | Qty per ear | Supplier | Unit price | Line total (ZAR) | Stock on 27 Dec 2026 |
| --- | --- | --- | --- | --- | --- | --- |
| [ADAU1787BCBZRL](https://www.digikey.com/en/products/detail/analog-devices-inc/ADAU1787BCBZRL/10124138) | Audio DSP and codec, 42-ball WLCSP | 1 | DigiKey | $29.43 (R522.09) | R522.09 | 697 in stock |
| [nRF5340-QKAA-R](https://www.digikey.com/en/products/detail/nordic-semiconductor-asa/NRF5340-QKAA-R/13559661) | Bluetooth LE Audio SoC, 94-VFQFN | 1 | DigiKey | $11.14 (R197.62) | R197.62 | 2,822 in stock |
| [Infineon IM73A135V01XTSA1](https://www.digikey.com/en/products/detail/infineon-technologies/IM73A135V01XTSA1/15776498) | Analog MEMS microphone, 20 Hz to 20 kHz | 2 | DigiKey | $2.71 (R48.08) | R96.15 | 74,329 in stock |
| [Knowles RAB-32257-000](https://www.digikey.com/en/products/detail/knowles/RAB-32257-000/4895297) | Balanced armature receiver | 1 | DigiKey | $22.44 (R398.09) | R398.09 | 79 in stock |
| [TI TPS61099YFFR](https://www.digikey.com/en/products/detail/texas-instruments/TPS61099YFFR/6207348) | Boost from zinc-air, operates from 0.7 V input | 1 | DigiKey | $2.09 (R37.08) | R37.08 | 5,800 in stock |
| [TI TPS62840YBGR](https://www.digikey.com/en/products/detail/texas-instruments/TPS62840YBGR/10445095) | Nano-quiescent 1.8 V buck (`1V8_DIG`, `VSET=GND`) | 1 | DigiKey | $2.15 (R38.14) | R38.14 | 10,257 in stock |
| [TI TPS62841YBGR](https://www.digikey.com/en/products/detail/texas-instruments/TPS62841YBGR/10445096) | Nano-quiescent 0.90 V buck (`0V9_CORE`, `RSET=1.74 kΩ`) | 1 | DigiKey | $2.15 (R38.14) | R38.14 | Check stock at order |
| [TI TPS7A2018PDQNR](https://www.digikey.com/en/products/detail/texas-instruments/TPS7A2018PDQNR/12168796) | 1.8 V ultra-low-noise LDO (`1V8_ANA`, `6.5 µVrms`, `95 dB PSRR`) | 1 | DigiKey | ~$0.45 (~R8.00) | ~R8.00 | Standard TI stock |
| [Vishay `Si2329DS-T1-GE3`](https://www.digikey.com/en/products/detail/vishay-siliconix/SI2329DS-T1-GE3/4496220) | 1.2 V-rated reverse-polarity protection P-FET (`Q1`, SOT-23, `VGS(th) -0.35..-0.80 V max`, `RDS(on) <= 120 mΩ @ -1.2 V`, `VDS -8 V`, `VGS ±5 V`). **Verified at worst-case `0.9 V` zinc-air EOL (`VBAT_IN = 0.895 V`). Do not substitute `Si2365EDS` or `AO3401A`** | 1 | DigiKey | $0.64 (R11.35) | R11.35 | 56,910 in stock |
| Diodes `DMG1012T` | Low-Vth N-FET status LED driver (`Q2`, SOT-523) | 1 | DigiKey / Mouser | ~$0.25 (~R4.40) | ~R4.40 | Standard stock |
| TI `TPD1E10B06DPYR` | Bidirectional `±30 kV` ESD diodes (`D2–D10`, `1 nA` typ) | 9 | DigiKey / Mouser | ~$0.15 (~R2.65) | ~R23.85 | Standard TI stock |
| **Core + protection subtotal per ear** | | | | | **~R1,374.91** (~$77.50) | |
| **Core + protection subtotal per pair** | | | | | **~R2,749.82** | |

Battery options:

| Option | Notes | Price |
| --- | --- | --- |
| [Energizer zinc-air Size 13, 4-pack](https://www.checkers.co.za/product/energizer-zinc-air-size-13-hearing-aid-batteries-4-pack-10860974EA) | Replaceable cell for the first battery bay | R79.99 at Checkers, in stock |
| Zinc-air Size 675 | Larger cell, longer runtime, better peak current | Not yet priced |
| Varta CP1254 A4 Li-ion, 70 mAh nom / 77 mAh typ (4.30 V charge) | Coin-cell rechargeable sled | Not yet priced |
| Li-ion pouch, 100-130 mAh | Larger rechargeable sled along the shell spine | Not yet priced |

For comparison, the [EVAL-ADAU1787Z](https://www.digikey.com/en/products/detail/analog-devices-inc/EVAL-ADAU1787Z/10124786) evaluation board was $664.30 (R11,784.68) with 40 in stock. It is optional for checking the DSP port on real silicon.

### Wearable sled interface and mechanical alignment

| Item | Role | Qty per sled | Supplier | Price |
| --- | --- | --- | --- | --- |
| 3× gold wiping springs, 1.27 mm pitch (supplier and MPN to be selected) | Option B: sled-mounted springs in the printable side-entry wiping-spring pocket, mating with the flat B.Cu ENIG `J1` pads | 1 set | — | Not included in the core subtotal; price and live stock not verified |

For the right ear, CAD Y = KiCad Y − 105.70 mm and CAD Z = KiCad X − 98.40 mm. The PCB occupies CAD X = −0.60 mm (B.Cu) to +0.20 mm (F.Cu). The left ear mirrors CAD X.

| Feature | KiCad (X, Y), mm | Right-ear CAD (Y, Z), mm |
| --- | --- | --- |
| H1, round datum pin, 1.20 mm | (101.35, 109.65) | (3.95, 2.95) |
| H2, relieved pin, 1.20 × 0.90 mm | (119.20, 101.60) | (−4.10, 20.80) |
| J1 center, B.Cu, rotated 90° | (100.95, 105.70) | (0.00, 2.55) |
| J1 pin 1, `VBAT_RAW` | (100.95, 106.97) | (+1.27, 2.55) |
| J1 pin 2, `SLED_ID` (`Net-(J1-Pin_2)`) | (100.95, 105.70) | (0.00, 2.55) |
| J1 pin 3, `GND` | (100.95, 104.43) | (−1.27, 2.55) |

**J1 contact style: Option B.** J1 is three flat B.Cu ENIG target pads on a 1.27 mm pitch, with no castellations and no component mounted on the PCB. The sled has the printable side-entry wiping-spring pocket from CAD (`4.49 × 2.40 × 1.80 mm`, 0.40 mm preload) on `main`, holding three gold wiping springs at 1.27 mm pitch. The spring supplier and MPN are not yet specified.

The sled springs press laterally onto the B.Cu face (CAD X = −0.60 mm) at Y = +1.27, 0.00 and −1.27 mm, Z = 2.55 mm. Catalog Mill-Max 854 side-entry headers were rejected because they need 5.25 mm behind B.Cu, while the B.Cu-to-wall gap is 3.53 mm. Check contact resistance and wear on the first printed sled.

The six U6 schematic-parity net conflicts are fixed: in `rf_ble.kicad_sch`, U6 shield pins A25, B12, B26, G1, H2 and J31 are now passive VSS pins stacked on the grounded EP pin (Nordic Table 2), matching the grounded pads on the PCB. The modified symbol is stored in the project library `lib/solisona-wearable.kicad_sym`. All U6 nets now match. The optional parity check still reports 103 pre-existing `footprint_symbol_mismatch` warnings, where the PCB footprint names lack the library nickname used by the schematic.

H2 moved from KiCad (122.65, 109.65), away from the RIC socket. The H1–H2 distance is now 19.58 mm, and the H2 relief follows the line between the two pins. The H2 drill edge is at least 0.226 mm from the nearest other pad (C29) and clear of the AE1 keepout. Both pins pass through their 1.35 mm holes in all four exported inner-shell STLs. Other parts of the shell, mainly the perimeter and screw bosses, still overlap the nominal PCB outline; these overlaps were present before this change and need a separate mechanical fix.

Final routing: **200/245 connections (81.6%)**, with **45 unconnected** (39 signal/power and 6 GND islands). Before the realignment, 214/245 (87.3%) were routed and 31 were unconnected. Moving J1, H2 and the displaced components temporarily increased the open count to 62; DRC-guarded routing then reduced it to 45. KiCad reports **0 ERC violations, 0 DRC errors and 0 DRC warnings**. The board is not ready for fabrication.

The `pcb-designer` `audit_release.py` script was missing from the installed skill, so this audit used the upstream script from SPREsxm/claude-pcb-designer commit `d808009`. Before and after, the default audit of `fab-preview/` (18 files, 103 CPL designators) reported **1 error and 0 warnings**: `missing-bom` (no BOM CSV), with all 103 placement designators consequently listed as CPL-only. The optional `--pcb-only --layers 6` run on the refreshed bundle reported **0 errors and 0 warnings**. The drill map is classified as an unknown Gerber without generating an issue.

All **18/18** CAD STLs are watertight single-body manifolds (trimesh).

## Risks and alternatives

| Part | Risk | Alternative or mitigation |
| --- | --- | --- |
| `Q1` Vishay `Si2329DS-T1-GE3` (1.2 V-rated reverse-polarity P-FET) | A standard P-FET (`AO3401A`) or even a `-1.0 V max` P-FET (`Si2365EDS` / `SI2333CDS`) can fail to turn on at the `0.9 V` end-of-life voltage of a zinc-air cell. Slabvolt showed `VBAT_IN` collapsing to `0.231 V` with `AO3401A`, whereas `Si2329DS-T1-GE3` at its datasheet worst-case `VGS(th)_max = -0.80 V` passes `0.8946 V` (`3.5 mV` drop @ `6.39 mA`). | Keep `Q1` a true 1.2 V-rated P-FET with `\|Vgs(th)_max\| <= 0.80 V` and `RDS(on)` guaranteed at `-1.2 V` (`Si2329DS-T1-GE3`, `56,910` in stock at DigiKey). Do not substitute `Si2365EDS`, `SI2333CDS`, or `AO3401A`. |
| ADAU1787BCBZRL | 42-ball WLCSP, 0.35 mm pitch. Cannot be hand soldered, and escape routing needs fine traces and vias. | Have the board assembled by JLCPCB Standard PCBA, likely with an HDI stack-up. Confirm the part is in JLCPCB's assembly library or can be supplied as consigned parts before laying out the board. |
| TPS61099YFFR | DSBGA package, also fine pitch. The easier 2 x 2 mm WSON version, [TPS61099DRVR](https://www.digikey.com/en/products/detail/texas-instruments/TPS61099DRVR/13283327), showed 0 in stock, with 2,608 expected on 31 December 2026. | Use the WSON version if it is back in stock when ordering, or have the DSBGA assembled with the rest of the board. |
| TPS62840YBGR / TPS62841YBGR | WCSP-6 fine-pitch package (0.35 mm pitch). | Same JLCPCB HDI PCBA assembly route as the ADAU1787. |
| Zinc-air cells | High internal resistance causes voltage sag under Bluetooth transmit bursts. | Limit zinc-air use to hearing-aid mode with occasional control traffic, use Size 675 for more margin, or use the Li-ion sled for streaming. |
| Knowles RAB-32257-000 | Only 79 in stock at DigiKey. Listed bandwidth is 20 Hz to 11 kHz, which limits high-frequency output. | Buy spares with the first order. Compare other Knowles receiver models for high-frequency response before Stage 2. |
| IEC 711 clone | Uncalibrated, so absolute SPL readings may be off. | Calibrate against a known source, or compare with an audiologist's test box. |
| INMP441 modules | Lower SNR and narrower response than hearing-aid microphones. | Acceptable for bench algorithm work. Stage 2 uses IM73A135. |
| nRF5340 antenna | Head tissue next to the ear attenuates 2.4 GHz. | Place the antenna on the outer or top spine of the shell with a ground keep-out. |
