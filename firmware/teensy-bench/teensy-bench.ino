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
#include "src/solisona_wav_logger.h"

// ---------------------------------------------------------------------------
// Custom AudioStream DSP node (zero heap allocation, lock-free ISR handoff)
// ---------------------------------------------------------------------------

class SolisonaAudioNode : public AudioStream {
 public:
  SolisonaAudioNode(solisona::LockFreeAudioHandoff& handoff,
                    solisona::LockFreeWavLogger& logger)
      : AudioStream(4, inputQueueArray_), handoff_(handoff), logger_(logger) {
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
    logger_.push_block_isr(lf_, lr_, lo_, AUDIO_BLOCK_SAMPLES);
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
  solisona::LockFreeWavLogger& logger_;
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
solisona::LockFreeWavLogger gWavLogger;

AudioInputI2S2     leftMics;    // I2S2: left slot = front, right slot = rear
AudioInputI2S      rightMics;   // I2S1 RX: left slot = front, right slot = rear
AudioOutputI2S     receivers;   // I2S1 TX to the SGTL5000 headphone output
SolisonaAudioNode  solisonaDsp(gHandoff, gWavLogger);
AudioControlSGTL5000 codec;

AudioConnection cL0(leftMics, 0, solisonaDsp, 0);
AudioConnection cL1(leftMics, 1, solisonaDsp, 1);
AudioConnection cR0(rightMics, 0, solisonaDsp, 2);
AudioConnection cR1(rightMics, 1, solisonaDsp, 3);
AudioConnection cOutL(solisonaDsp, 0, receivers, 0);
AudioConnection cOutR(solisonaDsp, 1, receivers, 1);

// ---------------------------------------------------------------------------
// Raw WAV logging to onboard microSD
// ---------------------------------------------------------------------------

bool gSdOk = false;
bool gLogging = false;
File gWavFile;
uint32_t gWavBytes = 0;
char gLogName[24] = "off";

static uint16_t gLogChannels = 3;
static int16_t gDrainBuf[256 * 3];

static void writeWavHeader(File& f, uint16_t numChannels, uint32_t dataBytes) {
  uint8_t h[44];
  const uint32_t sampleRate = static_cast<uint32_t>(AUDIO_SAMPLE_RATE_EXACT + 0.5f);
  solisona::build_wav_header(h, sampleRate, numChannels, dataBytes);
  f.seek(0);
  f.write(h, 44);
}

static void drainWavLogger() {
  while (true) {
    const size_t n = gWavLogger.drain_interleaved(gDrainBuf, sizeof(gDrainBuf) / sizeof(gDrainBuf[0]));
    if (n == 0) break;
    const size_t bytes = n * sizeof(int16_t);
    gWavFile.write(reinterpret_cast<const uint8_t*>(gDrainBuf), bytes);
    gWavBytes += static_cast<uint32_t>(bytes);
  }
}

static bool startLogging(solisona::LogSource source) {
  if (!gSdOk || gLogging) return gLogging;
  const char* prefix = (source == solisona::LogSource::Diag3Ch) ? "DIAG" :
                       (source == solisona::LogSource::PostMpo) ? "MPO" : "RAW";
  for (int i = 1; i < 1000; ++i) {
    snprintf(gLogName, sizeof(gLogName), "%s_%03d.WAV", prefix, i);
    if (!SD.exists(gLogName)) break;
  }
  gWavFile = SD.open(gLogName, FILE_WRITE);
  if (!gWavFile) {
    strcpy(gLogName, "off");
    return false;
  }
  gLogChannels = solisona::channels_for_log_source(source);
  gWavBytes = 0;
  writeWavHeader(gWavFile, gLogChannels, 0);
  gWavLogger.start(source);
  gLogging = true;
  return true;
}

static void stopLogging() {
  if (!gLogging) return;
  gWavLogger.stop();
  drainWavLogger();
  writeWavHeader(gWavFile, gLogChannels, gWavBytes);
  gWavFile.close();
  gLogging = false;
  strcpy(gLogName, "off");
}

static bool onLogHook(bool enable, void*) {
  if (enable) return startLogging(solisona::LogSource::Diag3Ch);
  stopLogging();
  return true;
}

static bool onLogSourceHook(bool enable, solisona::LogSource source, void*) {
  if (enable) return startLogging(source);
  stopLogging();
  return true;
}

static const char* onLogLabelHook(void*) {
  return gLogging ? gLogName : "off";
}

solisona::ProtocolHooks gHooks{onLogHook, onLogLabelHook, nullptr, onLogSourceHook};
solisona::SolisonaProtocol gProtocol(gHandoff, gHooks);

// ---------------------------------------------------------------------------
// Serial command buffer and periodic telemetry
// ---------------------------------------------------------------------------

char gLineBuf[384];
size_t gLineLen = 0;
char gRespBuf[512];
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
  Serial.println("Commands: STATUS ARM MUTE PROG BEAM FB VOL TONE BLEND COMFORT FIT_STAGE FIT_COMMIT FIT_READ MPO_REQ MPO_CONFIRM CAL_SET CAL_CLEAR LOG [src] STOP");
}

void loop() {
  // Reclaim any DspSnapshots displaced by the audio ISR
  gHandoff.reclaim_retired();

  // Drain lock-free 1/2/3-ch WAV ring buffer to microSD
  if (gLogging && gWavLogger.available_frames() >= 128) {
    drainWavLogger();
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
