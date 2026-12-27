/*
 * open-hearing: Teensy 4.1 bench firmware (Stage 1)
 *
 * Hardware
 *   Teensy 4.1 + Teensy Audio Shield Rev D (SGTL5000)
 *   4x INMP441 I2S MEMS microphones, two per ear
 *     Left pair  on I2S2: SD pin 5, LRCLK pin 3, BCLK pin 4
 *     Right pair on I2S1: SD pin 8, shared LRCLK pin 20 and BCLK pin 21 with the shield
 *     Front mic L/R = GND (left slot), rear mic L/R = 3.3 V (right slot)
 *   2x Knowles RAB-32257-000 receivers on the shield headphone output
 *   Optional microSD card in the Teensy 4.1 onboard socket for raw WAV logging
 *
 *   Full wiring: docs/architecture.md, "Stage 1 bench pin and bus map".
 *
 * =====================================================================
 *  EAR SAFETY WARNING
 *  This firmware can drive receivers to levels that can damage hearing.
 *  The output starts MUTED on every boot. Do not place a receiver in an
 *  ear until the hard output ceiling (MPO) has been measured with the
 *  receiver in an IEC 711 ear simulator and shown to stay below the
 *  limit chosen for the fitting. Only then send "arm" over serial.
 *  This is a research prototype, not a certified medical device.
 * =====================================================================
 *
 * Signal chain, per ear:
 *   front mic -> 100 Hz high-pass --+
 *                                  +-> beamformer (front - delayed rear) -> 6-band filterbank
 *   rear mic  -> 100 Hz high-pass -> delay -+                                 -> per-band gain
 *                                                                             -> band sum
 *                                                                             -> hard limiter
 *                                                                             -> output (muted at boot)
 *
 * Licence: AGPL-3.0-or-later
 */

#include <Audio.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <SerialFlash.h>

// ---------------------------------------------------------------------------
// Audio graph
// ---------------------------------------------------------------------------

AudioInputI2S2        leftMics;    // I2S2: left slot = front, right slot = rear
AudioInputI2S         rightMics;   // I2S1 RX: left slot = front, right slot = rear
AudioOutputI2S        receivers;   // I2S1 TX to the SGTL5000 headphone output

AudioFilterBiquad     leftFrontHP, leftRearHP, rightFrontHP, rightRearHP;
AudioEffectDelay      leftRearDelay, rightRearDelay;
AudioMixer4           leftBeam, rightBeam;

const int NUM_BANDS = 6;

AudioFilterBiquad     leftBand[NUM_BANDS];
AudioFilterBiquad     rightBand[NUM_BANDS];
AudioMixer4           leftSumLow, leftSumHigh, leftSum;
AudioMixer4           rightSumLow, rightSumHigh, rightSum;
AudioEffectWaveshaper leftLimiter, rightLimiter;
AudioAmplifier        leftOut, rightOut;

AudioRecordQueue      rawQueue;    // raw left front mic, after the high-pass
AudioAnalyzePeak      leftPeak, rightPeak;

// Left ear
AudioConnection cL0(leftMics, 0, leftFrontHP, 0);
AudioConnection cL1(leftMics, 1, leftRearHP, 0);
AudioConnection cL2(leftRearHP, 0, leftRearDelay, 0);
AudioConnection cL3(leftFrontHP, 0, leftBeam, 0);
AudioConnection cL4(leftRearDelay, 0, leftBeam, 1);
AudioConnection cL5(leftBeam, 0, leftBand[0], 0);
AudioConnection cL6(leftBeam, 0, leftBand[1], 0);
AudioConnection cL7(leftBeam, 0, leftBand[2], 0);
AudioConnection cL8(leftBeam, 0, leftBand[3], 0);
AudioConnection cL9(leftBeam, 0, leftBand[4], 0);
AudioConnection cL10(leftBeam, 0, leftBand[5], 0);
AudioConnection cL11(leftBand[0], 0, leftSumLow, 0);
AudioConnection cL12(leftBand[1], 0, leftSumLow, 1);
AudioConnection cL13(leftBand[2], 0, leftSumLow, 2);
AudioConnection cL14(leftBand[3], 0, leftSumHigh, 0);
AudioConnection cL15(leftBand[4], 0, leftSumHigh, 1);
AudioConnection cL16(leftBand[5], 0, leftSumHigh, 2);
AudioConnection cL17(leftSumLow, 0, leftSum, 0);
AudioConnection cL18(leftSumHigh, 0, leftSum, 1);
AudioConnection cL19(leftSum, 0, leftLimiter, 0);
AudioConnection cL20(leftLimiter, 0, leftOut, 0);
AudioConnection cL21(leftOut, 0, receivers, 0);
AudioConnection cL22(leftLimiter, 0, leftPeak, 0);
AudioConnection cL23(leftFrontHP, 0, rawQueue, 0);

