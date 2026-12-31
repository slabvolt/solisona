# First-time hearing aid discomfort, brain adaptation and acclimatisation DSP

A primary-source research report for Solisona: why new hearing aid users feel discomfort, how the auditory brain adapts from day 1 to year 2 and beyond, what commercial adaptation managers do, and a parameterised acclimatisation and long-term-health blueprint.

## Contents

- [Summary of findings](#summary-of-findings)
- [1. Epidemiology and taxonomy of first-time discomfort](#1-epidemiology-and-taxonomy-of-first-time-discomfort)
- [2. Peripheral and psychoacoustic mechanisms](#2-peripheral-and-psychoacoustic-mechanisms)
- [3. Neurobiology and time course, day 1 to month 24](#3-neurobiology-and-time-course-day-1-to-month-24)
- [4. Prescriptive targets and commercial adaptation managers](#4-prescriptive-targets-and-commercial-adaptation-managers)
- [5. DSP and self-fitting evidence for reducing early irritation](#5-dsp-and-self-fitting-evidence-for-reducing-early-irritation)
- [6. Long-term and prolonged-use effects (months to years)](#6-long-term-and-prolonged-use-effects-months-to-years)
- [7. Engineering blueprint for Solisona](#7-engineering-blueprint-for-solisona)
- [Evidence gaps](#evidence-gaps)
- [Corrections to earlier notes](#corrections-to-earlier-notes)
- [References](#references)

## Summary of findings

First-time discomfort is not one effect. It is a mix of restored high-frequency and low-level sound feeling harsh, loudness recruitment, occlusion of the wearer's own voice, comb-filtering from processing delay in open fittings, physical fit problems, and the listening effort of decoding a newly amplified world. The reasons people stop wearing aids cluster around "does not help / too much background noise" and "fit and comfort" (McCormack & Fortnum 2013). In Welsh national survey data about 20% of adults who had tried an aid did not use it at all (Dillon et al. 2020), and a 2023 meta-analysis put pooled non-use at about 38%, with very high heterogeneity (Marcos-Alonso et al. 2023).

The brain does adapt, but on different clocks and with uneven behavioural pay-off. Brainstem gain shifts within about 5 days (Munro & Merrett 2013). Cortical detection (N1) changes by 2 weeks, cortical integration (P2) in quiet from about 6 weeks, and P2 in noise only at 24 weeks (Karawani et al. 2022). Behavioural speech-in-noise acclimatisation is real in some studies (about 2 dB SNR over 4 weeks in Wright & Gagné 2021) but absent in well-controlled ones (Dawes et al. 2013, 2014; Humes 2026). The 2025 registered systematic review of 25 controlled studies concluded that effects, where present, are modest and most likely in the first 3 to 12 weeks (Wentzel et al. 2025).

For engineering, the strongest levers are: start below full target only for new users with more than mild loss, ramp on logged wear hours, keep the output ceiling tied to measured loudness discomfort and safety limits, use expansion to tame low-level noise, fix occlusion mechanically rather than with bass cuts, and keep open-fit latency low (about 5 to 6 ms was "just acceptable" in Stone et al. 2008; 0.5 ms beat 5 and 10 ms in Súsonnudóttir et al. 2026). Over months and years, the evidence supports benefit for communication and hearing-related quality of life, a cognitive benefit only in higher-risk older adults (ACHIEVE), and a small set of chronic physical risks that reminders and hygiene features can address.

> **How to read the numbers.** Every figure below comes from the cited source. Where a value is a design proposal for Solisona rather than a published finding, it is labelled as a proposal. Solisona is a research project, not a certified medical device, and its own safety rules require the MPO ceiling to be measured on an IEC 711 ear simulator before in-ear use.

## 1. Epidemiology and taxonomy of first-time discomfort

McCormack & Fortnum (2013) scoped 10 studies of people already fitted with at least one aid. Non-use among fitted people ranged from 4.7% to 24% across studies. The most important reasons were hearing aid value (not enough benefit, difficulty in noise, poor sound quality) and fit and comfort. Dillon et al. (2020), using Welsh national household surveys from 2004 to 2018, estimated that about 20% of adults do not use their aids at all, about 30% use them some of the time and about 50% most of the time. Marcos-Alonso et al. (2023) pooled 21 studies (12,696 people): prevalence of use 0.623 (95% CI 0.531 to 0.714), so about 38% non-use, with the most common causes of rejection being lack of perceived benefit and discomfort. They rated the evidence quality low because of heterogeneity.

| Complaint (from McCormack & Fortnum 2013 unless noted) | Share reporting it, by study | Category |
| --- | --- | --- |
| Background noise / noisy situations | 22% to 52% (5 studies) | Auditory |
| Does not help / poor benefit | 15.6% to 30% (7 studies) | Auditory / value |
| Poor sound quality | 6.3% and 12.7% (2 studies) | Auditory |
| Too loud | 2.9% (Kochkin 2000) | Auditory |
| Uncomfortable | 5.1% to 28.1% (8 studies) | Physical |
| Side effects (rashes, itching, pain) | 10.9% and 18.5% (Bertoli 2009; Kochkin 2000) | Physical |
| Difficulty inserting the earmould / need help putting aid in | 1.4% to 42% (5 studies) | Handling |
| Moderate to severe own-voice problems | 17.6% of first-time and 18.8% of experienced users (Hengen et al. 2025) | Auditory (occlusion, own voice) |

The Hengen et al. (2025) row matters: own-voice problems were about as common in experienced users as in first-time users, which fits the view that occlusion and own-voice complaints do not simply fade with time.

| Complaint | Usually self-resolves with adaptation? | Primary remedy |
| --- | --- | --- |
| Everyday sounds (paper, water, cutlery) feel harsh or too loud | Partly. Brainstem and loudness adaptation occur over days to weeks, but aided listeners still show steeper loudness growth (Schwarz et al. 2026) | Lower starting gain for new users with more than mild loss; expansion; transient control; gradual ramp |
| Loud sounds uncomfortable | Partly, via loudness adaptation | Set MPO from measured LDL; compression limiting |
| Own voice boomy or hollow (occlusion) | No good evidence it resolves; similar rates in experienced users | Open dome or larger vent, deeper seal into the bony canal; do not rely on broad bass cuts |
| Metallic, hollow or echoing sound in open fits | Not an adaptation problem | Reduce processing delay; check vent and gain balance |
| Soreness, pressure points, itching | Mild awareness can settle; pain, rash or discharge does not | Change dome or earmould size or material; refer if persistent |
| Listening fatigue | Often eases as processing becomes more automatic, but noise still raises effort in experienced users (Lander & Roup 2026) | Noise management, counselling, realistic expectations |
| Background noise annoyance | Limited. Amplification raises annoyance toward normal-hearing levels (Palmer et al. 2006) | Directional microphones, noise reduction, counselling |

## 2. Peripheral and psychoacoustic mechanisms

**Recruitment.** Loss of outer hair cell function compresses the usable dynamic range, so loudness grows steeply above threshold. Schwarz et al. (2026) measured steeper loudness functions in aided hearing-impaired listeners, particularly for low-to-moderate level sounds above 1 kHz, and concluded that hearing aids fail to fully restore normal loudness growth above a certain degree of threshold loss. This is why restored soft, high-frequency sounds can feel intrusive.

**Occlusion.** When the canal is sealed, bone-conducted and tissue-conducted vibration of the cartilaginous canal wall can no longer escape, raising low-frequency sound pressure at the eardrum. Chung (2004) summarises that the effect is most prominent below 500 Hz and that, with no vent, the low-frequency energy of vowels can be 20 to 30 dB louder than in the open ear. The cartilaginous outer part of the canal (about the outer third) vibrates more than the bony inner part, so a seal in the bony canal produces less occlusion (Chung 2004; Winkler et al. 2016). Denk et al. (2023) found that the acoustic mass of the vent is the prime predictor of occlusion, and that where the seal sits also matters. Winkler et al. (2016) report Kuk & Keenan's observation that objective occlusion fell by about 4 dB for each 1 mm increase in vent diameter, and their vent guidance by 500 Hz threshold: open fit at 20 dB HL or less, vents of 3 mm or more for 20 to 30 dB HL, then 0.5 mm smaller per further 10 dB of loss.

**Comb-filtering and delay.** In open and vented fittings, unprocessed sound leaks into the canal and mixes with the delayed processed sound, producing spectral ripples and coloration. Delay tolerance depends on the listening situation:

| Study | Situation | Finding |
| --- | --- | --- |
| Stone & Moore 1999 (Part I) | Own voice, closed mould, simulated loss | Delays likely to become disturbing beyond about 20 ms; longer delays tolerable for moderate to severe loss |
| Stone & Moore 2002 (Part II) | Own voice while speaking, real-time aid | Delay of 25 to 30 ms rated "disturbing" |
| Stone & Moore 2003 (Part III) | Across-frequency delay | 9 ms across-frequency delay significantly more disturbing than 0 ms; about 20 ms rated "disturbing"; VCV identification fell at 15 ms or more |
| Stone et al. 2008 (Part V) | Open canal fittings, external talker | "Just acceptable" disturbance reached at delays of about 5 ms (loss starting at 2 kHz) and 6 ms (starting at 1 kHz) |
| Zhou et al. 2024 | Open tips, envelope-following responses | 0.5 ms delay gave better neural phase locking than 5 or 7 ms; difference larger for milder losses |
| Súsonnudóttir et al. 2026 | Own voice, open-fit RIC prototypes | 0.5 ms preferred over 5 and 10 ms; better tonality and own-voice ratings than 10 ms |

Solisona's architecture targets under 6 to 8 ms microphone-to-receiver latency. The open-fit data suggest that staying at or below about 5 ms, and ideally lower, is the better target for own-voice quality.

**Listening effort and fatigue.** In the Ease of Language Understanding model, degraded input shifts listening from rapid implicit access toward explicit, working-memory-dependent reconstruction (Rönnberg et al. 2019). The Vanderbilt Fatigue Scale for Adults measures listening-related fatigue. Evidence that aids reduce fatigue over time is limited: Wright & Gagné (2021) found speech-in-noise improved in new users but listening effort did not change, and Lander & Roup (2026) found hearing aid use did not significantly reduce effort or fatigue in experienced older users, while background noise clearly increased both.

## 3. Neurobiology and time course, day 1 to month 24

| Window | Level | Evidence | What it means for fitting |
| --- | --- | --- | --- |
| About 5 days | Brainstem | Munro & Merrett 2013: acoustic reflex thresholds rose in the ear fitted with a low-gain aid for 5 days, opposite to deprivation; stimuli reported less loud, but the loudness link was not statistically significant | Early loudness adaptation is plausible within the first week |
| 2 weeks | Cortex, detection | Karawani et al. 2022: N1 amplitude in quiet increased by 2 weeks | Early cortical change precedes behavioural change |
| 6 weeks | Cortex, integration | Karawani et al. 2022: P2 amplitude in quiet increased from 6 weeks | Allow weeks, not days, before judging integration |
| 3 to 12 weeks | Behaviour | Wentzel et al. 2025: most likely period for acclimatisation; Wright & Gagné 2021: about 2 dB SNR over 4 weeks | Most commercial ramps run 4 to 12 weeks |
| 12 weeks | Behaviour and ERP | Dawes et al. 2014: no ERP change; 2% speech gain consistent with test-retest. Dawes et al. 2013: no average improvement in spatial release from masking | Null findings are common |
| 24 weeks | Cortex, noise | Karawani et al. 2022: P2 in noise increased only at 24 weeks; Habicht et al. 2018: about 30% faster sentence-in-noise processing at 24 weeks, no ERP change | Speech-in-noise adaptation may take months |
| 6 months | Cross-modal reorganisation | Glick & Sharma 2020: reversal of visual recruitment of auditory cortex, with gains in speech-in-noise and cognition; Kral & Sharma 2023: cross-modal changes show reversibility when hearing is restored | Consistent daily use matters |
| 13 months to 2 years | Preferred gain | Keidser et al. 2008: gain adaptation in new users with greater loss, not complete at 13 months; NAL-NL2 notes new users are expected to adapt over about 2 years | Long, slow ramps for greater losses |

**Balanced view of behavioural acclimatisation.** The 2025 registered review (Wentzel et al., JSLHR) included 25 controlled studies: of 18 speech-recognition studies, 10 reported acclimatisation, 1 mixed and 7 none; of 8 self-report studies, 3 supported it, 3 were mixed and 2 found none; of 7 electrophysiological studies, 4 reported it and 3 did not. Consistent use and hearing loss severity influenced outcomes; cognition and age did not. Only 16% of studies were rated good quality. Dawes & Munro (2017) found no overall speech-in-noise improvement at 30 days, but a subset with moderate loss wearing aids at least 6 hours a day improved by about 3 dB SNR. Humes (2026, JSLHR; DOI year 2025) reanalysed 111 adults (74 new, 37 experienced) over 12 months and found no group-by-time interaction on eight outcomes. So acclimatisation is plausible and sometimes measurable, but modest and inconsistent. Loudness and electrophysiological adaptation are better supported than large behavioural gains.

Note on the Karawani sample: the abstract reports 17 new users, while the introduction describes 31 older adults drawn from the larger study; the control group (14 people) was tested only at the first and last sessions.

## 4. Prescriptive targets and commercial adaptation managers

| System | Starting point | Ramp duration | Step and gating | User / clinician controls |
| --- | --- | --- | --- | --- |
| NAL-NL2 | New users with 4FA loss above 40 dB HL: gain reduced increasingly, by up to 7 dB for 4FA of 60 dB HL and above. Gender: 1 dB less for females, 1 dB more for males. Bilateral: unilateral fittings get 2 dB more at 40 dB SPL input up to 6 dB more at 90 dB SPL | New users expected to adapt over about 2 years | Managed by device algorithm, trainable feature, or manually | Clinician |
| DSL v5.0a (adult) | Adult targets approximated preferred listening levels within 2.6 dB on average after about 90 days (Polonenko et al. 2010) | No published experience ramp found | Not applicable | Clinician |
| Phonak Auto acclimatization | Clinician sets start level and target gain | Clinician sets duration in days | Not stated in the guides reviewed | Can be paused if the user is satisfied before target (Phonak 2012) |
| Oticon Adaptation Manager | Steps 1, 2 or 3; new users may start at 1 or 2 and move to prescribed gain at 3 | For new users, up to 4 months | Not stated | Clinician |
| Starkey Automatic Experience Manager | Level 1 (Novice) about 75% of target gain; Level 2 (Familiar) about 85%; Level 3 = full target | 2 weeks to 6 months; default 1 month | Gradual, based on usage; days remaining assume 10 h/day wear | Pause, resume, reset; binaural sync |
| Unitron Automatic Adaptation Manager | Proprietary calculation from hearing loss, age and experience | Rates from 5% per week (about 6 weeks) to 5% per 6 months (about 36 months) | 5% steps; one week of use = 70 h (10 h/day) | Adjustable current and end value |
| Signia Acclimatization Manager | New-user level, moving to experienced level | Clinician chooses | Duration assumes 8 to 10 h/day wear | Start, stop, reset |
| Widex, ReSound | Not verified from a primary manufacturer document in this review | Not verified | Not verified | Not verified |

Manufacturer trials are small and industry-run. In Unitron's 5-week evaluation (36 wearers, 16 new), gain rose 5% per week assuming 10 h/day; new wearers' loudness ratings in the booth did not change significantly while clarity tended to improve (Hayes et al. 2012). In Starkey's trial, 15 of 64 participants were first-time users; mean loudness ratings were 5.5 at the start and 5.6 at the end on a 1 to 10 scale, while real-ear measures showed greater audibility at the end (Pederson & Gruhlke 2015). Oticon's first-month study reported that own-voice ratings improved from day 0 to days 14 and 28 (Behrens et al. 2011). These support acceptability of gradual ramps, not superiority over other schedules.

## 5. DSP and self-fitting evidence for reducing early irritation

- **Expansion.** Solisona's simulator already uses a 40 dB SPL expansion threshold with ratio 2. Wise & Zakis (2008) found multi-channel expansion below 55 dB SPL slightly worsened HINT thresholds in quiet (41.8 vs 39.4 dB A without expansion), while 45 dB SPL thresholds did not differ significantly. Keep expansion kneepoints at or below about 40 to 45 dB SPL so soft speech is not removed.
- **Background noise annoyance.** Amplification raises annoyance and aversiveness toward normal-hearing levels (Palmer et al. 2006). Digital noise reduction improved acceptable noise level by 4.2 dB on average without improving HINT scores (Mueller et al. 2006).
- **MPO and LDL.** Mueller & Bentler (2005) found limited, low-level evidence supporting unaided LDLs for selecting maximum real-ear output, and no strong recommendation. Johnson (2017) modelled safe output SPLs and found permanent threshold shift could, on rare occasions, result from output at modern prescriptions; better thresholds lowered the safe output.
- **Transient sounds.** Oticon's fitting guide describes a Sudden Sound Stabilizer, default Medium, adjustable by sound sensitivity and UCL. Independent comparative evidence was not reviewed here.
- **Latency.** See the [delay table in section 2](#2-peripheral-and-psychoacoustic-mechanisms). Open-fit own-voice quality favours the shortest delay.
- **Self-fitting.** Sabin et al. (2020) found self-fitting users chose gain within 1.8 dB overall and 5.6 dB per band of audiologist settings, with better reported sound quality and no difference in benefit or speech-in-noise. De Sousa et al. (2023) found self-fitting OTC aids with remote support gave outcomes at 6 weeks comparable to audiologist best practice. Zheng et al. (2026) found no significant benefit differences, but professional fits gave higher real-ear gain and output at 2 kHz. Benecke & Whitmer reported self-adjustment reliability of median 2.8 dB, with patterns of added bass, overall gain reduction, or staying near prescription.

## 6. Long-term and prolonged-use effects (months to years)

**Cognition and neural effects.** ACHIEVE (Lin et al. 2023) randomised 977 adults aged 70 to 84. Over 3 years, cognitive change did not differ between hearing intervention and health education in the total cohort (difference 0.002 SD, p = 0.96). A prespecified analysis found the effect differed between the higher-risk ARIC cohort and the healthier de novo cohort, suggesting benefit in older adults at increased risk of decline. ACHIEVE participants in the intervention used aids a mean of 9.3 h/day (Sanchez et al. 2026). The Cochrane review of hearing aids for mild to moderate loss (Ferguson et al. 2026; 16 RCTs, 2,261 participants) found moderate-certainty evidence of large improvements in hearing-specific quality of life and listening ability. Glick & Sharma (2020) found cross-modal reorganisation reversed after 6 months of use.

**Unilateral versus bilateral fitting.** Silman et al. (1984) found speech-recognition scores in the unaided ear worsened relative to the aided ear after 4 to 5 years of monaural use, while binaural users stayed stable; pure-tone thresholds did not change. Neuman (1996) reviewed the evidence as convincing and noted partial reversibility with amplification of the previously unaided ear.

**Auditory safety.** Macrae (1993) measured temporary threshold shift after 4 hours of use in a teenager whose insertion gain was 10 to 20 dB above NAL recommendations; the shift exceeded modelled safety limits up to 2 kHz. Macrae (1994) validated the model in people with severe loss. Johnson (2017) extended this to permanent shift and concluded that limiting output below safe levels should protect against threshold worsening with long-term use. No longitudinal adult study showing threshold deterioration from normally prescribed aids was verified in this review.

**Ear canal and skin.** Orji et al. (2014), in 32 unilateral users, found more canal debris and microorganisms in aided ears, and irritation associated with bacterial and fungal otitis externa. Manchaiah et al. (2015), in 164 cerumen-clinic patients, found no association between aid use and cerumen impaction. Alhussaini et al. (2024) found 91.4% of samples from 150 aided patients with itching grew organisms, mostly bacterial, and duration of use was significant. Sood & Taylor (2004) documented allergic contact dermatitis to methacrylate components of an aid shell. The Cochrane review found adverse-effect evidence on pain very uncertain: one study reported two cases of pain or discomfort. Evidence specific to BTE retroauricular pressure sores was not found in this review.

**Wear behaviour and satisfaction drift.** McCormack & Fortnum (2013) cite evidence that people still using aids after one year tend to remain users. Preferred gain in new users with greater loss was still adapting at 13 months (Keidser et al. 2008). Tinnitus: in a randomised multicentre trial (108 adults), tinnitus distress fell significantly in all groups after fitting, and conventional verified amplification matched or beat notch and pitch-boosted gain while giving better speech benefit (Waechter et al. 2026). Background noise remains a driver of effort and fatigue even in experienced users (Lander & Roup 2026).

| Long-term issue | Evidence direction | Solisona feature |
| --- | --- | --- |
| Cognitive decline | Benefit only in higher-risk older adults (ACHIEVE) | Encourage consistent daily wear; log hours |
| Unaided-ear deprivation | Speech scores decline in unaided ear with monaural use | Default to bilateral fitting where loss is bilateral |
| Over-amplification | TTS with excessive gain; modelled PTS risk | Measured MPO ceiling; dose logging of output level |
| Canal infection and itching | More debris and microbes in aided ears | Cleaning and dome replacement reminders |
| Cerumen impaction | No association found in one retrospective study | Prompt ear check if output or feedback changes |
| Material allergy | Case evidence for methacrylates | Offer alternative dome materials |
| Tinnitus | Distress reduced with conventional amplification | Keep verified gain; optional masker already in comfort features |

## 7. Engineering blueprint for Solisona

> **Engineering design proposals, not clinically validated settings.** This applies to the ramp, every parameter, the onboarding flow, the controller pseudocode, and the mapping to Solisona's existing architecture below.

The values in this section are design proposals grounded in the evidence above, not validated clinical settings. They should be tested in simulation and on the bench before any user study. Current code context: the companion app applies a frequency-shaped new-user offset of −1.5 dB at 250 and 500 Hz, rising to −4.0 dB at 6 and 8 kHz, a fixed −3 dB bilateral summation, expansion at 40 dB SPL with ratio 2, default attack 5 ms and release 80 ms, and MPO between 100 and 110 dB SPL capped at 110 dB SPL.

### Proposed ramp

| Cumulative logged wear hours | 4FA 40 dB HL or less, start 90% | 4FA 41 to 60 dB HL, start 80% | 4FA above 60 dB HL, start 75% |
| --- | --- | --- | --- |
| 0 | 90% | 80% | 75% |
| 70 h | 92.5% | 82.5% | 77.5% |
| 140 h | 95% | 85% | 80% |
| 280 h | 97.5% | 87.5% | 82.5% |
| 560 h | 100% | 90% | 85% |
| 1 120 h | 100% | 95% | 87.5% |
| 2 240 h | 100% | 100% | 90% |
| 4 480 h | 100% | 100% | 95% |
| 7 300 h | 100% | 100% | 100% |

Proposed gain as a percentage of full target against cumulative logged wear hours. The mild group reaches its target at about 560 h. Steps are about 2.5 percentage points per 70 wear hours (about one week at 10 h/day), finer than Unitron's 5% steps. Mild losses start close to target because NAL-NL2 applies no experience reduction at or below 40 dB HL 4FA.

### Proposed parameters

| Parameter | Start (new user) | Progression | End |
| --- | --- | --- | --- |
| Overall gain offset, 4FA ≤ 40 dB HL | About 90% of target | +2.5 points per 70 wear hours | 100% |
| Overall gain offset, 4FA 41 to 60 dB HL | About 80% | +2.5 points per 70 wear hours, then slower after 560 h | 100% by about 2 240 h |
| Overall gain offset, 4FA > 60 dB HL | About 75% (consistent with up to 7 dB NAL-NL2 reduction) | +2.5 points per 70 wear hours, slower later | Up to about 2 years of wear |
| High-frequency tilt (> 2 kHz) | Keep the app's frequency-shaped offset (−3 to −4 dB at 4 to 8 kHz) | Tilt relaxes as overall gain rises | Prescribed response |
| Compression ratio | Prescribed ratio | No change proposed; evidence for ramping ratios was not verified | Prescribed |
| Attack / release | Defaults 5 ms / 80 ms | No change proposed | Defaults |
| Expansion | Kneepoint 40 dB SPL, ratio 2 | Optionally lower kneepoint if user reports hiss | ≤ 45 dB SPL |
| MPO | Measured LDL where available, never above the locked ceiling | Unchanged by acclimatisation | Verified on IEC 711 |
| Latency | Measure full path | Keep at or below about 5 to 6 ms for open fits | As low as feasible |

### Onboarding and complaint flow

```mermaid
flowchart TD
  fit(["Onboarding fit<br/>Audiogram, 4FA band, bilateral flag, dome choice, LDL check"])
  own{"Own voice boomy?"}
  dome["Try more open dome or larger vent<br/>Or deeper seal toward bony canal; recheck feedback margin"]
  ramp["Wear-hour gated ramp<br/>Advance only after logged wear hours"]
  loud{"User reports too loud?"}
  pause["Pause or step back<br/>Hold current level or drop one step"]
  pain{"Pain, rash, discharge?"}
  refer["Stop wear, change coupling, refer<br/>Physical problems are not adaptation problems"]
  done(["Target reached<br/>Long-term health checks continue"])
  fit --> own
  own -->|Yes| dome
  own -->|No| ramp
  dome --> ramp
  ramp --> loud
  loud -->|Yes| pause
  pause -->|Resume| ramp
  loud -->|No| pain
  pain -->|Yes| refer
  pain -->|No| done
```

### Controller and long-term checks

1. **Gate on wear hours.** Count hours the aid is actually worn, as Starkey, Unitron and Signia do with 8 to 10 h/day assumptions.
2. **Give Pause and Step back.** Phonak and Starkey both allow holding the ramp; log every user change.
3. **Separate fit complaints from loudness.** Ask about own voice and physical comfort before changing gain.
4. **Keep MPO independent of the ramp.** The ceiling is a safety limit, not an acclimatisation variable.
5. **Long-term checks.** Periodic recalibration prompt, cleaning and dome reminders, output-dose log, and review of hours worn.

### Controller pseudocode

```text
// Proposal only. Pseudocode for a wear-hour gated acclimatisation controller.
state = { level_pct, wear_hours_at_last_step, paused, target_pct: 100 }
start_pct = fourFA <= 40 ? 90 : (fourFA <= 60 ? 80 : 75)
step_hours = 70          // about one week at 10 h/day
step_pct   = 2.5

on_wear_hour_logged():
  if paused: return
  if wear_hours - state.wear_hours_at_last_step >= step_hours:
    state.level_pct = min(state.target_pct, state.level_pct + step_pct)
    state.wear_hours_at_last_step = wear_hours
    apply_gain_offset(state.level_pct)   // smoothed per sample, no zipper noise

on_user_pause():      state.paused = true
on_user_resume():     state.paused = false
on_user_step_back():  state.level_pct = max(start_pct, state.level_pct - step_pct)
// MPO ceiling is never modified by this controller.
```

The pseudocode always uses a fixed step of 2.5 percentage points per 70 wear hours. The ramp table above slows the progression for moderate and greater losses after 560 h. An implementation would need to reconcile the two schedules. The pause branch also leaves the recorded wear-hour timestamp unchanged, so the effect of time spent paused on the next step needs to be decided.

### Mapping to the existing Solisona architecture

The changes in this subsection are also **engineering design proposals, not clinically validated settings**. The wear-hour acclimatisation controller is not implemented yet.

| Component | Current behaviour | Proposed use for acclimatisation |
| --- | --- | --- |
| [sim/dsp/](../sim/dsp/README.md) | [audiogram.py](../sim/dsp/solisona_dsp/audiogram.py) calculates a fitting. [wdrc.py](../sim/dsp/solisona_dsp/wdrc.py) applies per-band WDRC and expansion in `gain_for_level()` and `WDRC`, and [mpo.py](../sim/dsp/solisona_dsp/mpo.py) applies the final `MPOLimiter`. | Test the ramp for all three loss bands in simulation first. Check the reduced gain, high-frequency tilt and expansion below 40 dB SPL, and check that the output never exceeds the MPO at any step. Use `SolisonaDSP.latency_report()` in [pipeline.py](../sim/dsp/solisona_dsp/pipeline.py) for simulated filter delay, and recheck feedback with [feedback.py](../sim/dsp/solisona_dsp/feedback.py) after changing the dome or vent. |
| [app/src/dsp/fitting.ts](../app/src/dsp/fitting.ts) | `fitEar()` computes an open NAL-NL2-inspired approximation, not licensed NAL-NL2. `NEW_USER_OFFSET_DB` is a fixed offset for new users, and bilateral fittings use a fixed 3 dB summation difference. Per-band MPO from `bandMpo()` is between 100 and 110 dB SPL. | Calculate the full target with `experience: "experienced"`, then derive the reduced starting gain and subsequent steps from that target, so the existing new-user offset is not applied twice. Use the four-frequency average to choose the starting level; [audiogram.ts](../app/src/dsp/audiogram.ts) already provides `computePta4()`. Relax the high-frequency tilt as gain rises. Keep the compression ratios and the default attack and release times unchanged. |
| GATT `0x0004` 8-Band WDRC Fitting Table | Carries per-band `gain_50`, `gain_65`, `gain_80`, compression ratio, attack, release and `band_mpo`, plus one `expansion_threshold` for the whole table. The expansion ratio is fixed in firmware for protocol version 1. Generated by `fittingToWire()`. | Send each ramp step by updating the three gain fields and leaving `band_mpo` unchanged. Apply the expansion kneepoint through `expansion_threshold`; an independently adjustable kneepoint or ratio for each band would need a protocol change. |
| GATT `0x0008` Comfort Features | Carries wind-noise handling (`wind_mode`), gentle own-voice compensation (`own_voice`), the pre-MPO tinnitus masker (`masker_mode`, `masker_level`), tap actions, and a status byte with an own-voice-detected bit. | Read the own-voice status when asking about own-voice complaints before changing gain. If the user's voice sounds boomy or hollow, first suggest a more open dome or a larger vent, treating gentle own-voice compensation as supplementary. Keep the optional masker below the same MPO. |
| MPO and LDL check | [app/src/dsp/mpo.ts](../app/src/dsp/mpo.ts) and GATT `0x0003` MPO Safety Ceiling control the separate broadband ceiling. The applied ceiling is the lower of the user ceiling and the lowest per-band MPO. | At onboarding, record measured LDL where available and set the MPO no higher than that level or the existing locked ceiling, then verify on an IEC 711 ear simulator. The acclimatisation controller never writes to `0x0003` and never changes `band_mpo`. |
| ADAU1787 | Runs the live audio path: beamforming, filterbank, WDRC, feedback cancellation, mixing and the hard MPO limiter. The ADAU1787 DSP program and boot image are still pending. | Apply smoothed per-sample gain changes in the audio path to avoid zipper noise. Keep expansion in the WDRC bands and keep the final limiter independent of the ramp. Measure the full microphone-to-receiver path on hardware, aiming for about 5 ms or less in open fittings. |
| nRF5340 | Handles Bluetooth and control, applies fitting tables to the ADAU1787 over I²C, and can persist fitting tables to nRF5340 NVS. See the [nRF5340 firmware](../firmware/nrf5340-wearable/README.md). | Count only time the aid is actually worn, and persist the wear-hour count, ramp level, pause state and user changes across battery swaps and restarts. It would then send ramp updates to the ADAU1787 when the phone is disconnected. |

See [ble-gatt-spec.md](ble-gatt-spec.md), [architecture.md](architecture.md) and the [roadmap](../ROADMAP.md). Neither `0x0004` nor `0x0008` currently carries wear hours, ramp state, Pause, Step back or LDL values. Adding those controls would need a protocol extension or local storage in the companion app profile ([profile.ts](../app/src/dsp/profile.ts)); this document does not assign new fields. Output-dose logging could use the post-MPO signal described in [in-ear-signal-recording.md](in-ear-signal-recording.md).

## Evidence gaps

- Widex and ReSound adaptation-manager parameters were not verified from a primary manufacturer document in this review. No published experience ramp was found for adult DSL v5.0a, and the Phonak and Oticon guides reviewed did not state their step size or gating.
- Manufacturer trials of adaptation managers are small and industry-run. They support the acceptability of gradual ramps, not superiority over other schedules. Only 16% of the studies in Wentzel et al. (2025) were rated good quality.
- Independent comparative evidence for transient-sound control was not reviewed. Evidence for ramping compression ratios was not verified. The evidence supporting unaided LDLs for selecting maximum real-ear output is limited and low-level (Mueller & Bentler 2005).
- No longitudinal adult study showing threshold deterioration from normally prescribed aids was verified. Evidence specific to BTE retroauricular pressure sores was not found, and the Cochrane review found evidence on pain very uncertain.
- The Karawani et al. (2022) abstract and introduction report different sample descriptions (see [section 3](#3-neurobiology-and-time-course-day-1-to-month-24)).

## Corrections to earlier notes

- The 5-day brainstem study is Munro & Merrett (2013), not Formby/Munro.
- Karawani et al. (2022): P2 in quiet rose from 6 weeks, not 6 to 12 weeks; P2 in noise rose at 24 weeks.
- NAL-NL2 reduces gain for new users with 4FA above 40 dB HL by up to 7 dB at 60 dB HL and above; the bilateral correction runs from 2 dB to 6 dB depending on input level, not a flat value.
- The claim that about two-thirds of new users settle by about 2 months was not verified.
- The reanalysis with null findings is Humes (2026) in JSLHR, DOI dated 2025.

## References

All links were checked against Europe PMC records or the publisher page during this review.

- McCormack A, Fortnum H. Why do people fitted with hearing aids not wear them? Int J Audiol. 2013;52(5):360-368. <https://pmc.ncbi.nlm.nih.gov/articles/PMC3665209/>
- Dillon H, Day J, Bant S, Munro K. Adoption, use and non-use of hearing aids. Int J Audiol. 2020;59:567-573. <https://pubmed.ncbi.nlm.nih.gov/32530329/>
- Marcos-Alonso S, et al. Factors impacting the use or rejection of hearing aids. J Clin Med. 2023;12:4030. <https://pmc.ncbi.nlm.nih.gov/articles/PMC10299666/>
- Mothemela B, et al. Factors influencing hearing aid use, benefit and satisfaction in adults. Int J Audiol. 2024;63:661-674. <https://pubmed.ncbi.nlm.nih.gov/37962300/>
- Hengen J, Hammarström IL, Stenfelt S. Effect of hearing aids on phonation and perceived voice qualities. Trends Hear. 2025;29. <https://pubmed.ncbi.nlm.nih.gov/40025960/>
- Schwarz A, et al. Perceptual distortions in aided hearing-impaired listeners. Trends Hear. 2026;30. <https://pubmed.ncbi.nlm.nih.gov/42664058/>
- Chung K. Challenges and recent developments in hearing aids. Part II. Trends Amplif. 2004;8:125-164. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4111464/>
- Winkler A, Latzel M, Holube I. Open versus closed hearing-aid fittings. Trends Hear. 2016;20. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4765810/>
- Denk F, et al. Occlusion and coupling effects with different earmold designs. Int J Audiol. 2023;62:227-237. <https://pubmed.ncbi.nlm.nih.gov/35254186/>
- Stone MA, Moore BC. Tolerable hearing aid delays. I. Ear Hear. 1999;20:182-192. <https://pubmed.ncbi.nlm.nih.gov/10386846/>
- Stone MA, Moore BC. Tolerable hearing aid delays. II. Ear Hear. 2002;23:325-338. <https://pubmed.ncbi.nlm.nih.gov/12195175/>
- Stone MA, Moore BC. Tolerable hearing aid delays. III. Ear Hear. 2003;24:175-183. <https://pubmed.ncbi.nlm.nih.gov/12677113/>
- Stone MA, Moore BC, Meisenbacher K, Derleth RP. Tolerable hearing aid delays. V. Ear Hear. 2008;29:601-617. <https://pubmed.ncbi.nlm.nih.gov/18469715/>
- Zhou M, et al. Hearing aid delay effects on neural phase locking. Ear Hear. 2024;45:142-150. <https://pubmed.ncbi.nlm.nih.gov/37434283/>
- Súsonnudóttir B, et al. Own-voice perception with different processing delays in open-fit hearing aids. Trends Hear. 2026;30. <https://pubmed.ncbi.nlm.nih.gov/41869839/>
- Rönnberg J, Holmer E, Rudner M. Cognitive hearing science and ease of language understanding. Int J Audiol. 2019;58:247-261. <https://pubmed.ncbi.nlm.nih.gov/30714435/>
- Lander DM, Roup CM. Impact of amplification and noise on subjective cognitive effort and fatigue. Brain Sci. 2026;16:182. <https://pubmed.ncbi.nlm.nih.gov/41750183/>
- Munro KJ, Merrett JF. Brainstem plasticity and modified loudness following short-term use of hearing aids. J Acoust Soc Am. 2013;133:343-349. <https://pubmed.ncbi.nlm.nih.gov/23297907/>
- Karawani H, Jenkins K, Anderson S. Neural plasticity induced by hearing aid use. Front Aging Neurosci. 2022;14:884917. <https://www.frontiersin.org/journals/aging-neuroscience/articles/10.3389/fnagi.2022.884917/full>
- Wentzel C, et al. Auditory acclimatization in new adult hearing aid users: a registered systematic review. J Speech Lang Hear Res. 2025;68:3445-3479. <https://pmc.ncbi.nlm.nih.gov/articles/PMC12263186/>
- Wright D, Gagné JP. Acclimatization to hearing aids by older adults. Ear Hear. 2021;42:193-205. <https://pubmed.ncbi.nlm.nih.gov/32769437/>
- Dawes P, Munro KJ. Auditory distraction and acclimatization to hearing aids. Ear Hear. 2017;38:174-183. <https://pubmed.ncbi.nlm.nih.gov/27564230/>
- Dawes P, Munro KJ, Kalluri S, Edwards B. Unilateral and bilateral hearing aids, spatial release from masking and auditory acclimatization. J Acoust Soc Am. 2013;134:596-606. <https://pubmed.ncbi.nlm.nih.gov/23862834/>
- Dawes P, Munro KJ, Kalluri S, Edwards B. Auditory acclimatization and hearing aids: late auditory evoked potentials and speech recognition. J Acoust Soc Am. 2014;135:3560-3569. <https://pubmed.ncbi.nlm.nih.gov/24907819/>
- Habicht J, Finke M, Neher T. Auditory acclimatization to bilateral hearing aids. Ear Hear. 2018;39:161-171. <https://pubmed.ncbi.nlm.nih.gov/28777230/>
- Humes LE. Reexamination of data on the acclimatization of hearing aid benefit. J Speech Lang Hear Res. 2026;69:1215-1229. <https://pubmed.ncbi.nlm.nih.gov/41610411/>
- Glick HA, Sharma A. Cortical neuroplasticity and cognitive function in early-stage, mild-moderate hearing loss. Front Neurosci. 2020;14:93. <https://pubmed.ncbi.nlm.nih.gov/32132893/>
- Kral A, Sharma A. Crossmodal plasticity in hearing loss. Trends Neurosci. 2023;46:377-393. <https://pubmed.ncbi.nlm.nih.gov/36990952/>
- Keidser G, O'Brien A, Carter L, McLelland M, Yeend I. Variation in preferred gain with experience for hearing-aid users. Int J Audiol. 2008;47:621-635. <https://pubmed.ncbi.nlm.nih.gov/18923984/>
- Keidser G, Dillon H, Carter L, O'Brien A. NAL-NL2 empirical adjustments. Trends Amplif. 2012;16:211-223. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4040825/>
- Polonenko MJ, et al. Fit to targets, preferred listening levels, and self-reported outcomes for the DSL v5.0a prescription for adults. Int J Audiol. 2010;49:550-560. <https://pubmed.ncbi.nlm.nih.gov/20438300/>
- Phonak. auto Akklimatisierung, Kurzinformation. 2012. <https://www.phonak.com/content/dam/phonak/de/evidence-library/white-paper/Fast_Facts_2012_auto_Acclimatization_028-0786.pdf>
- Phonak. Target 9.0 fitting guide. <https://www.phonak.com/content/dam/celum/phonak/local-assets/us/documents/ph-user-guide-target9.0-step-by-step-210x297-029-1324-02-en.pdf.coredownload.pdf>
- Oticon. Fitting guide comprehensive. 2024. <https://p3.aprimocdn.net/dgs/e59b4343-bfa2-49ec-afcb-b10a01580e9d/15500-0265%20-%202024%20-%20Oticon%20Fitting%20Guide%20Comprehensive_Original%20file.pdf>
- Behrens T, Kreisman B, Schilte M, Weile J. Meeting the first-time user challenge. Hearing Review. 2011;18(13):18-29. <https://hearingreview.com/practice-building/practice-management/meeting-the-first-time-user-challenge>
- Pederson C, Gruhlke A. Automatic Experience Manager: acclimatizing new hearing aid users to amplification. Starkey. 2015. <https://order.starkeypro.com/pdfs/technical-papers/Automatic_Experience_Manager.pdf>
- Starkey. QuickTIPS Experience Manager. <https://order.starkeypro.com/pdfs/quicktips/Auto_Experience_Manager.pdf>
- Unitron. TrueFit software instruction guide v3.5. <https://www.unitron.com/content/dam/celum/unitron/01_master-assets/documents/resources/truefit/028-5885-02m_truefit_v3-5_instructiongd_final.pdf.coredownload.pdf>
- Hayes D, Pumford J, Cornelisse L. Evaluation of an automatic adaptation manager. Hearing Review. 2012. <https://hearingreview.com/practice-building/practice-management/evaluation-of-an-automatic-adaptation-manager>
- Signia. Exploring Connexx transcript. <https://www.audiologyonline.com/files/event/37200/37261/transcript-cont-signia-37261-exploringconnexx.pdf>
- Wise CL, Zakis JA. Effects of expansion algorithms on speech reception thresholds. J Am Acad Audiol. 2008;19:147-157. <https://pubmed.ncbi.nlm.nih.gov/18669128/>
- Palmer CV, Bentler R, Mueller HG. Amplification with digital noise reduction and the perception of annoying and aversive sounds. Trends Amplif. 2006;10:95-104. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4111518/>
- Mueller HG, Weber J, Hornsby BW. The effects of digital noise reduction on the acceptance of background noise. Trends Amplif. 2006;10:83-93. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4111517/>
- Mueller HG, Bentler RA. Fitting hearing aids using clinical measures of loudness discomfort levels. J Am Acad Audiol. 2005;16:461-472. <https://pubmed.ncbi.nlm.nih.gov/16295233/>
- Johnson EE. Safety limit warning levels for the avoidance of excessive sound amplification. Int J Audiol. 2017;56:829-836. <https://pubmed.ncbi.nlm.nih.gov/28687060/>
- Macrae JH. Temporary threshold shift caused by hearing aid use. J Speech Hear Res. 1993;36:365-372. <https://pubmed.ncbi.nlm.nih.gov/8487528/>
- Macrae JH. An investigation of temporary threshold shift caused by hearing aid use. J Speech Hear Res. 1994;37:227-237. <https://pubmed.ncbi.nlm.nih.gov/8170126/>
- Sabin AT, Van Tasell DJ, Rabinowitz B, Dhar S. Validation of a self-fitting method for over-the-counter hearing aids. Trends Hear. 2020;24. <https://pmc.ncbi.nlm.nih.gov/articles/PMC7099667/>
- De Sousa KC, et al. Effectiveness of an over-the-counter self-fitting hearing aid compared with an audiologist-fitted hearing aid. JAMA Otolaryngol Head Neck Surg. 2023;149:522-530. <https://pmc.ncbi.nlm.nih.gov/articles/PMC10102918/>
- Zheng Y, Sepanski J, Li L. Self-fit vs professional-fit over-the-counter hearing aids. J Am Acad Audiol. 2026;37:54-71. <https://pubmed.ncbi.nlm.nih.gov/42005980/>
- Lin FR, et al. ACHIEVE: hearing intervention versus health education control to reduce cognitive decline. Lancet. 2023;402:786-797. <https://pubmed.ncbi.nlm.nih.gov/37478886/>
- Sanchez VA, et al. Patient-centered hearing intervention leads to positive outcomes: ACHIEVE. Am J Audiol. 2026;35:634-651. <https://pubmed.ncbi.nlm.nih.gov/42044054/>
- Ferguson MA, et al. Hearing aids for mild to moderate hearing loss in adults. Cochrane Database Syst Rev. 2026;8:CD012023. <https://pubmed.ncbi.nlm.nih.gov/42644645/>
- Silman S, Gelfand SA, Silverman CA. Late-onset auditory deprivation: effects of monaural versus binaural hearing aids. J Acoust Soc Am. 1984;76:1357-1362. <https://pubmed.ncbi.nlm.nih.gov/6512097/>
- Neuman AC. Late-onset auditory deprivation: a review. Ear Hear. 1996;17:3S-13S. <https://pubmed.ncbi.nlm.nih.gov/8807270/>
- Orji FT, Onyero EO, Agbo CE. The clinical implications of ear canal debris in hearing aid users. Pak J Med Sci. 2014;30:483-487. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4048490/>
- Manchaiah V, Arthur J, Williams H. Does hearing aid use increase the likelihood of cerumen impaction? J Audiol Otol. 2015;19:168-171. <https://pmc.ncbi.nlm.nih.gov/articles/PMC4704552/>
- Alhussaini MA, et al. Microbiome in the external auditory canal of hearing aided patients with pruritis. Indian J Otolaryngol Head Neck Surg. 2024;76:5521-5525. <https://pubmed.ncbi.nlm.nih.gov/39559000/>
- Sood A, Taylor JS. Allergic contact dermatitis from hearing aid materials. Dermatitis. 2004;15:48-50. <https://pubmed.ncbi.nlm.nih.gov/15573649/>
- Waechter S, et al. Conventional hearing aid amplification, notch therapy, or increased gain at tinnitus pitch. Int J Audiol. 2026;65:22-45. <https://pubmed.ncbi.nlm.nih.gov/40844813/>
