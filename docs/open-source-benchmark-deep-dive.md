# Open-source hearing-aid benchmark deep dive

This document reviews the open-source hearing-aid hardware, DSP, speech-enhancement, benchmark and Bluetooth LE Audio projects that Solisona can learn from, and turns that review into prioritised hardware and DSP changes for the Stage 1 bench, wearable Rev A.3 and wearable Rev B.

Sources were checked on 29 December 2026 against the upstream repositories (default branch, shallow clone), their licence files, BOMs, schematics and drawings, plus the linked papers and vendor product pages. Anything that is an estimate rather than a measured or published figure is marked **estimate**.

> **Ear safety.** Solisona is a research project, not a certified medical device. Nothing built from these files may be placed in an ear until the hard MPO ceiling has been measured on an IEC 60318-4 (IEC 711) ear simulator and shown to stay below the fitting limit. See [SAFETY.md](../SAFETY.md).

## 1. Solisona baseline used for comparison

The table below is a dated snapshot from 29 December 2026. Later `main` work changed several of those lines: Teensy firmware now includes Blend, Comfort, and 3-channel WAV logging; the Rev A.3 PCB is 87.3% routed with 31 open connections; `sim/dsp` now includes an adaptive GSC beamformer, NFXLMS cancellation, and a Clarity benchmark. Use the current README, hardware document, and firmware READMEs for present status.

| Area | Current design | Source |
| --- | --- | --- |
| Stage 1 bench | Teensy 4.1 (i.MX RT1062, Cortex-M7 at 600 MHz) + Audio Shield Rev D (SGTL5000), 4x INMP441 I2S MEMS mics (two per ear, 11 mm end-fire), 2x Knowles RAB-32257-000, IEC 711 coupler, USB audio interface | [architecture.md](architecture.md), [firmware/teensy-bench/README.md](../firmware/teensy-bench/README.md) |
| Stage 1 firmware | 48 kHz float32 chain: 100 Hz high-pass, fixed 11 mm end-fire cardioid beamformer, 8-band LR4 WDRC, adaptive 2nd-order feedback **notch**, hard MPO limiter (boot muted, IEC 711 calibration gate), Web Serial control | [firmware/teensy-bench/README.md](../firmware/teensy-bench/README.md) |
| Stage 2 DSP | ADAU1787 (42-ball 0.35 mm WLCSP). 4 single-ended ADC inputs, all used: front IM73A135 on AIN0/AIN1 and rear IM73A135 on AIN2/AIN3, pseudo-differential. The DMIC pins (B3, B4, B5, C2) are unconnected | [hardware-wearable-revA.md](hardware-wearable-revA.md) section 4 |
| Stage 2 radio | nRF5340-QKAA-R (aQFN-94, 7.0 x 7.0 mm), Config. 3 at 1.8 V, 32 MHz HFXO, 32.768 kHz LFXO, 2450AT18B100 chip antenna with pi-match. The CLAA WLCSP is reserved for Rev B | [ADR-004](decisions/0004-wearable-pcb-stackup-and-board-partition.md) |
| Power | Zinc-air through TPS61099 boost, or Li-ion sled, to a 2.10 V bus; TPS62840 (1.8 V digital), TPS62841 (0.9 V core), TPS7A2018 (1.8 V analog). About 12 mW per ear in hearing-aid mode, giving about 28 h on Size 13 | [power-budget.md](power-budget.md), [hardware-wearable-revA.md](hardware-wearable-revA.md) section 3 |
| Board and mechanics | Dated snapshot (29 December 2026): rigid 6-layer 0.8 mm HDI, 24.0 x 11.0 mm, routing partial (0 DRC errors, 48 open connections). Current `main` routing is 87.3% with 31 open connections. Shell 27.0 x 13.45 x 8.4 mm; 36.6 mm tall with the Size 13 sled. Receiver on a 2-pin micro connector (J2) whose exact part is still open | [hardware-wearable-revA.md](hardware-wearable-revA.md) sections 2 and 10, [cad/](../cad/) |
| Bluetooth | HAP/HAS, CSIP (rank 1 left, 2 right), VCP, TMAP, CAP, BAS, custom Solisona Control Service | [ble-gatt-spec.md](ble-gatt-spec.md) |
| Licence | AGPL-3.0-or-later | [LICENSE](../LICENSE) |

