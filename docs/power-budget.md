# Power budget

Per-ear estimates for the Stage 2 wearable. These figures come from datasheet typical values and design assumptions. None of them has been measured on hardware yet.

## Baseline budget

The baseline uses the ADAU1787 at its typical stereo ANC consumption and keeps the nRF5340 in a light connected state.

| Load (1.8 V rail unless noted) | Hearing-aid mode | Active mode (calls, music, raw TX) |
| --- | --- | --- |
| ADAU1787 DSP and codec | ~11.1 mW | ~11.1 mW |
| 2x IM73A135 MEMS microphones | ~0.6 mW | ~0.6 mW |
| Knowles RAB receiver drive | ~2.0 mW | ~3.0 mW |
| nRF5340 | ~1.5 mW | ~18.0 mW |
| **Subtotal at loads** | **~15.2 mW** | **~32.7 mW** |
| **With ~80% regulator efficiency and 20% margin** | **~22.8 mW** | **~49.0 mW** |

The 11.1 mW for the ADAU1787 is the datasheet figure for typical stereo ANC settings (11.079 mW), which run four ADCs and two DACs at high sample rates.

Baseline runtime estimates, using datasheet capacity derated for usable energy:

| Battery | Usable energy | Hearing-aid mode |
| --- | --- | --- |
| Size 13 zinc-air | ~300 mAh at 1.4 V, ~336 mWh usable | ~14-15 h |
| Varta CP1254 A4 Li-ion | 70 mAh nom / 77 mAh typ at 3.7 V (4.30 V charge), ~220 mWh nom (~242 mWh typ) usable | ~9.8 h nom (~10.8 h typ), or ~8–9 h with 2 h of calls or music |

## Optimisations

1. **Run the ADAU1787 for one ear only.** Each ear needs two ADCs and one DAC, and speech processing needs a sample rate of about 16 to 24 kHz. Powering down unused channels and using the chip's power-saving settings should bring the DSP and codec down to roughly 5 to 7 mW. This is the largest single saving, and it needs to be confirmed against the datasheet power tables for the chosen configuration.
2. **Use nano-quiescent buck converters instead of LDOs on the digital rails.** An LDO dropping 3.7 V to 1.8 V, or 1.8 V to 0.9 V, wastes much of the energy as heat. Buck converters such as the TI TPS62840, which are efficient at milliamp loads, save an estimated 15 to 20%. An LDO stays on the small analog microphone supply.
3. **Let the nRF5340 sleep between events.** Outside calls and streaming, keep it in System ON sleep (about 5 uA between events) with a BLE connection interval of 200 to 500 ms. Its average draw then drops from about 1.5 mW to about 0.2 mW, and it still wakes for a call or an app change.
4. **Size the battery to the shell.** Size 675 zinc-air holds about 600 mAh, roughly twice a Size 13, and copes better with radio peak currents. A 100 to 130 mAh Li-ion pouch along the shell spine holds about 43 to 86% more than the 70 mAh nominal coin cell.
5. **Run heavy features only when needed.** The second microphone for beamforming and raw PCM recording can be switched on from the phone app or a shell control instead of running all day.

## Optimised budget

With the optimisations above, the target total system draw in hearing-aid mode is about **10 to 11 mW** per ear, measured at the battery.

| Load | Target in hearing-aid mode |
| --- | --- |
| ADAU1787, mono, power-saving configuration | ~5-7 mW |
| 2x MEMS microphones | ~0.6 mW |
| Receiver drive | ~2.0 mW |
| nRF5340, sleeping between events | ~0.2 mW |
| Regulator losses and margin | included in the ~10-11 mW total |

## Runtime estimates (optimised, per ear)

| Battery | Hearing-aid mode | With 2 h of calls or music |
| --- | --- | --- |
| Size 13 zinc-air (~336 mWh usable) | ~30 h (~2.5 days of 12 h wear) | Not recommended for long streaming |
| Size 675 zinc-air (~600 mAh) | ~60 h (~5 days of 12 h wear) | Not recommended for long streaming |
| Varta CP1254 A4 Li-ion coin cell (70 mAh nom / 77 mAh typ, ~220–242 mWh usable) | ~18.8–20.6 h | ~14–16 h |
| 120 mAh Li-ion pouch | ~30+ h | ~22-25 h |

Runtime is usable energy divided by average power. For example, 336 mWh / 11 mW is about 30.5 h.

## Battery notes

- Zinc-air cells are activated by removing a tab and take in air through holes in the cell. The battery door needs an air path.
- Zinc-air voltage falls from about 1.45 V toward 0.9 V. The boost converter must keep the rails regulated across that range and under load steps.
- Zinc-air internal resistance causes voltage sag during radio bursts. A bulk capacitor on the cell side can help with short peaks, but sustained streaming is better served by Li-ion.
- Li-ion sleds need a charger, cell protection, and a low-battery cutoff that leads into the SafeMute state described in [architecture.md](architecture.md).
- With a modular battery bay, a Li-ion sled can be the daily battery and a zinc-air door the travel backup.

## Measurements to make

- ADAU1787 current in a mono, 16 to 24 kHz configuration, from the evaluation board or the first custom board.
- nRF5340 average current with the planned connection interval and with LE Audio streaming.
- Zinc-air voltage under nRF5340 transmit bursts, for Size 13 and Size 675.
- Regulator efficiency at the actual load currents.
