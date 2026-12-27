# ADR-003: Binaural LE Audio and raw audio recording

## Status

Accepted

## Date

2026-12-27

## Context

The two ears have to work together: volume and program changes on one side should apply to the other, and streamed audio should stay in sync between them.

Stefan also wants the aids to work as earphones and handle phone calls tethered to a phone, and later to transmit audio for recording in raw form.

Bluetooth LE Audio, introduced in the Bluetooth 5.2 core specification, defines a set of profiles for these uses:

- **HAP** (Hearing Access Profile) for hearing-aid functions, including preset and volume control.
- **TMAP** (Telephony and Media Audio Profile) for calls and media streaming.
- **CSIP** (Coordinated Set Identification Profile) for treating the left and right devices as one coordinated set.

LE Audio carries audio with the LC3 codec, which is compressed and lossy. Recordings meant for analysis, fitting research, or later processing should not pass through a lossy codec.

## Decision

Use Bluetooth LE Audio on the nRF5340 for wireless audio and control:

- HAP for hearing-aid control and streamed audio in hearing-aid mode.
- TMAP for phone calls and music.
- CSIP, with the left and right aids as one coordinated set, for binaural synchronisation.

Streamed call and music audio reaches the ADAU1787 over I2S, is mixed with the processed microphone signal, and passes through the same hard MPO limiter as the hearing-aid path, so streamed audio is also shaped by the wearer's prescription and capped at the safe output ceiling.

Provide a separate uncompressed path for raw recording:

- Tap the microphone signal early in the chain, after the high-pass filter and before beamforming and compression.
- Send it as 16-bit, 16 kHz PCM. One channel is 256 kbps, and stereo (both ears, or two microphones) is 512 kbps.
- Transport options: BLE 2M PHY to the phone, USB on the bench, or the Teensy 4.1 onboard microSD card during Stage 1.

Raw recording is off by default and switched on from the phone app or a control on the shell, because it adds radio or storage load and shortens runtime.

## Alternatives considered

### Bluetooth Classic audio (A2DP/HFP)

- Pros: works with every phone.
- Cons: higher power, no hearing-aid profile, and binaural coordination is left to vendor-specific schemes.
- Rejected. Phone support for LE Audio is still growing, which is a risk to track.

### Record the LC3 stream

- Pros: no extra transport.
- Cons: LC3 is lossy, so the recording is not raw.
- Rejected for raw recording. It could still be offered as a lower-bandwidth compressed recording mode.

### Proprietary 2.4 GHz link for raw audio

- Pros: can be tuned for throughput.
- Cons: needs a receiver dongle, and duplicates what BLE 2M PHY and USB already provide.
- Rejected for now.

## Consequences

- Firmware on the nRF5340 needs the nRF Connect SDK with LE Audio support (HAP, TMAP, CSIP).
- The phone app must handle a second, uncompressed data stream alongside LE Audio.
- Sustained raw streaming keeps the radio active, which raises power draw. The runtime estimates in [the power budget](../power-budget.md) treat streaming as an active mode.
- Whether 512 kbps stereo PCM is reliable over BLE 2M PHY in practice, next to the head, has to be measured on the nRF5340 Audio DK.
- Raw recordings of conversations are personal data. Consent and storage rules for recordings need to be settled before that feature is released.
