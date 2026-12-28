/*
 * Solisona: Teensy 4.1 bench firmware (Stage 1)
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
 *  The output starts MUTED on every boot and refuses ARM until an IEC 711
 *  coupler calibration offset is confirmed via CAL_SET <offset_db>.
 *  The hard output ceiling (MPO) is firmware-clamped to <= 110.0 dB SPL
 *  and raising it requires a two-step confirmation token (MPO_REQ /
 *  MPO_CONFIRM). This is a research prototype, not a medical device.
 * =====================================================================
 *
 * Real-time signal chain (SolisonaAudioNode, Cortex-M7 FPU, lock-free handoff):
 *   front/rear mics -> 100 Hz HP -> 11 mm end-fire cardioid beamformer
 *   -> 8-band LR4 WDRC (250..8k Hz) -> adaptive feedback notch
 *   -> hard-clamped brick-wall MPO ceiling (<= 110 dB SPL) -> receivers
 *
 * Licence: AGPL-3.0-or-later
 */

#include <Audio.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <SerialFlash.h>

#include "src/solisona_dsp.h"
#include "src/solisona_handoff.h"
#include "src/solisona_protocol.h"

// ---------------------------------------------------------------------------
// Custom AudioStream DSP node (zero heap allocation, lock-free ISR handoff)
// ---------------------------------------------------------------------------

class SolisonaAudioNode : public AudioStream {
 public:
  explicit SolisonaAudioNode(solisona::LockFreeAudioHandoff& handoff)
      : AudioStream(4, inputQueueArray_), handoff_(handoff) {
    dsp_.init(AUDIO_SAMPLE_RATE_EXACT);
  }

  void update() override {
    audio_block_t* inLF = receiveReadOnly(0);
    audio_block_t* inLR = receiveReadOnly(1);
    audio_block_t* inRF = receiveReadOnly(2);
    audio_block_t* inRR = receiveReadOnly(3);

    audio_block_t* outL = allocate();
    audio_block_t* outR = allocate();
    if (!outL || !outR) {
      if (inLF) release(inLF);
      if (inLR) release(inLR);
      if (inRF) release(inRF);
      if (inRR) release(inRR);
      if (outL) release(outL);
      if (outR) release(outR);
      ++underruns_;
      return;
    }

    constexpr float kInvScale = 1.0f / 32768.0f;
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
      lf_[i] = inLF ? static_cast<float>(inLF->data[i]) * kInvScale : 0.0f;
      lr_[i] = inLR ? static_cast<float>(inLR->data[i]) * kInvScale : 0.0f;
      rf_[i] = inRF ? static_cast<float>(inRF->data[i]) * kInvScale : 0.0f;
      rr_[i] = inRR ? static_cast<float>(inRR->data[i]) * kInvScale : 0.0f;
    }

    bool barrier_applied = false;
    const solisona::DspSnapshot* snap = handoff_.poll_audio_isr(&barrier_applied);

    solisona::AudioTelemetry telem;
    telem.underrun_count = underruns_;
    dsp_.process_block(*snap, barrier_applied, lf_, lr_, rf_, rr_, lo_, ro_,
                       AUDIO_BLOCK_SAMPLES, telem);
    handoff_.publish_telemetry_isr(telem);

    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
      const float fl = solisona::clamp_f(lo_[i], -1.0f, 1.0f) * 32767.0f;
      const float fr = solisona::clamp_f(ro_[i], -1.0f, 1.0f) * 32767.0f;
      outL->data[i] = static_cast<int16_t>(fl);
      outR->data[i] = static_cast<int16_t>(fr);
    }

    transmit(outL, 0);
    transmit(outR, 1);
    release(outL);
    release(outR);
    if (inLF) release(inLF);
    if (inLR) release(inLR);
    if (inRF) release(inRF);
    if (inRR) release(inRR);
  }

 private:
  audio_block_t* inputQueueArray_[4];
  solisona::LockFreeAudioHandoff& handoff_;
  solisona::SolisonaDspEngine dsp_;
  float lf_[AUDIO_BLOCK_SAMPLES] = {};
  float lr_[AUDIO_BLOCK_SAMPLES] = {};
  float rf_[AUDIO_BLOCK_SAMPLES] = {};
  float rr_[AUDIO_BLOCK_SAMPLES] = {};
  float lo_[AUDIO_BLOCK_SAMPLES] = {};
  float ro_[AUDIO_BLOCK_SAMPLES] = {};
  uint32_t underruns_ = 0;
};

// ---------------------------------------------------------------------------
// Audio graph
// ---------------------------------------------------------------------------

solisona::LockFreeAudioHandoff gHandoff;

AudioInputI2S2     leftMics;    // I2S2: left slot = front, right slot = rear
AudioInputI2S      rightMics;   // I2S1 RX: left slot = front, right slot = rear
AudioOutputI2S     receivers;   // I2S1 TX to the SGTL5000 headphone output
SolisonaAudioNode  solisonaDsp(gHandoff);
AudioRecordQueue   rawQueue;    // raw left front mic tap
AudioControlSGTL5000 codec;

AudioConnection cL0(leftMics, 0, solisonaDsp, 0);
AudioConnection cL1(leftMics, 1, solisonaDsp, 1);
AudioConnection cR0(rightMics, 0, solisonaDsp, 2);
AudioConnection cR1(rightMics, 1, solisonaDsp, 3);
AudioConnection cOutL(solisonaDsp, 0, receivers, 0);
AudioConnection cOutR(solisonaDsp, 1, receivers, 1);
AudioConnection cRaw(leftMics, 0, rawQueue, 0);