// Right ear
AudioConnection cR0(rightMics, 0, rightFrontHP, 0);
AudioConnection cR1(rightMics, 1, rightRearHP, 0);
AudioConnection cR2(rightRearHP, 0, rightRearDelay, 0);
AudioConnection cR3(rightFrontHP, 0, rightBeam, 0);
AudioConnection cR4(rightRearDelay, 0, rightBeam, 1);
AudioConnection cR5(rightBeam, 0, rightBand[0], 0);
AudioConnection cR6(rightBeam, 0, rightBand[1], 0);
AudioConnection cR7(rightBeam, 0, rightBand[2], 0);
AudioConnection cR8(rightBeam, 0, rightBand[3], 0);
AudioConnection cR9(rightBeam, 0, rightBand[4], 0);
AudioConnection cR10(rightBeam, 0, rightBand[5], 0);
AudioConnection cR11(rightBand[0], 0, rightSumLow, 0);
AudioConnection cR12(rightBand[1], 0, rightSumLow, 1);
AudioConnection cR13(rightBand[2], 0, rightSumLow, 2);
AudioConnection cR14(rightBand[3], 0, rightSumHigh, 0);
AudioConnection cR15(rightBand[4], 0, rightSumHigh, 1);
AudioConnection cR16(rightBand[5], 0, rightSumHigh, 2);
AudioConnection cR17(rightSumLow, 0, rightSum, 0);
AudioConnection cR18(rightSumHigh, 0, rightSum, 1);
AudioConnection cR19(rightSum, 0, rightLimiter, 0);
AudioConnection cR20(rightLimiter, 0, rightOut, 0);
AudioConnection cR21(rightOut, 0, receivers, 1);
AudioConnection cR22(rightLimiter, 0, rightPeak, 0);

AudioControlSGTL5000 codec;

// ---------------------------------------------------------------------------
// Tuning
// ---------------------------------------------------------------------------

const float HIGHPASS_HZ = 100.0f;

// Rear-mic delay for delay-and-subtract. Sound takes about 29 us to travel
// 10 mm. AudioEffectDelay rounds to whole samples, and one sample at
// 44.1 kHz is 22.7 us, so 0.03 ms becomes one sample. A fractional-delay
// filter is needed for an accurate match.
const float BEAMFORM_DELAY_MS = 0.03f;

// Band edges for the 6-band filterbank, in Hz.
const float BAND_EDGE_HZ[NUM_BANDS + 1] = {100, 500, 1000, 2000, 4000, 6000, 12000};

// Placeholder NAL-NL2 insertion gains per band, in dB, for a 65 dB SPL input.
// All zero until a real audiogram is fitted. Replace with targets computed
// from the audiogram. These are static gains only: per-band WDRC compression
// is not implemented yet.
float leftGainDb[NUM_BANDS]  = {0, 0, 0, 0, 0, 0};
float rightGainDb[NUM_BANDS] = {0, 0, 0, 0, 0, 0};

// Hard limiter ceiling as a fraction of digital full scale. This is NOT a
// calibrated SPL value. Set it from IEC 711 coupler measurements.
const float LIMIT_CEILING = 0.25f;

// Codec headphone volume, 0.0 to 1.0. Start low.
const float CODEC_HEADPHONE_VOLUME = 0.3f;

// Limiter transfer curve: linear up to LIMIT_CEILING, flat beyond it.
const int CURVE_LEN = 257;
float limiterCurve[CURVE_LEN];

