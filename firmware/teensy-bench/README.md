# Teensy 4.1 bench firmware

Starter sketch for the Stage 1 bench: a Teensy 4.1, a Teensy Audio Shield Rev D, four INMP441 microphones, and two Knowles RAB-32257-000 receivers.

> **Ear safety.** The output starts muted on every boot. Do not put a receiver in an ear until the hard output ceiling (MPO) has been measured with the receiver in an IEC 711 ear simulator and shown to stay below the limit chosen for the fitting. This is a research prototype, not a certified medical device.

## What it does

Each ear runs the same chain:

1. A 100 Hz high-pass on the front and rear microphones.
2. A delay-and-subtract beamformer: the rear microphone is delayed and subtracted from the front microphone. The delay is rounded to whole samples (one sample at 44.1 kHz is 22.7 us), so a fractional-delay filter is still needed for an accurate 30 to 35 us delay.
3. A 6-band filterbank with edges at 100, 500, 1000, 2000, 4000, 6000, and 12000 Hz. Band 0 is a low-pass, the last band a high-pass, and the middle bands are band-passes. The bands are not phase aligned, so their sum is not flat. Treat it as a scaffold.
4. A per-band gain from `leftGainDb` and `rightGainDb`. These are placeholders set to 0 dB until an audiogram is available to compute NAL-NL2 targets. Per-band WDRC compression is not implemented yet.
5. A hard limiter (`AudioEffectWaveshaper`) with a flat ceiling at `LIMIT_CEILING`, a fraction of digital full scale. It is not a calibrated SPL value.
6. An output stage that is muted until the serial `arm` command.

The raw left front microphone signal, taken after the high-pass, can be logged as a 16-bit mono WAV file on a microSD card in the Teensy 4.1 onboard socket.

Adaptive feedback cancellation, WDRC, and mixing of Bluetooth audio are not in this sketch yet. The [Tympan_Library](https://github.com/Tympan/Tympan_Library) (MIT) has hearing-aid blocks that can be used for those.

## Wiring

See the pin and bus map in [docs/architecture.md](../../docs/architecture.md#stage-1-bench-pin-and-bus-map).

| Signal | Teensy 4.1 pin | Left pair (I2S2) | Right pair (I2S1) |
| --- | --- | --- | --- |
| Microphone data | 5 (left), 8 (right) | SD | SD |
| Word select | 3 (left), 20 (right) | WS | WS |
| Bit clock | 4 (left), 21 (right) | SCK | SCK |
| Channel select | | Front L/R to GND, rear L/R to 3.3 V | Front L/R to GND, rear L/R to 3.3 V |
| Power | 3.3 V, GND | VDD, GND | VDD, GND |

The Audio Shield stacks on the Teensy 4.1 and uses pins 7, 8, 18, 19, 20, 21, and 23.

## Build

With Arduino IDE: install Teensyduino, open `teensy-bench.ino`, select Tools > Board > Teensy 4.1, and upload.

With arduino-cli and the Teensy core:

```bash
arduino-cli core install teensy:avr --additional-urls https://www.pjrc.com/teensy/package_teensy_index.json
arduino-cli compile --fqbn teensy:avr:teensy41 firmware/teensy-bench
```

The sketch uses only libraries bundled with Teensyduino (Audio, SD, Wire, SPI, SerialFlash). It compiled for Teensy 4.1 with Teensy core 1.62.0 without warnings on 27 December 2026. It has not been run on hardware.

## Serial commands

Open the serial monitor at 115200 baud.

| Command | Action |
| --- | --- |
| `arm` | Enable receiver output. Only after the IEC 711 MPO check. |
| `mute` | Mute receiver output. |
| `log` | Start raw WAV logging to the next free `RAWnnn.WAV`. |
| `stop` | Stop logging and write the WAV header sizes. |
| `?` | Show help. |

Once a second the sketch prints the output state, left and right output peaks, the limiter ceiling, logging state, processor usage, and peak audio memory use.
