# Self-fitting, speech-in-noise, feedback cancellation and music headroom

This document reviews primary-source audiology and signal-processing evidence on four topics: self-fitting, speech in noise, feedback cancellation with wind noise, and music headroom. Each topic includes proposed DSP designs for Solisona Rev A (IM73A135V01, ADAU1787, nRF5340, Knowles RAB-32257-000).

> **Status.** All Solisona parameters, procedures and algorithms proposed in this document are **engineering design proposals, not clinically validated settings**.

See [acclimatisation and adaptation](acclimatisation-and-adaptation.md) for first-time discomfort and the proposed gain ramp. The proposals can be tested in the [DSP simulator](../sim/dsp/), and starting fittings are calculated by [app/src/dsp/fitting.ts](../app/src/dsp/fitting.ts). Device controls are defined in the [BLE GATT specification](ble-gatt-spec.md).

## Contents

- [Executive context and hardware baseline](#executive-context-and-hardware-baseline)
- [1. Self-fitting and in-situ audiometry without clinical REM](#1-self-fitting-and-in-situ-audiometry-without-clinical-rem)
- [2. Speech-in-noise (SPIN) processing with low power and low latency](#2-speech-in-noise-spin-processing-with-low-power-and-low-latency)
- [3. Adaptive feedback cancellation (AFC), entrainment and BTE wind noise](#3-adaptive-feedback-cancellation-afc-entrainment-and-bte-wind-noise)
- [4. Music fidelity and front-end headroom](#4-music-fidelity-and-front-end-headroom)
- [5. Proposed DSP parameters by operating mode](#5-proposed-dsp-parameters-by-operating-mode)
- [6. Evidence gaps and bench verification checklist](#6-evidence-gaps-and-bench-verification-checklist)
- [Mapping to the existing Solisona implementation](#mapping-to-the-existing-solisona-implementation)
- [7. References](#7-references)

## Executive context and hardware baseline

Even after a wearer completes initial loudness and neural acclimatisation, four engineering frontiers govern whether an open-fit behind-the-ear (BTE/RIC) hearing aid succeeds in everyday life: accurate self-fitting without clinic real-ear measurement (REM), speech-in-noise (SPIN) enhancement inside a strict open-fit latency budget, adaptive feedback cancellation (AFC) and wind-noise control without artefacts, and music reproduction without distortion. Every engineering recommendation in this document is a Solisona **engineering design proposal, not a clinically validated setting**, and is anchored to Solisona Rev A wearable hardware: dual Infineon IM73A135V01 differential analog MEMS microphones (10–12 mm spacing, 135 dB SPL AOP, 73 dB(A) SNR), an Analog Devices ADAU1787 dual-core DSP (FastDSP up to 768 kHz + 28-bit SigmaDSP up to 50 MIPS), a Nordic nRF5340 BLE LE Audio SoC, and a Knowles RAB-32257-000 RIC receiver.

| Measure | Value | Detail |
| --- | --- | --- |
| Modern in-situ accuracy | ±5 dB | Mean difference vs clinical audiometry (250–6000 Hz) with vent compensation (Van Eeckhoutte et al., 2024) |
| Open-fit delay ceiling | 5–6 ms | Just-acceptable comb-filtering limit for mild-to-moderate open fittings (Stone et al., 2008) |
| Beam + DNN gain in babble | +11.9 RAU | CST improvement over directional + traditional NR in 0 dB SNR multitalker babble (PMC13180067) |
| Solisona Rev A mic AOP | 135 dB SPL | Infineon IM73A135V01 acoustic overload point (73 dB(A) SNR); preserves music crests when ADC gain is staged |

> **Mandatory ear-safety boundary.** Solisona is an open-source research platform, not a certified medical device. Per Solisona architecture policy, no firmware build or self-fitting calibration routine may be placed in a human ear until the hard Maximum Power Output (MPO) ceiling and transducer RETSPL/coupler calibration are physically verified on an IEC 711 ear simulator.

## 1. Self-fitting and in-situ audiometry without clinical REM

A central question for the Solisona companion software is whether a user can achieve clinically acceptable amplification without a sound-treated booth or probe-microphone real-ear measurement (REM). Randomised clinical trials between 2023 and 2026 show that self-fitting OTC aids with structured remote support match audiologist-fitted REM outcomes at 6 weeks, manual 2D self-adjustment (gain + spectral tilt) rivals automated in-situ audiometry while driving longer daily wear, and modern in-situ audiometry aligns within 5 dB of clinical pure-tone thresholds only when low-frequency vent leakage (<1 kHz) is explicitly compensated. However, completely unassisted self-fitting underperforms supported models in older adults by nearly 10–12 APHAB points at 3 months.

| Study | Design and Sample | Key Quantitative Finding | Implication for Solisona |
| --- | --- | --- | --- |
| De Sousa et al. (2023) JAMA Otolaryngol [[1]](#ref-1) | RCT, n = 64 adults (mean 63.6 y), mild–moderate loss; 2-wk unassisted + 4-wk remote/clinic fine-tuning | At 2 wk, self-fit led slightly on APHAB (d = −0.5) and IOI-HA (r = 0.3). At 6 wk, no meaningful difference vs audiologist REM on APHAB, IOI-HA, or DIN/SPIN. | Self-fitting plus on-demand remote/guided fine-tuning can match clinic REM outcomes. |
| De Sousa et al. (2024) JAMA Otolaryngol [[2]](#ref-2) | Crossover RCT, n = 28 (UP / hearX Lexie); 4 wk manual self-adjustment vs 4 wk in-situ audiometry | No meaningful difference on overall APHAB (d = 0.2), QuickSIN/DIN, or REM targets; self-adjustment yielded higher satisfaction (r = −0.4) and longer daily use (r = −0.3). | Pair threshold-based starting targets with 2D loudness + brightness self-tuning rather than relying on in-situ alone. |
| Van Eeckhoutte et al. (2024) Trends in Hearing [[3]](#ref-3) | 6-manufacturer RIC study (3 experiments: gain, coupler stimulus, real open-fit patients) | 5 of 6 devices applied up to 30 dB stimulus correction below 1 kHz for open domes (the 6th mandates closed domes). Mean threshold error fell within ±5 dB (250–6000 Hz). | In-situ tones MUST apply a dome-specific LF vent-leakage correction table (<1 kHz) or require a temporary closed dome. |
| Boothroyd and Mackersie (2018, 2021) Ear and Hearing [[4]](#ref-4)[[5]](#ref-5) | Goldilocks 2D/3D self-adjustment (loudness, crispness/tilt, fullness) across novice and experienced users | Users converged repeatably near NAL-NL2 ear-canal output and SII without prior hearing-aid experience; 2–3 orthogonal perceptual controls outperformed multi-band sliders. | Expose Gain + Spectral Tilt (brightness) in the PWA, not raw 8-band parametric sliders during onboarding. |
| Multicentre Pragmatic RCT (2026) Nature Comms [[6]](#ref-6) | 3-arm masked RCT, n = 322 adults ≥50 y (self-fit vs PCP support vs remote audiologist support, 3 mo) | Remote support beat unassisted self-fit by +12.20 APHAB points (95% CI 7.18–17.22); PCP support beat self-fit by +9.71 points (4.74–14.67). | Pure set-and-forget self-fit leaves large benefit on the table; build structured week-2 and week-6 app check-ins. |

### Effect of vent leakage on in-situ audiometry

When an open-fit RIC receiver plays a pure tone into a vented ear canal, low-frequency acoustic energy below 1 kHz escapes rapidly through the vent (typically 15–30 dB of acoustic loss at 250–500 Hz). Without dome-specific stimulus compensation or a temporary closed dome during the test, the user appears to have a false 20–30 dB low-frequency hearing loss, causing NAL-NL2 to over-prescribe bass gain and worsen occlusion and room-noise rumble. Ambient room noise further masks soft low-frequency tones, while individual real-ear-to-coupler differences (RECD) add ±3–6 dB of high-frequency variance around 2–6 kHz.

### Proposed hybrid self-fitting onboarding

All parameters in this proposal are **engineering design proposals, not clinically validated settings**.

```mermaid
flowchart LR
  env["1. Room Noise Check<br>Dual IM73A135V01 monitor below 35-40 dBA"]
  dome{"2. Dome & Vent ID<br>Closed dome OR LF vent table (below 1 kHz)"}
  insitu["3. In-Situ + LDL<br>250–6k Hz thresholds + LDL MPO cap"]
  goldi["4. 2D Fine-Tuning<br>Live Gain + Spectral Tilt (Goldilocks)"]
  checkin["5. Guided Check-In<br>Wear-hour ramp + Wk 2 / Wk 6 prompts"]
  env -->|"Quiet OK"| dome
  dome -->|"Calibrated"| insitu
  insitu -->|"NAL-NL2 seed"| goldi
  goldi -->|"Saved profile"| checkin
```

| Item | Proposed setting |
| --- | --- |
| Calibration anchor | Factory/bench IEC 711 coupler RETSPL table for Knowles RAB-32257-000 + average adult RECD; flag >15 dB interaural asymmetry at ≥2 frequencies for ENT/audiologist referral. |
| Vent compensation | Require user to select dome style (Open / Vented / Closed); prompt temporary closed dome for highest accuracy, or apply empirical <1 kHz stimulus boost table (up to +25–30 dB at 250–500 Hz for open domes). |
| 2D fine-tuning UI | Two-axis pad (Overall Gain ±12 dB; Brightness/Tilt ±6 dB/octave pivoted at 1 kHz) over recorded speech-in-noise and live mic audio, bounded strictly below LDL-derived MPO. |
| Red-flag triage | Hard-coded onboarding screening for sudden/unilateral loss, otalgia, otorrhoea, vertigo, or conductive air-bone suspicion; never attempt self-fit over medical red flags. |

The proposed onboarding flow would pass thresholds to [app/src/dsp/fitting.ts](../app/src/dsp/fitting.ts) to calculate the starting gain. Follow-up check-ins should use the wear-hour ramp and onboarding flow in [acclimatisation and adaptation](acclimatisation-and-adaptation.md#7-engineering-blueprint-for-solisona).

## 2. Speech-in-noise (SPIN) processing with low power and low latency

Background noise remains the primary source of hearing-aid dissatisfaction even after full acclimatisation (MarkeTrak 2025: 82% overall satisfaction vs only 70% in background noise). Rigorous audiology separates two fundamentally different outcomes: algorithms that genuinely improve physical signal-to-noise ratio (SNR) and speech intelligibility, versus algorithms that reduce annoyance and listening effort without raising word scores.

| Processing Class | Objective Speech-in-Noise Benefit | Listening Effort / Quality | Added Latency | Fits ADAU1787? |
| --- | --- | --- | --- | --- |
| Single-mic Digital Noise Reduction (Wiener / MMSE-STSA) | Small / inconsistent (meta-analysis r = 0.28; no consistent intelligibility gain) | Moderate positive effect (r = 0.46 ± 0.10; better ANL and comfort) | 4–10 ms (if STFT) or <1 ms (filterbank) | Yes (lightweight filterbank gain smoothing) |
| Dual-mic Directional / Adaptive Beamforming (Cardioid, Hypercardioid, GSC) | Consistent +3 to +6 dB SNR gain for frontal speech in diffuse/rear noise | Strong reduction in background noise awareness; degrades in wind | <0.5 ms (time-domain differential) | Yes (ideal for ADAU1787 SigmaDSP @ 48 kHz) |
| Wireless Binaural Beamforming (4-mic cross-ear link) | Beats bilateral omni in lab; NO significant edge over bilateral directional mics (Kumar et al., 2023) | No significant subjective advantage over bilateral directional; high BLE power cost | 10–25+ ms (BLE/NFMI link) | No: poor power/latency ROI over BLE LE Audio |
| Beamforming + Edge-DNN Post-Filtering (2025–2026 trials) | Highest gains: +14.47 RAU vs No Proc, +11.90 RAU vs Beam+NB in 0 dB SNR babble (PMC13180067) | Significant clarity (+1.36) and effort gains; Edge Mode (Frontiers 2025) shines in babble | 8–25 ms (frame + neural inference) | No on ADAU1787 (50 MIPS); requires future NPU / Cortex-M55 |

### Effect of latency in open fittings

In an open or vented RIC fitting, unamplified direct sound enters the ear canal almost instantaneously and sums acoustically at the eardrum with the delayed, amplified receiver output. Stone et al. (2008, Ear and Hearing) established that comb-filtering colouration reaches the just-acceptable disturbance threshold at 5–6 ms for open-canal fittings, becoming increasingly hollow and objectionable towards 10 ms. Recent simulated open-fit work (Roth et al., 2024, Frontiers in Neuroscience) further confirms that asymmetric delays in unilateral open fits disrupt interaural timing differences (ITDs) and spatial speech-in-noise performance. This physical ceiling is the reason for the two-chip partition in [ADR-001](decisions/0001-dual-chip-dsp-and-ble-architecture.md): the live microphone path must stay on the ADAU1787 inside 3–5 ms, never routed across a 15–30 ms Bluetooth or heavy STFT-DNN pipeline in open-fit mode.

| Path or threshold | Latency | Notes |
| --- | --- | --- |
| ADAU1787 FastDSP path (768 kHz biquad/limiter) | <0.1 ms | Ultra-low-latency inner loop; no SRC delay |
| Solisona Stage 2 live-mic target (ADAU1787 SigmaDSP @ 48 kHz) | 3–5 ms | Target budget inside Stone and Moore (2008) open-fit limit |
| Stone and Moore (2008) just-acceptable open-fit threshold | 5–6 ms | Comb-filtering colouration becomes noticeable above this |
| Hard open-fit / RIC comb-filtering ceiling | 10.0 ms | Hollow own-voice and timbre distortion in vented/open canals |
| Conventional STFT / edge-DNN frame + hop + lookahead | 16–32 ms | Exceeds open-fit delay budget unless paired with closed seal or ultra-short frames |

### Proposed latency-partitioned speech-in-noise architecture

All parameters in this proposal are **engineering design proposals, not clinically validated settings**.

```mermaid
flowchart LR
  mics["2x IM73A135V01<br>10–12 mm front/rear analog"]
  sigma["ADAU1787 SigmaDSP<br>48 kHz, ≤50 MIPS: Diff Beam + PEM-AFC + 6-band WDRC"]
  fast["ADAU1787 FastDSP<br>≤768 kHz: Hard MPO Limiter (under 0.1 ms)"]
  rx["Knowles RAB-32257-000<br>Total live path: 3–5 ms"]
  nrf["Nordic nRF5340<br>Control via I2C/SPI, BLE LE Audio, wear-hour log, future phone-tethered DNN"]
  mics -->|"ADC"| sigma
  sigma -->|"Internal bus"| fast
  fast -->|"Driven out"| rx
  nrf -.->|"Presets / coeffs"| sigma
```

### Proposed processing on ADAU1787 (Stage 2, <5 ms)

- Time-domain first-order differential beamformer (front–rear 10–12 mm) with adaptive rear null (delay-and-subtract + 1-tap adaptive β): true SNR gain at <0.5 ms.
- Mild per-band modulation-depth DNR (max 6–8 dB attenuation in steady noise) for listening-effort relief without metallic speech artefacts.
- Low-level expansion below 35–40 dB SPL to silence mic floor and quiet room hum.

### Processing to defer or offload

- On-ear neural speech enhancement (DNN): ADAU1787 28-bit SigmaDSP (50 MIPS, ~1,024 instructions/sample @ 48 kHz) lacks MAC/SRAM capacity for neural nets; save for Stage 3 (Cortex-M55 + Ethos-U55 or closed-dome phone-tethered LE Audio mode). Conventional STFT and edge-DNN processing, including frame, hop and lookahead, takes 16–32 ms, so beamforming with DNN post-filtering is deferred to a future NPU or a closed-dome tethered mode.
- Wireless 4-mic binaural beamforming over BLE: Kumar et al. (2023) found weak real-world advantage over bilateral dual-mic beamformers, and BLE transport latency breaks open-fit comb-filtering limits.

## 3. Adaptive feedback cancellation (AFC), entrainment and BTE wind noise

Open and vented RIC domes solve the occlusion effect (talking in a barrel), but the open acoustic path leaks receiver output straight back to the BTE microphones. Without cancellation, the closed loop oscillates whenever open-loop gain reaches 0 dB at a phase multiple of 360°, which defines the Maximum Stable Gain (MSG). Adaptive Feedback Cancellation (AFC) estimates the external feedback impulse response with an adaptive FIR filter and subtracts it from the microphone signal, targeting 10–15+ dB of Added Stable Gain (ASG) in real-world open fittings.

| AFC Strategy | Mechanism | Bias / Entrainment on Tonal Music | Tracking Speed | Solisona Fit (ADAU1787) |
| --- | --- | --- | --- | --- |
| Naive NLMS | Adapts FIR filter directly from receiver output u(n) to error e(n) | Severe: cancels tonal speech/music harmonics, causing metallic chirping and warble | Moderate | Do NOT use bare NLMS |
| PEM-AFC (Prediction-Error Method) | Whitens u(n) and e(n) with an adaptive linear-prediction (AR) pre-filter A(z) before NLMS update | Strongly reduced: breaks autocorrelation of voiced speech and narrowband tones | Moderate–Good | Recommended primary architecture (8–12th order AR + 32–64 tap FIR) |
| Switched PEM with Soft-Clipping (swPEMSC, PMC8395445) | Adds soft-clipping/step-size switching to PEM-AFC during abrupt feedback path changes (e.g., hand/phone near ear) | Low steady-state error + fast howl recovery without excessive tonal distortion | Fast recovery | Best upgrade once base PEM-AFC is profiled in SigmaStudio |
| Frequency Shift / Continuous Probe Noise | Shifts output by 5–15 Hz or injects decorrelating probe noise into forward path | Destroys harmonic pitch relationships in music; audible hiss from probe | Instantaneous | Use ONLY as brief offline calibration chirp, never continuous in Music |

### BTE wind noise and dual-microphone coherence detection

Behind-the-ear microphone ports sit directly in the turbulent boundary layer flowing over the pinna and temple. Wind generates intense, low-frequency pressure fluctuations (<1 kHz, peaking around 100–500 Hz) that can easily exceed 90–100 dB SPL equivalent at the port and overwhelm differential directional microphones (which boost low frequencies by +6 dB/octave to compensate for their natural bass roll-off). Because wind eddies are small and chaotic relative to the Solisona 10–12 mm front–rear microphone spacing, wind turbulence is spatially uncorrelated between MK1 and MK2 (magnitude-squared coherence γ² < 0.35 below 1 kHz), whereas real speech and environmental acoustics remain highly coherent (γ² > 0.75) across that 10–12 mm distance.

### Proposed PEM-AFC and coherence-based wind guard

All parameters in this proposal are **engineering design proposals, not clinically validated settings**.

```c
// Solisona Stage 2 (ADAU1787 @ 48 kHz) — Conceptual PEM-AFC + Wind Guard Loop
// Engineering design proposal; profile tap count against ADAU1787 50 MIPS cap.

// 1. Coherence-based wind detector (sub-band < 1 kHz, MK1 front & MK2 rear, d = 10-12 mm)
float gamma_sq = (P_xy_re * P_xy_re + P_xy_im * P_xy_im) / (P_xx * P_yy + EPS);
bool wind_active = (gamma_sq < 0.35f) && (lf_energy_db > 65.0f);
if (wind_active) {
    beamformer_mode = OMNI_QUIETER_MIC;       // Drop 6 dB/oct differential bass boost
    wind_lf_shelf_db = smooth(-15.0f, 30ms);  // Attenuate < 500 Hz wind, spare 1-4 kHz speech
    afc_step_scale = 0.0f;                    // Freeze AFC during non-stationary wind bursts
}

// 2. PEM-AFC with Tonal-Entrainment Guard (48 kHz or decimated 16 kHz side-branch)
float e_n = mic_in - dot(w_fb, u_buf, L_FB);  // L_FB = 32-64 taps
float e_w = apply_ar_whitener(A_ar, e_n);     // 8-10th order AR pre-filter whitens tones
float u_w = apply_ar_whitener(A_ar, u_out);
float flatness = spectral_flatness_est(e_n);
if (!music_mode && !wind_active && flatness > TONAL_FREEZE_THRESH) {
    float mu = MU_BASE / (norm_sq(u_w_buf) + DELTA_REG);
    nlms_update_constrained(w_fb, u_w_buf, e_w, mu, MAX_NORM_BOUND);
}
```

> **Open-fit calibration.** Run a 1–2 second quiet-room feedback-path initialisation chirp during onboarding (and whenever the user swaps dome size) to seed w_fb and measure the actual MSG ceiling in that ear. Cap NAL-NL2 high-frequency prescription 2–3 dB below measured MSG with AFC active so users never encounter sudden howling when hugging someone or putting on a hat.

## 4. Music fidelity and front-end headroom

Music breaks conventional hearing aids for one primary hardware reason and three DSP reasons. As Marshall Chasin (2012, 2024) demonstrated, conversational speech at 1 metre averages ~65 dB SPL RMS with a ~12 dB crest factor (peaks ~85 dB SPL), whereas live and amplified music routinely reaches 80–95+ dB SPL RMS with an 18 to 20 dB crest factor and produces instantaneous peaks well above 100–115 dB SPL. Traditional 16-bit hearing-aid front ends clip at the microphone or ADC around 96–105 dB SPL; once clipped at the ADC, no downstream compressor or EQ can repair the resulting harsh harmonic distortion.

| Acoustic / DSP Parameter | Speech Program (Daily) | Music Program (Live / Produced) | Evidence Basis |
| --- | --- | --- | --- |
| Typical RMS and Crest Factor | ~65 dB SPL RMS; ~12 dB crest (peaks ~85 dB SPL) | 80–95+ dB SPL RMS; 18 to 20 dB crest (peaks >100–115 dB SPL) | Chasin (2012, Trends in Amp; 2024, AudiologyOnline) |
| Front-End Headroom (Mic AOP + ADC) | ≥105–110 dB SPL peak input sufficient | ≥120–130 dB SPL peak input required BEFORE ADC clipping | Chasin (2012, 2024); Solisona IM73A135V01 has 135 dB SPL AOP |
| Usable Bandwidth | 200 Hz to 6 kHz (speech intelligibility core) | 55 Hz to 8–10 kHz (low-frequency fundamentals and upper harmonics) | Moore (2012); Chasin (2024) (piano middle C = 262 Hz, bass down to ~41–55 Hz) |
| Compression Ratio and Speed | Multiband WDRC (CR 1.5–3:1; attack 5–10 ms, release 50–120 ms) | Produced music (mild–mod loss): near-linear (1.0–1.3:1). Live/wide-DR: slow WDRC (CR ≤1.5–1.7:1, 1–3 wide bands, release 500–1500 ms) | Moore (2012); Holland, Hoog Antink and Puder (2026, arXiv:2610.29613) |
| Adaptive Features (AFC, DNR, Dir, Freq Lowering) | All active (subject to wind/tonality guards) | Omnidirectional mic; AFC adaptation FROZEN/OFF; DNR OFF; frequency lowering OFF | Chasin (2012, 2024); Moore (2012). Disabling them prevents entrainment, noise-misclassification and harmonic shift |

### Compression for produced music and live music

A 2026 finding from Holland, Hoog Antink and Puder (TU Darmstadt / WSA, arXiv:2610.29613) reports that signal dynamics are a first-order determinant of music compression demand. Modern studio-produced music is already heavily mastered and compressed, so under linear gain it fits comfortably inside the residual dynamic range of mild-to-moderate hearing loss profiles without WDRC pumping. Conversely, dynamically rich acoustic or orchestral recordings exceed the residual dynamic range even in moderate loss and benefit from signal-aware, slow-acting, low-ratio compression optimised for audio quality (HAAQI) rather than speech-derived NAL-NL2 ratios.

### Proposed front-end headroom checklist

All parameters in this proposal are **engineering design proposals, not clinically validated settings**.

- Use the IM73A135V01 135 dB SPL AOP: the Solisona Rev A BOM already avoids microphone overload, the main hardware limit for music. However, an analog MEMS mic with 135 dB SPL AOP will still clip the ADAU1787 ADC if the analog PGA gain is set too high.
- Dual-range PGA staging: In Speech mode, set ADAU1787 ADC PGA so 115–120 dB SPL maps to −3 dBFS (maximising quiet-speech SNR). When switching to Music mode, drop the analog PGA by −6 to −12 dB (and compensate digitally post-ADC) so peaks up to 125–130 dB SPL remain linear in the ADC.
- Dedicated Music toggle (manual + optional auto-suggest): Chasin (2024) notes that even commercial classifiers misidentify 70 dB SPL music ~40% of the time; give the wearer a single-tap Music preset in the PWA and on the BTE button.
- Sub-option for Produced vs Live Music: Offer "Music: Linear" (Recorded/Streaming) (CR 1.0–1.2:1, mild HF tilt) and "Music: Live / Acoustic" (slow 2-band WDRC, CR 1.5:1, release 1000 ms, soft MPO).

## 5. Proposed DSP parameters by operating mode

**All three operating profiles are engineering design proposals, not clinically validated settings.** Every stage requires the following audio DSP invariants: no hardcoded sample rates, per-sample smoothed parameter transitions, aligned parallel paths, and verified coupler MPO limits.

### Daily speech-in-noise

| Signal Chain Stage | Hardware Core | Proposed Parameter Contract | Clinical / DSP Rationale |
| --- | --- | --- | --- |
| 1. Analog Front-End and ADC | IM73A135V01 → ADAU1787 ADC | 48 kHz sample rate; PGA staged so 120 dB SPL maps to −3 dBFS; HPF @ 80 Hz (2nd-order ZDF-SVF) | Removes DC/handling rumble while preserving 100+ dB linear input range. |
| 2. Wind-Noise Detector | ADAU1787 SigmaDSP | Front–rear (10–12 mm) sub-band coherence < 1 kHz; threshold γ² < 0.35 triggers smooth −12 to −18 dB LF shelf + switch to quieter mic | Wind turbulence is spatially uncorrelated across 10–12 mm; speech remains highly coherent below 1 kHz. |
| 3. Dual-Mic Beamformer | ADAU1787 SigmaDSP | Calibrated differential cardioid/hypercardioid with adaptive rear-hemisphere null (constrained NLMS, freeze in wind) | Provides true acoustic SNR improvement (+3 to +6 dB DI) at <0.5 ms added latency. |
| 4. Feedback Cancellation | ADAU1787 SigmaDSP | PEM-AFC (10th-order AR pre-filter + 32–64 tap constrained NLMS, 48 kHz or decimated 16 kHz) with tonal-entrainment freeze guard | Targets 10–15 dB Added Stable Gain (ASG) for open/vented domes without chirping on speech harmonics. |
| 5. WDRC + Low-Level Expansion | ADAU1787 SigmaDSP | 4–8 band NAL-NL2 target; expansion below 35–40 dB SPL (ratio 0.5:1); attack 5–10 ms, release 50–120 ms | Suppresses mic/room hiss without sacrificing soft speech audibility at 50–55 dB SPL. |
| 6. Output Limiter (MPO) | ADAU1787 FastDSP | Fast peak/RMS limiter capped to user LDL (mandatory IEC 711 coupler verification prior to ear use) | Hard safety ceiling against sudden loud transients with sub-millisecond response. |

### Music with high headroom

| Signal Chain Stage | Hardware Core | Proposed Parameter Contract | Clinical / DSP Rationale |
| --- | --- | --- | --- |
| 1. Analog Front-End and ADC | IM73A135V01 → ADAU1787 ADC | 48 kHz; PGA backed off −6 to −12 dB vs speech mode (peak input ceiling ≥120–125 dB SPL); HPF @ 50–55 Hz | Prevents front-end ADC clipping on 18 to 20 dB music crest factors (>100–115 dB SPL peaks) and preserves bass fundamentals. |
| 2. Microphone Mode | ADAU1787 SigmaDSP | Omnidirectional (front mic only, matched to open-ear pinna cueing); wind detector relaxed | Preserves natural spatial envelopment and flat low-frequency response (cardioids roll off bass by 6 dB/octave). |
| 3. Feedback Cancellation | ADAU1787 SigmaDSP | Adaptation FROZEN (static filter coefficients locked from prior speech calibration) or OFF | Eliminates tonal entrainment (chirping, pitch warble, harmonic cancellation) on sustained musical notes. |
| 4. Noise Reduction and Freq. Lowering | ADAU1787 SigmaDSP | Single-mic DNR OFF; frequency lowering OFF; low-level expansion disabled or lowered to <25 dB SPL | Prevents DNR from misclassifying steady strings/organ as noise and preserves harmonic integer ratios. |
| 5. Music Gain and Compression | ADAU1787 SigmaDSP | Mild–moderate loss + produced music: near-linear (CR 1.0–1.3:1). Live/wide-DR music: slow WDRC (CR ≤1.5–1.7:1, attack 20–50 ms, release 500–1500 ms, 1–3 wide bands) | Preserves musical dynamics and spectral balance; aligns with Moore (2012), Chasin (2012/2024), and Holland et al. (2026). |
| 6. Output Limiter (MPO) | ADAU1787 FastDSP | Soft-knee MPO limiter at LDL (verified on IEC 711 coupler); zero hard digital clipping | Protects cochlea during sudden fortissimo peaks while avoiding harsh odd-order clipping distortion. |

### In-situ calibration and self-fitting

| Signal Chain Stage | Hardware Core | Proposed Parameter Contract | Clinical / DSP Rationale |
| --- | --- | --- | --- |
| 1. Ambient Noise Gate | IM73A135V01 → nRF5340 | Continuous A-weighted and octave-band room noise monitor; pauses tone presentation if ambient >35–40 dBA | Prevents room noise from elevating low-frequency thresholds (ANSI S3.1 booth proxy). |
| 2. Transducer and Coupling Setup | PWA + Knowles RAB-32257-000 | Select dome type (Closed / Vented / Open). Apply empirical LF vent-leakage correction table (<1 kHz, up to +15–30 dB) OR prompt temporary closed dome for test | Addresses the dominant source of in-situ error (<1 kHz vent leakage) identified by Van Eeckhoutte et al. (2024). |
| 3. In-Situ Threshold Sweep | ADAU1787 Tone Gen + nRF5340 | Pulsed pure tones (250–6000 Hz, 5 dB Hughson-Westlake steps) calibrated to RAB-32257-000 coupler RETSPL + RECD average | Establishes baseline audiogram without external clinical audiometer; flags >15 dB interaural asymmetry for clinical referral. |
| 4. Quick LDL Safety Check | ADAU1787 + PWA | Ascending narrowband noise bursts at 500, 1k, 2k, 4k Hz stopped at loud-but-okay to anchor per-band MPO | Prevents recruitment-driven discomfort on day one without needing clinic REM. |
| 5. 2D Self-Adjustment (Goldilocks) | PWA ↔ nRF5340 ↔ ADAU1787 | Live speech playback with 2D pad: Overall Gain (±12 dB) + Spectral Tilt / Brightness (±6 dB/oct around 1 kHz) | Matches De Sousa et al. (2024) and Boothroyd/Mackersie (2018/2021): higher satisfaction and longer daily wear than pure in-situ alone. |
| 6. Guided Remote / Check-In Loop | PWA + Data Logging | Log wear hours, preset usage, and self-adjustment deltas; prompt structured check-in at week 2 and week 6 | 2026 multicentre RCT (Nature Comms) showed structured support yields +9.7 to +12.2 APHAB points over unassisted self-fit. |

## 6. Evidence gaps and bench verification checklist

Verification status as of 31 December 2026.

The component selection has been checked against the Solisona Rev A design. Close the following gaps before any in-ear human trial:

- [x] Rev A hardware BOM includes high-headroom dual analog MEMS mics (Infineon IM73A135V01, 135 dB SPL AOP, 73 dB(A) SNR) at 10–12 mm spacing + ADAU1787 + nRF5340 + Knowles RAB-32257-000. **Status:** Component selection recorded in [hardware/wearable-revA](../hardware/wearable-revA/) BOM ([fab-preview BOM](../hardware/wearable-revA/fab-preview/solisona-wearable-bom.csv)).
- [ ] ADAU1787 SigmaDSP MIPS and memory profiling for simultaneous Differential Beamformer + PEM-AFC (32–64 taps) + 6-band WDRC + Wind Coherence Detector at 48 kHz (≤50 MIPS cap). **Status:** Unverified: must profile in SigmaStudio; may require 16 kHz decimated AFC branch.
- [ ] IEC 711 ear-simulator measurement of hard MPO ceiling, RAB-32257-000 RETSPL calibration, and empirical <1 kHz vent-leakage correction curves for Solisona's chosen open, vented and closed domes. **Status:** Mandatory before any in-ear testing.
- [ ] End-to-end microphone-to-receiver group delay measurement on ADAU1787 Rev A board (target <5 ms in Speech mode, zero phase-inversion between ears). **Status:** Bench verification pending.
- [ ] Analog PGA gain-staging verification on ADAU1787 ADC with IM73A135V01 up to 125 dB SPL (THD < 1% in Music mode). **Status:** Bench acoustic chamber / pistonphone check pending.

## Mapping to the existing Solisona implementation

The integration options in this section are **engineering design proposals, not clinically validated settings**.

| Existing component | Relation to the proposals |
| --- | --- |
| [sim/dsp/](../sim/dsp/) | Use [beamformer.py](../sim/dsp/solisona_dsp/beamformer.py), [feedback.py](../sim/dsp/solisona_dsp/feedback.py), [nfxlms.py](../sim/dsp/solisona_dsp/nfxlms.py), [wdrc.py](../sim/dsp/solisona_dsp/wdrc.py) and [mpo.py](../sim/dsp/solisona_dsp/mpo.py) as starting points for comparing the proposed processing. The current feedback implementation uses NFXLMS; PEM-AFC is still a proposal. [pipeline.py](../sim/dsp/solisona_dsp/pipeline.py) reports simulated latency through `SolisonaDSP.latency_report()`. |
| [app/src/dsp/fitting.ts](../app/src/dsp/fitting.ts) | `fitEar()` computes an NAL-NL2-inspired approximation, not licensed NAL-NL2. It can supply the starting fitting before the proposed 2D Gain and Brightness adjustments. The [acclimatisation blueprint](acclimatisation-and-adaptation.md#mapping-to-the-existing-solisona-architecture) describes how to apply the new-user gain ramp once. |
| [BLE GATT specification](ble-gatt-spec.md) | `0x0002` carries presets, beamformer mode, feedback suppressor on/off, volume trim and tone tilt. `0x0003` sets the MPO safety ceiling, `0x0004` carries the 8-band WDRC fitting table, and `0x0008` controls wind-noise and other comfort features. The proposed ±12 dB gain and ±6 dB/octave brightness controls do not match the existing volume trim and tone tilt definitions exactly; check the ranges before mapping them. |
| [Architecture](architecture.md#dsp-signal-chain) | The current latency target is under 6 to 8 ms, with a high-pass filter at about 100 Hz. The proposals tighten the open-fit target to under 5 ms and use an 80 Hz high-pass for speech and 50 to 55 Hz for music. The current architecture diagram places feedback cancellation after WDRC, whereas the daily proposal lists feedback cancellation before WDRC; settle the order when porting the chain. |

### Values to resolve before implementation

Some of the research notes give different ranges in different sections; every range is retained above. Choose and verify one set before implementing the proposals; any choice remains an **engineering design proposal, not a clinically validated setting**.

- Speech-mode ADC staging: the daily profile maps 120 dB SPL to −3 dBFS, while the music proposal gives 115 to 120 dB SPL.
- WDRC band count: the daily profile specifies 4 to 8 bands, the architecture diagram and MIPS checklist specify 6 bands, and GATT `0x0004` carries 8 bands.
- PEM-AFC whitening filter order: the comparison table gives order 8 to 12, the daily profile gives order 10, and the pseudocode gives order 8 to 10.
- Produced-music compression: the music profile and comparison table give 1.0 to 1.3:1, while the suggested linear music sub-option gives 1.0 to 1.2:1.
- Microphone and DSP input headroom: music requires at least 120 to 130 dB SPL peak input before ADC clipping; the other stated targets are at least 120 to 125 dB SPL and up to 125 to 130 dB SPL. The bench test measures THD up to 125 dB SPL.
- Beamforming with DNN latency: the processing comparison gives 8 to 25 ms, while the latency comparison gives 16 to 32 ms for conventional STFT and edge-DNN processing.
- Interaural asymmetry: the in-situ threshold sweep flags differences above 15 dB, and the calibration anchor specifies differences above 15 dB at two or more frequencies.
- Wind detector: the pseudocode specifies behaviour when wind is active but omits the actions that restore normal processing when wind stops. It also describes the low-frequency attenuation as −15 dB, within the daily profile's −12 to −18 dB range.
- Music control: the music proposal includes a BTE button. The sealed-shell design relies on IMU tap gestures; see [shell controls](ble-gatt-spec.md#8-shell-controls-on-rev-a3--rev-b).

## 7. References

1. <a id="ref-1"></a>De Sousa et al. (2023): Effectiveness of an OTC Self-Fitting Hearing Aid Compared With an Audiologist-Fitted Hearing Aid: A Randomized Clinical Trial. JAMA Otolaryngology–Head & Neck Surgery (PubMed). 2023. <https://pubmed.ncbi.nlm.nih.gov/37052929/>
2. <a id="ref-2"></a>De Sousa et al. (2024): Comparing Self-Fitting Strategies for Over-the-Counter Hearing Aids: A Crossover Clinical Trial. JAMA Otolaryngology–Head & Neck Surgery (PubMed). 2024. <https://pubmed.ncbi.nlm.nih.gov/39052241/>
3. <a id="ref-3"></a>Van Eeckhoutte et al. (2024): In-situ Audiometry Compared to Conventional Audiometry for Hearing Aid Fitting (Six-Manufacturer RIC Study). Trends in Hearing (PubMed). 2024. <https://pubmed.ncbi.nlm.nih.gov/38835268/>
4. <a id="ref-4"></a>Boothroyd & Mackersie (2018): A Goldilocks Approach to Hearing-Aid Self-Fitting: Ear-Canal Output and Speech Intelligibility Index. Ear and Hearing (PMC). 2018. <https://pmc.ncbi.nlm.nih.gov/articles/PMC6289875/>
5. <a id="ref-5"></a>Boothroyd, Retana & Mackersie (2021): Amplification Self-Adjustment: Controls and Repeatability. Ear and Hearing (PMC). 2021. <https://pmc.ncbi.nlm.nih.gov/articles/PMC9005587/>
6. <a id="ref-6"></a>Multicentre Pragmatic RCT (2026): A Randomized Trial of Supported Versus Self-Fitting Over-the-Counter Hearing Aids in Older Adults (n = 322). Nature Communications (PubMed). 2026. <https://pubmed.ncbi.nlm.nih.gov/43108156/>
7. <a id="ref-7"></a>Lakshmi et al. (2019): A Systematic Review and Meta-Analysis of Digital Noise Reduction Hearing Aids in Adults. Disability and Rehabilitation / PubMed. 2019. <https://pubmed.ncbi.nlm.nih.gov/31502900/>
8. <a id="ref-8"></a>Kumar et al. (2023): Efficacy and Effectiveness of Wireless Binaural Beamforming Technology of Hearing Aids in Improving Speech Perception in Noise. Ear and Hearing (PubMed). 2023. <https://pubmed.ncbi.nlm.nih.gov/37122086/>
9. <a id="ref-9"></a>Beamforming + DNN Clinical Trial (2025/2026): Impact of Deep Neural Network Noise Reduction and Directional Beamforming in SSN and Multitalker Babble. PubMed Central (PMC13180067). 2025. <https://pmc.ncbi.nlm.nih.gov/articles/PMC13180067/>
10. <a id="ref-10"></a>Frontiers in Audiology & Otology (2025): Evaluation of a Deep Neural Network-Based Algorithm (Edge Mode) on Speech Perception in Noise. Frontiers in Audiology and Otology. 2025. <https://www.frontiersin.org/journals/audiology-and-otology/articles/10.3389/fauot.2025.1677482/full>
11. <a id="ref-11"></a>Stone, Moore, Meisenbacher & Derleth (2008): Tolerable Hearing Aid Delays. V. Estimation of Limits for Open Canal Fittings. Ear and Hearing (Ovid). 2008. <https://www.ovid.com/jnls/ear-hearing/fulltext/10.1097/aud.0b013e3181734ef2~tolerable-hearing-aid-delays-v-estimation-of-limits-for-open>
12. <a id="ref-12"></a>Roth et al. (2024): Effect of a Processing Delay Between Direct and Delayed Sound in Simulated Open-Fit Hearing Aids on Speech Intelligibility in Noise. Frontiers in Neuroscience. 2024. <https://www.frontiersin.org/journals/neuroscience/articles/10.3389/fnins.2023.1257720/full>
13. <a id="ref-13"></a>Switched PEM-AFC With Soft-Clipping (2021): A Switched Algorithm for Adaptive Feedback Cancellation Using Pre-Filters in Hearing Aids. Sensors / PubMed Central (PMC8395445). 2021. <https://pmc.ncbi.nlm.nih.gov/articles/PMC8395445/>
14. <a id="ref-14"></a>Lee (2016): Efficiency of a Wind Noise Attenuation Algorithm in Behind-the-Ear Hearing Aids. The Hearing Review. 2016. <https://hearingreview.com/hearing-products/hearing-aids/bte/efficiency-wind-noise-attenuation-algorithm>
15. <a id="ref-15"></a>Chasin (2012): Music and Hearing Aids: An Introduction (Crest Factor, Peak Input Limiting & Front-End Headroom). Trends in Amplification (SAGE). 2012. <https://journals.sagepub.com/doi/10.1177/1084713812468512>
16. <a id="ref-16"></a>Chasin (2024): 20Q: Optimizing Hearing Aid Processing for Music. AudiologyOnline. 2024. <https://www.audiologyonline.com/articles/20q-optimizing-hearing-aid-processing-28684>
17. <a id="ref-17"></a>Holland, Hoog Antink & Puder (2026): Optimized Compressor Parameterization for Produced Music in Hearing Aids. arXiv:2610.29613. 2026. <https://arxiv.org/html/2610.29613v1>