## 2. Executive matrix

Licence compatibility means: can code or design files from the project be copied into this AGPL-3.0-or-later repository? Permissive licences (MIT, BSD, Apache-2.0, CC0, CERN-OHL-P) can, as long as their notices are kept. AGPL-3.0 matches our licence. A missing licence means no permission is granted, so only the ideas may be used.

| Project | What it is | Licence (checked) | Compatible? | Adopt directly | Adapt | Skip |
| --- | --- | --- | --- | --- | --- | --- |
| [Tympan Earpiece BTE-RIC V1](https://github.com/Tympan/Earpiece_BTE-RIC_V1) | Passive BTE earpiece (Creare "Cool-Aid") with 2 PDM mics on a folded flex, tethered by cable to a body-worn Tympan | **No licence file.** Drawings carry a Creare "Proprietary and Confidential" notice | **No.** Reference only | Nothing copied | Mechanical lessons: mic gasket, folded flex, CS44 socket placement, strain relief | Copying CAD, flex outlines or drawings into this repo |
| [Tympan Rev F hardware](https://github.com/Tympan/Tympan_Rev_F_Hardware) | Teensy 4.1 + TLV320AIC3206 codec + Raytac MDBT50Q (nRF52840) BLE module, body-worn | CERN-OHL-P-2.0 | Yes | Nothing needed; our bench already uses Teensy 4.1 | Codec and power layout as a cross-check | Its body-worn form factor |
| [Tympan Auren hardware](https://github.com/Tympan/auren-hardware) | Hearing-test probe (4x Infineon IM72D128 PDM mics, micro-HDMI) and shield (TLV320AIC3206) | CC0-1.0 | Yes | Nothing copied | Probe concept for bench acoustic measurement | Building it now; the IEC 711 coupler covers Stage 1 |
| [Tympan_Library](https://github.com/Tympan/Tympan_Library) | MIT Teensy/Tympan DSP library: WDRC banks, NFXLMS and NLMS feedback cancellation (from Boys Town CHAPRO), frequency-domain noise reduction, frequency compression | MIT | Yes, keep notice | NFXLMS feedback canceller as the reference for Stage 1 | Frequency-domain noise reduction as a **side-chain** only (see the latency note in 3.3) | Frequency compression on the direct path unless the audiogram needs it |
| [Open Speech Platform](https://github.com/nihospr01/OpenSpeechPlatform) | UCSD research platform: BTE-RIC "DJB" ear-level units with 4 mics (front, rear, in-ear, bone-conduction VPU) and a BMI160 IMU, tethered to a Snapdragon Linux unit | BSD-2-Clause | Yes | Nothing copied | GSC beamformer (SLMS) from libosp; AFC with decorrelation delay; sensor ideas for Rev B | Its Snapdragon/FPGA body-worn architecture |
| [openMHA](https://github.com/HoerTech-gGmbH/openMHA) v4.18.1 | Academic Master Hearing Aid framework (plugins for beamforming, AFC, noise reduction, wind noise) | AGPL-3.0 | Yes, same licence | Algorithm references and offline comparison in sim/dsp | Port selected algorithms (prediction-error AFC, adaptive differential beamformer, wind-noise handling) to Teensy C++ | Running openMHA itself on the wearable; it targets Linux/Windows/macOS |
| [GTCRN](https://github.com/Xiaobin-Rong/gtcrn) | Ultra-light streaming speech enhancement, 16 kHz | MIT | Yes | Offline evaluation in sim/dsp | Side-chain mask on Teensy; on-ear candidate for a Rev B M55/NPU | Putting it on the direct audio path |
| [RNNoise](https://github.com/xiph/rnnoise) | Hybrid DSP/RNN denoiser in C, 48 kHz | BSD-3-Clause | Yes | Offline evaluation; C code is portable | Side-chain on Teensy | Direct path |
| [DeepFilterNet](https://github.com/Rikorose/DeepFilterNet) | 48 kHz deep-filtering enhancement; includes the hearing-aid multi-frame paper | MIT or Apache-2.0 | Yes | Phone-side table-mic mode | Multi-frame MVDR/Wiener ideas | On-ear use (about 1.8 M parameters) |
| [DTLN](https://github.com/breizhn/DTLN) | Dual-signal LSTM denoiser, TFLite/ONNX exports | MIT | Yes | Phone-side comparison | None on-ear | On-ear use (model files about 1 MB quantised) |
| [Clarity / pyclarity](https://github.com/claritychallenge/clarity) | Hearing-aid ML challenge toolkit with HASPI, HASQI, HAAQI, MBSTOI, MSBG hearing-loss simulation, NAL-R and compressor baselines | MIT | Yes | HASPI/HAAQI scoring in sim/dsp | CI regression gate | Challenge datasets in git (download on demand) |
| [Zephyr HAP HA sample](https://docs.zephyrproject.org/latest/samples/bluetooth/audio/hap_ha/README.html) | LE Audio Hearing Access Profile hearing-aid sample with CSIP binaural set, VCP, MICP | Apache-2.0 | Yes | Starting point for Stage 1B/Stage 2 nRF5340 firmware | Add the custom Solisona Control Service next to it | None |

## 3. What each project actually contains

### 3.1 Tympan BTE-RIC earpiece

From the repo BOM (7146-0100 Rev C), wiring diagram (Rev E), flex drawing (7146-01003 Rev E), rigid PCB drawing (7146-01007 Rev D) and assembly guide:

- **Microphones:** 2x Infineon **IM69D130V01** PDM MEMS mics, one front and one rear, mounted on a **0.12 mm thick flex circuit**. The flex is about 13.0 mm across the mic pads and folds so the two mics face the shell ports.
- **Acoustic path:** a separate **mic gasket** sits over the flex and takes care of the line from each mic opening to the shell port. The section view "Distance between mic ports and mic elements" shows the ports and the mic elements are not in the same place, so the acoustic channel length is part of the design.
- **Rigid interconnect:** a small rigid PCB, about 6.8 x 5.7 mm and at most 0.65 mm thick including traces, carries a 4-position 0.5 mm FPC connector (Amphenol 10062827-0410EDHLF on the BOM; the wiring diagram names Molex 5014610491), a 220 nF capacitor and a 50 ohm resistor.
- **Receiver connection:** **Sonion CS44** socket, part **4400-3112255**, PCB-pin version. The Knowles RIC receivers are **RVA-90020-NXX** (FK series, size 2, 118 ohm at 1 kHz, "high bandwidth"); the repo also includes the RVA-90080-NXX datasheet.
- **Tether:** a 6-conductor Mogami W2880 cable (33 AWG, 2.5 mm OD) with strain relief runs to a USB Mini-B plug on the body-worn Tympan. The earpiece has no battery or processor.
- **Assembly lesson:** the CS44 socket has to be positioned precisely against the moulded carrier, or the clamshell will not close. The guide says a misplaced connector "will make it impossible to fit the parts together".

What this means for Solisona: the Tympan earpiece shows a proven way to put two mics on a thin folded flex and join them to a small rigid board, which is the same idea as our Rev B rigid-flex. It also shows that the RIC socket and the acoustic gasket are mechanical parts that must be chosen together with the shell, not after it. Our J2 RIC connector is still "locked with shell CAD", so the Sonion CS44 is the obvious candidate to evaluate, since both Tympan and OSP use it.

### 3.2 Tympan Rev F and Auren

- **Rev F BOM:** Teensy 4.1, TI **TLV320AIC3206** codec, 2x Knowles **SPM0687LR5H-1** mics on the board, Raytac **MDBT50Q-1MV2** (nRF52840) BLE module connected over I2S and SPI, MCP73831 charger, LP5907 1.8 V LDO. Rev F replaced the discontinued BC127 module used on earlier revisions.
- **Auren:** a hearing-test probe with 4x Infineon **IM72D128V01** PDM mics and a micro-HDMI connector, plus a shield with the TLV320AIC3206. It is a measurement tool, not a hearing aid.

Neither changes our Stage 1 parts. They confirm that the Teensy 4.1 platform is used by an active open hearing-aid project, and that PDM mics are the usual choice in small earpieces.

### 3.3 Tympan_Library DSP

- **Feedback cancellation:** AudioFeedbackCancelNFXLMS_F32 and AudioFeedbackCancelNLMS_F32. The NFXLMS header credits the algorithm to Boys Town National Research Hospital CHAPRO. Defaults scale with sample rate: adaptive filter length 42 at 24 kHz, whitening filter length 9, band-limit filter length 20. The example uses 16-sample blocks "for less latency".
- **Frequency-domain noise reduction:** AudioEffectNoiseReduction_FD_F32 treats steady energy in each FFT bin as noise and attenuates it, with adjustable attack, release and maximum attenuation.
- **Frequency-domain latency:** the FrequencyCompression_FD example lists measured-style latency notes at 24 kHz stereo, from about 9.6 ms (32-sample blocks, 4x overlap) to about 22.9 ms (128-sample blocks, 2x overlap). That is above our 6 to 8 ms target, so any FFT-domain processing belongs in a side-chain that only sets gains, not on the direct path.
- **WDRC:** 8-band FIR WDRC full systems and prescription examples exist (examples/05-FullSystems).

### 3.4 Open Speech Platform

From the repo README (release notes 2021A), the DJB v2 BOMs, and the paper [A Wearable Platform for Research in Augmented Hearing](https://pmc.ncbi.nlm.nih.gov/articles/PMC6677400/):

- Each ear-level "DJB" has **four microphones**: front and rear, **one packaged with the in-ear receiver** to measure sound in the ear canal, and a **voice pick-up (VPU) / bone-conduction microphone** inside the DJB for the wearer's own voice.
- The DJB rigid BOM lists **Sonion MEMS mic** (flex, "Custom Provided"), **Sonion VPU** ("Custom Provided"), **Sonion CS44** socket, ADI **ADAU1372** codec, Bosch **BMI160** 6-axis IMU (2.5 x 3 mm), Lattice **MachXO3LF-1300E** FPGA (2.5 x 2.5 mm) and a Hirose FH58M 7-pin FFC connector. Exact Sonion mic and VPU part numbers are not published in the BOM.
- The ear units are **tethered by a four-wire cable** to a wearable Snapdragon 410c Linux unit with a 2000 mAh battery. Measured latency was about 2.3 ms without processing and about 5.6 ms with the real-time master hearing aid.
- The IMU was intended for look-direction detection to steer beamforming, and for balance and gait research.
- **libosp** (BSD-2) contains a GSC beamformer using SLMS, an AFC with a decorrelation delay line (MAX_DELAY_LEN 256), freping (frequency warping), a multirate filterbank and sub-band processing. Sources/libimu carries BMI160 and BMI270 drivers.

### 3.5 openMHA

Version 4.18.1 (release 6 June 2026), AGPL-3.0. Plugins relevant to us:

| Plugin | What it does | Where it fits |
| --- | --- | --- |
| adaptive_feedback_canceller, prediction_error | Prediction-error-method AFC based on Spriet et al. 2005 (linear prediction of the desired signal), which reduces bias when the input is tonal or voiced | Teensy and ADAU1787 reference; better than a plain notch for voiced sounds |
| rohBeam, steerbf, gsc_adaptive_stage, delaysum_spec | Beamformers, including adaptive GSC stages and steerable beams | Teensy; adaptive stage could move to ADAU1787 if MIPS allow |
| coherence | Binaural coherence processing (dereverberation-type) | Needs both ears' audio in one place; only realistic on the bench or phone |
| smooth_cepstrum | Spectral noise reduction | Side-chain |
| windnoise | Detects mics affected by wind and replaces them with unaffected channels | Teensy, cheap |
| gcfsnet_mono, bmfwf | Neural denoisers; gcfsnet_mono includes rnnoise.h, bmfwf loads a Torch model | Offline comparison only |

Because openMHA is AGPL-3.0, ported code can live in this repo with attribution.

### 3.6 Neural speech enhancement

| Model | Sample rate / framing | Size | Compute | Algorithmic latency | Licence |
| --- | --- | --- | --- | --- | --- |
| GTCRN | 16 kHz, n_fft 512 (32 ms), hop 256 (16 ms) | README now: **48.2 K parameters, 33.0 MMACs/s**; paper: 23.7 K parameters, 39.6 MMACs/s. The README explains the difference comes from counting the ERB module | 33 MMACs/s | At least one 32 ms window (**estimate** 32 ms) | MIT |
| RNNoise | 48 kHz, frame 480 (10 ms), window 960 (20 ms), 32 bands | About 0.06 M parameters (GTCRN paper table) | About 0.04 G MACs/s (GTCRN paper table) | About one 20 ms window (**estimate**) | BSD-3-Clause |
| DeepFilterNet3 | 48 kHz, fft 960 (20 ms), hop 480 (10 ms), df_lookahead 2, conv_lookahead 2 | About 1.8 M parameters (GTCRN paper table) | About 0.35 G MACs/s (GTCRN paper table) | The hearing-aid multi-frame paper reports 8 ms including 2 frames of look-ahead | MIT or Apache-2.0 |
| DTLN | 16 kHz, block 512 (32 ms), shift 128 (8 ms) | Under 1 M parameters; quantised TFLite files 378 KB + 649 KB | Not published in repo | About one 32 ms block (**estimate**) | MIT |

GTCRN's README reports that it beats RNNoise on VCTK-DEMAND (PESQ 2.87 vs 2.29) and is close to DeepFilterNet (2.81). These are normal-hearing enhancement scores, not hearing-aid intelligibility scores, so we should re-score them with HASPI on our own chain.

**Hardware reality check (estimates, not measured):**

| Target | Compute available | GTCRN (33 MMACs/s) | RNNoise (about 40 MMACs/s) | Verdict |
| --- | --- | --- | --- | --- |
| Teensy 4.1, Cortex-M7 600 MHz, 1 MB RAM | Hundreds of MMAC/s with the FPU (**estimate**) | Likely fits, **estimate** well under half the core if quantised/optimised | Likely fits; plain C, 48 kHz native | **Prototype here first.** Latency means side-chain only |
| nRF5340 application core, Cortex-M33 128 MHz, 512 KB RAM + 1 MB flash | Roughly a fifth of the Teensy's clock, no Helium (**estimate**) | Possible but would keep the core busy, which fights the power budget's plan to sleep the nRF5340 between events (about 0.2 mW) | Same | **Not recommended** for always-on denoising |
| ADAU1787 | Fixed-function audio DSP, 50 MIPS SigmaDSP core | No | No | Apply masks only, do not run networks |
| Ambiq Apollo510 | Cortex-M55 with Helium, up to 250 MHz, up to 3.75 MB RAM, up to 4 MB NVM, BGA | Comfortable (**estimate**) | Comfortable | Rev B candidate; no radio, so it sits beside the nRF5340 |
| Alif Ensemble E1C | Cortex-M55 160 MHz + Ethos-U55 (128 MAC/cycle, up to 46 GOPS), 2 MB SRAM, up to 1.9 MB MRAM, WLCSP 3.9 x 3.9 mm | Comfortable, NPU handles it | Comfortable | Rev B candidate; small package |
| Syntiant NDP120 | Up to 6.4 GOPS neural core + HiFi 3 DSP, 3.1 x 2.5 mm WLBGA | Depends on Syntiant toolchain support for the model | Same | Possible, but tied to vendor tools; evaluate last |
| Nordic nRF54H20 | Multiple Cortex-M33 up to 320 MHz, 2 MB NVM, 1 MB RAM | Plausible (**estimate**) | Plausible | Would replace the nRF5340, a bigger change; LE Audio support for it was not confirmed in this review |

Conclusion: run neural enhancement as a **side-chain**. The network estimates a per-band gain mask every 10 to 16 ms, and the low-latency ADAU1787 or Teensy path applies smoothed masks inside the existing 8 bands. The audio itself never passes through the network, so mic-to-receiver latency stays under the 6 to 8 ms target, and the mask lag only matters for sudden changes in noise.

### 3.7 Clarity / pyclarity

- MIT, requires Python 3.11 or newer, depends on numpy 2, scipy-stack packages, librosa, hydra and others.
- clarity.evaluator.haspi.haspi_v2(reference, reference_sample_rate, processed, processed_sample_rate, audiogram, level1=65.0) returns a speech intelligibility score for a listener with a given audiogram.
- clarity.evaluator.haaqi has haaqi_v1 and compute_haaqi for hearing-aid audio quality.
- Also includes HASQI, MBSTOI, the MSBG hearing-loss simulator, NAL-R and multiband compressor baselines.

### 3.8 Zephyr HAP hearing-aid sample

- samples/bluetooth/audio/hap_ha: Apache-2.0. Default prj.conf builds a **monaural** hearing aid with HAS (4 presets), BAP unicast server with sink and source ASEs, VCP volume renderer with VOCS, MICP microphone device, BAS and IAS, LE Secure Connections only.
- binaural.conf adds CONFIG_BT_CSIP_SET_MEMBER and CONFIG_HAP_HA_HEARING_AID_BINAURAL, which matches our CSIP plan (one SIRK, rank 1 left and 2 right).
- The boards folder has a specific config for **nrf5340_audio_dk**, the board in our Stage 1B plan.
- **Hardware implications for Rev A.2:** none beyond what is already on the schematic. LE Audio isochronous streams run on the same 2.4 GHz radio, 32 MHz HFXO and antenna. The sample does not need extra pins. The I2S link between nRF5340 and ADAU1787 already exists for decoded LC3 audio. Keep the LFXO, because LE Audio timing and low-power sleep depend on a stable low-frequency clock.

## 4. Hardware improvements

### 4.1 Stage 1 bench (immediate, cheap)

| # | Change | Why | Source |
| --- | --- | --- | --- |
| S1-1 | Build two small mic-pair fixtures with the INMP441s at 11 mm spacing, each mic behind a short port and a gasket, and measure the frequency response and phase match of each pair | Beamformer performance depends on the acoustic path, not just mic spacing. Tympan needed a dedicated gasket and revised mic holes "for greater tolerance" | Tympan BTE-RIC |
| S1-2 | Add a probe microphone in the IEC 711 coupler (a spare INMP441 or a measurement mic coupled into the coupler cavity) and log it as an extra channel | Gives a measured feedback path and real in-canal level, which is what an in-ear mic would provide later | OSP in-ear mic |
| S1-3 | Compare the Knowles RAB-32257-000 with a high-bandwidth RIC receiver such as the Knowles FK-series RVA-90020-NXX on the coupler | Roadmap already asks for a receiver comparison; Tympan chose the high-bandwidth FK receiver | Tympan BOM |
| S1-4 | Try a Sonion CS44 socket (4400-3112255) as the RIC connector on the fit-check shell | Both open BTE-RIC designs use it; our J2 part is still open | Tympan, OSP |
| S1-5 | Optional: add a contact/bone-conduction pickup on the bench, taped to the shell, to test own-voice detection offline | OSP uses a VPU for own-voice pickup; test the benefit before adding hardware | OSP |
| S1-6 | Optional: add a cheap 6-axis IMU breakout on the bench to log head turns and taps | Tests whether IMU steering or tap control is worth Rev B space | OSP BMI160 |

### 4.2 Wearable Rev A.3 (small changes to the current rigid board)

Dated snapshot (29 December 2026): Rev A.2 routing was still partial (48 open connections). Current `main` is Rev A.3 at 87.3% routed with 31 open connections. Finish routing first; these are schematic or footprint changes that should not add routing density.

| # | Change | Why |
| --- | --- | --- |
| A3-1 | Bring the unused ADAU1787 DMIC pins (DMIC_CLK0/MP7 B4, DMIC_CLK1/MP8 C2, DMIC01/MP9 B5, DMIC23/MP10 B3) and MICBIAS (D7) out to test pads or a small footprint | Lets Rev A.3 evaluate PDM mics, including an in-ear or bone-conduction PDM sensor, without using the four analog inputs that the two IM73A135 mics already occupy. Check the ADAU1787 datasheet for how many DMIC channels and clock pins are available before committing |
| A3-2 | Choose the RIC connector together with the shell: evaluate the Sonion CS44 socket and leave room for a 3- or 4-contact RIC option | An in-ear mic in Rev B needs extra conductors in the RIC cable. Choosing a socket family now avoids a shell redesign |
| A3-3 | Add a mic gasket or defined acoustic channel in the shell CAD between each IM73A135 port and the shell opening, with replaceable mesh | Tympan treats the gasket as a separate part; port geometry changes directional response |
| A3-4 | Keep the nRF5340 clocks, antenna and pi-match as they are | Zephyr HAP needs no extra hardware |
| A3-5 | Do not add an IMU or NPU to Rev A.3 | The 24 x 11 mm board is already dense and partly unrouted |

### 4.3 Wearable Rev B (rigid-flex, miniaturisation, microNPU, extra sensors)

| # | Change | Fit with power and size | Priority |
| --- | --- | --- | --- |
| B-1 | **Rigid-flex:** put the two BTE mics on a thin flex folded along the shell spine, joined to a rigid island with the DSP, radio and power, as Tympan does with its 0.12 mm flex | Saves stacking height and lets the board follow the shell curve | High |
| B-2 | **nRF5340-CLAA WLCSP** instead of the 7 x 7 mm aQFN, as ADR-004 already reserves | Frees board area for B-3 to B-5 | High |
| B-3 | **Side-chain neural co-processor** (Alif E1C with Ethos-U55, or Ambiq Apollo510) running GTCRN-class masks, sending 8 band gains to the ADAU1787 over SPI/I2C | Adds a chip and power; run it only in noisy programs and duty-cycle it. Power must be measured on an evaluation board before committing | Medium |
| B-4 | **In-ear microphone** packaged with the RIC receiver, on PDM through the DMIC pins | Needs a multi-conductor RIC cable and a compatible receiver/mic assembly. Enables feedback-path measurement, occlusion measurement and own-voice detection | Medium |
| B-5 | **6-axis IMU** (Bosch BMI160 class, 2.5 x 3 mm) | Low power in accelerometer-only mode; enables tap control and head-turn logging. Beamformer steering by head turn needs binaural coordination | Medium-low |
| B-6 | **Bone-conduction VPU** | OSP lists it as "Custom Provided"; sourcing and mechanical coupling to the skull through a BTE shell are unproven for us | Low, research only |
| B-7 | Dead-bug pin-to-pin stacking | Not recommended: hard to repair and to reproduce, which conflicts with the repairability goal in ADR-002 | Skip |

## 5. DSP and firmware improvements

Ordered by expected real-world intelligibility gain per mW. Gains are expectations until measured with the Clarity scores in section 6.

| Order | Change | Where | Latency effect | Power effect | Source |
| --- | --- | --- | --- | --- | --- |
| 1 | **Prediction-error / NFXLMS adaptive feedback cancellation** replacing the single adaptive notch | Teensy now; ADAU1787 later | None (time domain) | Small | Tympan_Library NFXLMS, openMHA prediction_error, libosp afc |
| 2 | **Adaptive dual-mic beamformer (GSC / adaptive differential)**, which steers a null toward the dominant noise instead of a fixed rear null | Teensy; ADAU1787 if MIPS allow | None to small | Small | libosp beamformer (GSC with SLMS), openMHA gsc_adaptive_stage, rohBeam |
| 3 | **Wind-noise handling**: detect wind on one mic and fall back to the other or attenuate low bands | Teensy | None | Negligible | openMHA windnoise |
| 4 | **Side-chain spectral noise reduction** (per-band gains from a noise estimate) | Teensy side-chain; sim/dsp | None on direct path | Small to moderate | Tympan FD noise reduction, openMHA smooth_cepstrum |
| 5 | **Side-chain neural mask** with GTCRN or RNNoise, only in noisy programs | Teensy first; Rev B co-processor | Mask lag 20 to 32 ms, direct path unchanged | Moderate; measure | GTCRN, RNNoise |
| 6 | **Phone-side enhancement** (DeepFilterNet) in table-mic mode over LE Audio | Phone | Streaming latency only | None on the ear | DeepFilterNet |
| 7 | **Own-voice and occlusion handling** using an in-ear mic or VPU | Rev B only | None | Extra mic | OSP |
| 8 | **Frequency compression** for steep high-frequency losses | Optional program | FFT latency if done in frequency domain | Small | Tympan FrequencyCompression_FD, libosp freping |
| 9 | **Zephyr HAP + CSIP + VCP** firmware on the nRF5340 Audio DK, with the custom control service added | Stage 1B | n/a | n/a | Zephyr hap_ha |

The current feedback block is a "zero-latency adaptive 2nd-order feedback notch", which removes one narrowband howl. A full adaptive canceller models the whole feedback path and is the usual way to gain stable high-frequency gain, so it is first on the list.

## 6. Benchmark gate with Clarity

The Clarity HASPI / HAAQI scorer is now implemented in `sim/dsp/benchmark_clarity.py`. The original proposal from this review was:

1. Add sim/dsp/bench/ with an optional dependency on pyclarity (pip install pyclarity), kept out of the default requirements so the simulator still runs on numpy, scipy and matplotlib alone.
2. Build fixed scenes: the existing demo scene from scenes.py plus recorded speech mixed with babble and noise at set SNRs (for example 0, 5 and 10 dB), stored or generated deterministically with a fixed seed.
3. Run each scene through SolisonaDSP for each preset audiogram, and keep the clean target speech aligned in time with the processed output (compensate the chain latency).
4. Score with haspi_v2 and compute_haaqi using the same audiogram, and write results to a JSON file.
5. Gate: fail CI if HASPI drops by more than a set margin against the stored baseline for any scene, or if the MPO ceiling is exceeded. Store the baseline scores in the repo.
6. Use the same gate to compare the upgrades in section 5 one at a time.

Check the Clarity dataset licence before downloading any challenge audio; generated or self-recorded scenes avoid that question.

## 7. Suggested order of work

1. Add the Clarity HASPI/HAAQI scorer to sim/dsp and record baseline scores.
2. Port an NFXLMS / prediction-error feedback canceller to the Teensy firmware and simulator; compare with the notch.
3. Add an adaptive GSC beamformer and wind-noise handling; score again.
4. Evaluate GTCRN and RNNoise offline as side-chain masks on the Teensy, then on hardware once the bench exists.
5. Stage 1 bench hardware additions: mic fixtures with gaskets, coupler probe mic, CS44 socket trial.
6. Rev A.3: finish routing, then add DMIC test pads and lock the RIC connector with the shell.
7. Stage 1B: build Zephyr hap_ha in binaural mode on two nRF5340 Audio DKs.
8. Rev B: rigid-flex study, CLAA package, then decide on the neural co-processor and in-ear mic from measured power.

## 8. Open questions

- Exact Sonion part numbers for the OSP DJB mics, VPU and in-ear mic/receiver assembly are not published in the OSP BOM ("Custom Provided").
- How many digital microphone channels the ADAU1787 DMIC pins provide, and at what clock, must be confirmed from the datasheet before A3-1.
- Real CPU load and power of GTCRN or RNNoise on Teensy 4.1, and of a Rev B co-processor, are estimates until measured.
- Whether nRF54H20 supports LE Audio was not confirmed here.
- The Tympan BTE-RIC earpiece has no licence, so its files must not be copied; only the design lessons above are used.