void buildLimiterCurve() {
  for (int i = 0; i < CURVE_LEN; i++) {
    float x = -1.0f + 2.0f * i / (CURVE_LEN - 1);
    if (x > LIMIT_CEILING) x = LIMIT_CEILING;
    if (x < -LIMIT_CEILING) x = -LIMIT_CEILING;
    limiterCurve[i] = x;
  }
}

void configureEar(AudioFilterBiquad *frontHP, AudioFilterBiquad *rearHP,
                  AudioEffectDelay &rearDelay, AudioMixer4 &beam,
                  AudioFilterBiquad *bands, AudioMixer4 &sumLow,
                  AudioMixer4 &sumHigh, AudioMixer4 &sum,
                  AudioEffectWaveshaper &limiter, const float *gainDb) {
  frontHP->setHighpass(0, HIGHPASS_HZ);
  rearHP->setHighpass(0, HIGHPASS_HZ);

  rearDelay.delay(0, BEAMFORM_DELAY_MS);
  beam.gain(0, 1.0f);    // front
  beam.gain(1, -1.0f);   // minus delayed rear
  beam.gain(2, 0.0f);
  beam.gain(3, 0.0f);

  // Band 0 is a low-pass, the last band a high-pass, the rest band-passes
  // centred geometrically between their edges. This is a simple scaffold,
  // not a phase-aligned filterbank.
  bands[0].setLowpass(0, BAND_EDGE_HZ[1]);
  for (int b = 1; b < NUM_BANDS - 1; b++) {
    float lo = BAND_EDGE_HZ[b], hi = BAND_EDGE_HZ[b + 1];
    float centre = sqrtf(lo * hi);
    bands[b].setBandpass(0, centre, centre / (hi - lo));
  }
  bands[NUM_BANDS - 1].setHighpass(0, BAND_EDGE_HZ[NUM_BANDS - 1]);

  for (int b = 0; b < NUM_BANDS; b++) {
    float g = powf(10.0f, gainDb[b] / 20.0f);
    if (b < 3) sumLow.gain(b, g);
    else       sumHigh.gain(b - 3, g);
  }
  sumLow.gain(3, 0.0f);
  sumHigh.gain(3, 0.0f);
  sum.gain(0, 1.0f);
  sum.gain(1, 1.0f);
  sum.gain(2, 0.0f);
  sum.gain(3, 0.0f);

  limiter.shape(limiterCurve, CURVE_LEN);
}

// ---------------------------------------------------------------------------
// Output arming
// ---------------------------------------------------------------------------

bool outputArmed = false;

void setOutputArmed(bool armed) {
  outputArmed = armed;
  leftOut.gain(armed ? 1.0f : 0.0f);
  rightOut.gain(armed ? 1.0f : 0.0f);
  Serial.println(armed ? "Output ARMED. Receivers are live." : "Output muted.");
}

// ---------------------------------------------------------------------------
// Raw WAV logging to the onboard microSD
// ---------------------------------------------------------------------------

const uint32_t WAV_SAMPLE_RATE = 44100;
bool sdReady = false;
bool logging = false;
File logFile;
uint32_t loggedBytes = 0;
char logName[16];

void writeLE32(File &f, uint32_t v) { f.write((uint8_t *)&v, 4); }
void writeLE16(File &f, uint16_t v) { f.write((uint8_t *)&v, 2); }

void writeWavHeader(File &f, uint32_t dataBytes) {
  f.seek(0);
  f.write("RIFF", 4); writeLE32(f, 36 + dataBytes);
  f.write("WAVE", 4);
  f.write("fmt ", 4); writeLE32(f, 16);
  writeLE16(f, 1);                       // PCM
  writeLE16(f, 1);                       // mono
  writeLE32(f, WAV_SAMPLE_RATE);
  writeLE32(f, WAV_SAMPLE_RATE * 2);     // byte rate
  writeLE16(f, 2);                       // block align
  writeLE16(f, 16);                      // bits per sample
  f.write("data", 4); writeLE32(f, dataBytes);
}