// ---------------------------------------------------------------------------
// Raw WAV logging to onboard microSD
// ---------------------------------------------------------------------------

bool gSdOk = false;
bool gLogging = false;
File gWavFile;
uint32_t gWavBytes = 0;
char gLogName[24] = "off";

static void writeWavHeader(File& f, uint32_t dataBytes) {
  uint8_t h[44];
  const uint32_t sampleRate = static_cast<uint32_t>(AUDIO_SAMPLE_RATE_EXACT + 0.5f);
  const uint32_t byteRate = sampleRate * 2;
  const uint32_t fileSize = dataBytes + 36;
  memcpy(h + 0, "RIFF", 4);
  memcpy(h + 4, &fileSize, 4);
  memcpy(h + 8, "WAVEfmt ", 8);
  const uint32_t fmtSize = 16;
  const uint16_t audioFmt = 1, channels = 1, blockAlign = 2, bitsPerSample = 16;
  memcpy(h + 16, &fmtSize, 4);
  memcpy(h + 20, &audioFmt, 2);
  memcpy(h + 22, &channels, 2);
  memcpy(h + 24, &sampleRate, 4);
  memcpy(h + 28, &byteRate, 4);
  memcpy(h + 32, &blockAlign, 2);
  memcpy(h + 34, &bitsPerSample, 2);
  memcpy(h + 36, "data", 4);
  memcpy(h + 40, &dataBytes, 4);
  f.seek(0);
  f.write(h, 44);
}

static bool startLogging() {
  if (!gSdOk || gLogging) return gLogging;
  for (int i = 1; i < 1000; ++i) {
    snprintf(gLogName, sizeof(gLogName), "RAW_%03d.WAV", i);
    if (!SD.exists(gLogName)) break;
  }
  gWavFile = SD.open(gLogName, FILE_WRITE);
  if (!gWavFile) {
    strcpy(gLogName, "off");
    return false;
  }
  gWavBytes = 0;
  writeWavHeader(gWavFile, 0);
  rawQueue.begin();
  gLogging = true;
  return true;
}

static void stopLogging() {
  if (!gLogging) return;
  rawQueue.end();
  while (rawQueue.available() > 0) {
    gWavFile.write(reinterpret_cast<const uint8_t*>(rawQueue.readBuffer()),
                   AUDIO_BLOCK_SAMPLES * sizeof(int16_t));
    rawQueue.freeBuffer();
    gWavBytes += AUDIO_BLOCK_SAMPLES * sizeof(int16_t);
  }
  writeWavHeader(gWavFile, gWavBytes);
  gWavFile.close();
  gLogging = false;
  strcpy(gLogName, "off");
}

static bool onLogHook(bool enable, void*) {
  if (enable) return startLogging();
  stopLogging();
  return true;
}

static const char* onLogLabelHook(void*) {
  return gLogging ? gLogName : "off";
}

solisona::ProtocolHooks gHooks{onLogHook, onLogLabelHook, nullptr};
solisona::SolisonaProtocol gProtocol(gHandoff, gHooks);

// ---------------------------------------------------------------------------
// Serial command buffer and periodic telemetry
// ---------------------------------------------------------------------------

char gLineBuf[384];
size_t gLineLen = 0;
char gRespBuf[384];
elapsedMillis gStatusTimer;

void setup() {
  Serial.begin(115200);
  AudioMemory(48);

  codec.enable();
  codec.volume(0.5f);
  codec.lineOutLevel(29);

  gSdOk = SD.begin(BUILTIN_SDCARD);

  delay(200);
  Serial.println("Solisona Teensy 4.1 bench ready (8-band WDRC, lock-free handoff, boot MUTED).");
  Serial.println("Commands: STATUS ARM MUTE PROG BEAM FB VOL TONE FIT_STAGE FIT_COMMIT FIT_READ MPO_REQ MPO_CONFIRM CAL_SET CAL_CLEAR LOG STOP");
}

void loop() {
  // Reclaim any DspSnapshots displaced by the audio ISR
  gHandoff.reclaim_retired();

  // Drain SD raw WAV recording queue
  if (gLogging && rawQueue.available() >= 2) {
    gWavFile.write(reinterpret_cast<const uint8_t*>(rawQueue.readBuffer()),
                   AUDIO_BLOCK_SAMPLES * sizeof(int16_t));
    rawQueue.freeBuffer();
    gWavBytes += AUDIO_BLOCK_SAMPLES * sizeof(int16_t);
  }

  // Parse incoming USB Web Serial lines
  while (Serial.available() > 0) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (gLineLen > 0) {
        gLineBuf[gLineLen] = '\0';
        gLineLen = 0;
        if (gProtocol.handle_line(gLineBuf, gRespBuf, sizeof(gRespBuf),
                                  AudioProcessorUsage(), AudioMemoryUsageMax())) {
          Serial.println(gRespBuf);
        }
      }
    } else if (gLineLen + 1 < sizeof(gLineBuf)) {
      gLineBuf[gLineLen++] = static_cast<char>(c);
    }
  }

  // Emit periodic 1 Hz STATUS telemetry
  if (gStatusTimer >= 1000) {
    gStatusTimer = 0;
    gProtocol.format_status(gRespBuf, sizeof(gRespBuf),
                            AudioProcessorUsage(), AudioMemoryUsageMax());
    Serial.println(gRespBuf);
  }
}