void startLogging() {
  if (!sdReady) { Serial.println("No microSD card."); return; }
  if (logging) return;
  for (int n = 0; n < 1000; n++) {
    snprintf(logName, sizeof(logName), "RAW%03d.WAV", n);
    if (!SD.exists(logName)) break;
  }
  logFile = SD.open(logName, FILE_WRITE);
  if (!logFile) { Serial.println("Could not open log file."); return; }
  loggedBytes = 0;
  writeWavHeader(logFile, 0);
  rawQueue.begin();
  logging = true;
  Serial.print("Logging raw left front mic to "); Serial.println(logName);
}

void stopLogging() {
  if (!logging) return;
  rawQueue.end();
  while (rawQueue.available() > 0) {
    logFile.write((uint8_t *)rawQueue.readBuffer(), 256);
    rawQueue.freeBuffer();
    loggedBytes += 256;
  }
  writeWavHeader(logFile, loggedBytes);
  logFile.close();
  logging = false;
  Serial.print("Saved "); Serial.print(logName);
  Serial.print(" ("); Serial.print(loggedBytes); Serial.println(" bytes)");
}

void serviceLogging() {
  if (!logging) return;
  while (rawQueue.available() >= 2) {
    logFile.write((uint8_t *)rawQueue.readBuffer(), 256);
    rawQueue.freeBuffer();
    logFile.write((uint8_t *)rawQueue.readBuffer(), 256);
    rawQueue.freeBuffer();
    loggedBytes += 512;
  }
}

// ---------------------------------------------------------------------------
// Serial commands and telemetry
// ---------------------------------------------------------------------------

void printHelp() {
  Serial.println("Commands:");
  Serial.println("  arm    enable receiver output (only after the IEC 711 MPO check)");
  Serial.println("  mute   mute receiver output");
  Serial.println("  log    start raw WAV logging");
  Serial.println("  stop   stop raw WAV logging");
  Serial.println("  ?      this help");
}

void handleSerial() {
  static char buf[16];
  static uint8_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') {
      if (len < sizeof(buf) - 1) buf[len++] = c;
      continue;
    }
    buf[len] = 0;
    len = 0;
    if (!strcmp(buf, "arm"))       setOutputArmed(true);
    else if (!strcmp(buf, "mute")) setOutputArmed(false);
    else if (!strcmp(buf, "log"))  startLogging();
    else if (!strcmp(buf, "stop")) stopLogging();
    else if (!strcmp(buf, "?"))    printHelp();
    else if (buf[0])               Serial.println("Unknown command. Send ? for help.");
  }
}

void printTelemetry() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  Serial.print("out=");   Serial.print(outputArmed ? "armed" : "muted");
  Serial.print(" peakL="); Serial.print(leftPeak.available() ? leftPeak.read() : 0.0f, 3);
  Serial.print(" peakR="); Serial.print(rightPeak.available() ? rightPeak.read() : 0.0f, 3);
  Serial.print(" ceil=");  Serial.print(LIMIT_CEILING, 2);
  Serial.print(" log=");   Serial.print(logging ? logName : "off");
  Serial.print(" cpu=");   Serial.print(AudioProcessorUsage(), 1);
  Serial.print("% mem=");  Serial.println(AudioMemoryUsageMax());
}

// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  AudioMemory(120);

  buildLimiterCurve();
  configureEar(&leftFrontHP, &leftRearHP, leftRearDelay, leftBeam, leftBand,
               leftSumLow, leftSumHigh, leftSum, leftLimiter, leftGainDb);
  configureEar(&rightFrontHP, &rightRearHP, rightRearDelay, rightBeam, rightBand,
               rightSumLow, rightSumHigh, rightSum, rightLimiter, rightGainDb);

  leftOut.gain(0.0f);
  rightOut.gain(0.0f);

  codec.enable();
  codec.volume(CODEC_HEADPHONE_VOLUME);

  sdReady = SD.begin(BUILTIN_SDCARD);

  Serial.println();
  Serial.println("open-hearing Teensy bench firmware");
  Serial.println("EAR SAFETY: output is MUTED. Verify the MPO ceiling on an IEC 711");
  Serial.println("coupler before any in-ear use, then send 'arm'.");
  Serial.print("microSD: "); Serial.println(sdReady ? "ready" : "not found");
  printHelp();
}

void loop() {
  handleSerial();
  serviceLogging();
  printTelemetry();
}
