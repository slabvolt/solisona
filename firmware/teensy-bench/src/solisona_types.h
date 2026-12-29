#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "solisona_crc16.h"

namespace solisona {

constexpr uint8_t kProtocolVersion = 1;
constexpr size_t kBandCount = 8;
constexpr size_t kFittingPacketBytes = 138;
constexpr float kDefaultSampleRateHz = 48000.0f;

// 8-band audiogram centre frequencies (Hz), matching sim/dsp/solisona_dsp/audiogram.py
constexpr float kBandCentresHz[kBandCount] = {
    250.0f, 500.0f, 1000.0f, 2000.0f, 3000.0f, 4000.0f, 6000.0f, 8000.0f};

// Safety constants matching sim/dsp/solisona_dsp/mpo.py and SAFETY.md
constexpr float kReceiverFullScaleSpl = 118.0f;
constexpr float kMinMpoDbSpl = 60.0f;
constexpr float kDefaultMpoDbSpl = 100.0f;
constexpr float kMaxMpoDbSpl = 110.0f;  // Hard firmware maximum, never exceeded.

constexpr float kMinVolumeDb = -20.0f;
constexpr float kMaxVolumeDb = 10.0f;
constexpr float kMinToneDb = -6.0f;
constexpr float kMaxToneDb = 6.0f;
constexpr float kMinCalOffsetDb = -30.0f;
constexpr float kMaxCalOffsetDb = 30.0f;

// Application error codes matching docs/ble-gatt-spec.md and app/src/protocol/gatt.ts
constexpr uint8_t kErrMpoAboveMax = 0x80;
constexpr uint8_t kErrCrcMismatch = 0x81;
constexpr uint8_t kErrBadConfirmToken = 0x82;
constexpr uint8_t kErrArmRefused = 0x83;
constexpr uint8_t kErrOutOfRange = 0x84;
constexpr uint8_t kErrBadPacket = 0x85;
constexpr uint8_t kErrNothingStaged = 0x86;

enum class Ear : uint8_t {
  Left = 1,
  Right = 2,
};

inline size_t ear_index(Ear ear) {
  return (ear == Ear::Right) ? 1u : 0u;
}

enum class Program : uint8_t {
  Quiet = 0,
  Restaurant = 1,
  Music = 2,
  CallsStream = 3,
};

enum class BeamformerMode : uint8_t {
  Omni = 0,
  Cardioid = 1,
};

enum class FittingOp : uint8_t {
  Read = 0,
  Stage = 1,
  Commit = 2,
  CommitPersist = 3,
  Discard = 4,
};

// GATT 0x0007 Mic/Stream Blend Mixer enums & config
enum class BlendMode : uint8_t {
  AmbientOnly = 0,
  Blend = 1,
  StreamFocus = 2,
};

enum class StreamRule : uint8_t {
  FollowMode = 0,
  ForceAmbient = 1,
  ForceBlend = 2,
  ForceStreamFocus = 3,
  Ignore = 4,
};

enum class StreamType : uint8_t {
  None = 0,
  Call = 1,
  Media = 2,
  Notification = 3,
};

struct BlendConfig {
  BlendMode mode = BlendMode::Blend;
  uint8_t blend_pct = 50;          // 0..100 share of streamed audio in Blend
  bool auto_duck = true;           // gentle auto-duck in Blend
  uint8_t duck_db = 6;             // 0..12 dB
  uint16_t release_ms = 200;       // 100..1000 ms, default 200 ms exponential crossfade
  uint16_t attack_ms = 50;         // 10..500 ms, default 50 ms
  StreamRule rule_calls = StreamRule::FollowMode;
  StreamRule rule_media = StreamRule::FollowMode;
  StreamRule rule_notifications = StreamRule::Ignore;
  uint16_t short_sound_ms = 1500;
};

// GATT 0x0008 Comfort Features enums & config
enum class MaskerMode : uint8_t {
  Off = 0,
  Pink = 1,
  Brown = 2,
};

struct ComfortConfig {
  bool wind_mode = false;
  bool own_voice = false;
  MaskerMode masker_mode = MaskerMode::Off;
  uint8_t masker_level = 20;       // 0..100 relative level (mixed pre-MPO)
  uint8_t tap_double = 1;          // 0=disabled, 1=cycle Ambient/Blend/StreamFocus
  uint8_t tap_triple = 1;          // 0=disabled, 1=SafeMute, 2=diag record, 3=save buffer
};

// GATT 0x0006 §3.11 Diagnostic output capture sources
enum class LogSource : uint8_t {
  RawFront = 0,            // 1 ch: [Raw Front Mic]
  PostMpo = 1,             // 1 ch: [Exact Post-MPO Speaker Feed]
  RawFrontAndPostMpo = 2,  // 2 ch: [Raw Front Mic | Exact Post-MPO Speaker Feed]
  Diag3Ch = 3,             // 3 ch: [Raw Front Mic | Raw Rear Mic | Exact Post-MPO Speaker Feed]
};

inline uint16_t channels_for_log_source(LogSource s) {
  switch (s) {
    case LogSource::RawFront: return 1;
    case LogSource::PostMpo: return 1;
    case LogSource::RawFrontAndPostMpo: return 2;
    case LogSource::Diag3Ch: return 3;
  }
  return 3;
}

inline const char* log_source_name(LogSource s) {
  switch (s) {
    case LogSource::RawFront: return "raw_front";
    case LogSource::PostMpo: return "post_mpo";
    case LogSource::RawFrontAndPostMpo: return "raw_post_mpo";
    case LogSource::Diag3Ch: return "diag_3ch";
  }
  return "diag_3ch";
}

struct BandFit {
  float gain_soft_db;       // gain at 50 dB SPL
  float gain_conv_db;       // gain at 65 dB SPL
  float gain_loud_db;       // gain at 80 dB SPL
  float kneepoint_db_spl;   // compression kneepoint (default 50.0)
  float compression_ratio;  // CR (1.0 .. 4.0)
  float attack_ms;          // RMS detector attack time (ms)
  float release_ms;         // RMS detector release time (ms)
  float band_mpo_db_spl;    // per-band MPO ceiling (<= 110.0 dB SPL)
};

struct EarFitting {
  uint16_t table_id = 0;
  BandFit bands[kBandCount] = {};
  float expansion_threshold_db_spl = 40.0f;
  bool loaded = false;
};

struct DspSnapshot {
  bool armed = false;
  bool safe_mute = true;
  bool calibration_valid = false;
  float coupler_offset_db = 0.0f;

  Program program = Program::Quiet;
  BeamformerMode beamformer_mode = BeamformerMode::Omni;
  bool feedback_enabled = true;

  float volume_trim_db[2] = {0.0f, 0.0f};
  float tone_bass_db = 0.0f;
  float tone_speech_db = 0.0f;
  float tone_treble_db = 0.0f;

  float mpo_ceiling_db_spl[2] = {kDefaultMpoDbSpl, kDefaultMpoDbSpl};
  EarFitting fitting[2] = {};

  BlendConfig blend = {};
  ComfortConfig comfort = {};

  uint32_t generation = 0;
  bool is_barrier = false;
};

// Default mild-sloping-hf fitting (matches sim/dsp PRESETS["mild-sloping-hf"])
inline EarFitting make_default_fitting(uint16_t table_id = 1) {
  EarFitting f;
  f.table_id = table_id;
  f.expansion_threshold_db_spl = 40.0f;
  f.loaded = true;
  // Mild sloping high-frequency loss defaults (exact match to sim/dsp/output/fitting.json left ear)
  constexpr float g50[kBandCount] = {3.75f, 4.82f, 16.11f, 18.41f, 21.45f, 25.30f, 27.17f, 29.01f};
  constexpr float g65[kBandCount] = {0.00f, 0.20f, 10.75f, 11.85f, 13.95f, 17.05f, 18.60f, 20.15f};
  constexpr float g80[kBandCount] = {0.00f, 0.00f,  5.39f,  5.29f,  6.45f,  8.80f, 10.03f, 11.29f};
  constexpr float cr[kBandCount]  = {1.33f, 1.44f,  1.56f,  1.78f,  2.00f,  2.22f,  2.33f,  2.44f};
  for (size_t i = 0; i < kBandCount; ++i) {
    f.bands[i] = BandFit{
        g50[i],
        g65[i],
        g80[i],
        50.0f,
        cr[i],
        5.0f,
        80.0f,
        kDefaultMpoDbSpl,
    };
  }
  return f;
}

inline DspSnapshot make_boot_snapshot() {
  DspSnapshot s;
  s.armed = false;
  s.safe_mute = true;
  s.calibration_valid = false;
  s.coupler_offset_db = 0.0f;
  s.program = Program::Quiet;
  s.beamformer_mode = BeamformerMode::Omni;
  s.feedback_enabled = true;
  s.volume_trim_db[0] = 0.0f;
  s.volume_trim_db[1] = 0.0f;
  s.mpo_ceiling_db_spl[0] = kDefaultMpoDbSpl;
  s.mpo_ceiling_db_spl[1] = kDefaultMpoDbSpl;
  s.fitting[0] = make_default_fitting(1);
  s.fitting[1] = make_default_fitting(1);
  s.generation = 1;
  s.is_barrier = true;
  return s;
}

// Little-endian helpers
inline void put_u16_le(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>(v & 0xFFu);
  p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
}

inline void put_i16_le(uint8_t* p, int16_t v) {
  put_u16_le(p, static_cast<uint16_t>(v));
}

inline uint16_t get_u16_le(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline int16_t get_i16_le(const uint8_t* p) {
  return static_cast<int16_t>(get_u16_le(p));
}

inline float clamp_f(float v, float lo, float hi) {
  if (!std::isfinite(v)) return lo;
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

// Encode 138-byte GATT 0x0004 fitting table (exact byte layout of app/src/protocol/gatt.ts)
inline void encode_fitting_packet(const EarFitting& fit, Ear ear, uint8_t op,
                                  uint8_t out[kFittingPacketBytes]) {
  std::memset(out, 0, kFittingPacketBytes);
  out[0] = kProtocolVersion;
  out[1] = op;
  out[2] = static_cast<uint8_t>(ear);
  out[3] = static_cast<uint8_t>(kBandCount);
  put_u16_le(&out[4], fit.table_id);
  for (size_t i = 0; i < kBandCount; ++i) {
    const size_t o = 6u + i * 16u;
    const BandFit& b = fit.bands[i];
    put_i16_le(&out[o + 0], static_cast<int16_t>(std::lround(b.gain_soft_db * 100.0f)));
    put_i16_le(&out[o + 2], static_cast<int16_t>(std::lround(b.gain_conv_db * 100.0f)));
    put_i16_le(&out[o + 4], static_cast<int16_t>(std::lround(b.gain_loud_db * 100.0f)));
    put_u16_le(&out[o + 6], static_cast<uint16_t>(std::lround(b.kneepoint_db_spl * 10.0f)));
    put_u16_le(&out[o + 8], static_cast<uint16_t>(std::lround(b.compression_ratio * 100.0f)));
    put_u16_le(&out[o + 10], static_cast<uint16_t>(std::lround(b.attack_ms * 10.0f)));
    put_u16_le(&out[o + 12], static_cast<uint16_t>(std::lround(b.release_ms)));
    put_u16_le(&out[o + 14], static_cast<uint16_t>(std::lround(b.band_mpo_db_spl * 10.0f)));
  }
  put_u16_le(&out[134], static_cast<uint16_t>(std::lround(fit.expansion_threshold_db_spl * 10.0f)));
  append_crc16_le(out, kFittingPacketBytes - 2);
}

// Decode & validate 138-byte GATT 0x0004 fitting table.
// Returns 0 on success, or an application error code (kErrCrcMismatch, kErrBadPacket, kErrMpoAboveMax, kErrOutOfRange).
inline uint8_t decode_fitting_packet(const uint8_t in[kFittingPacketBytes],
                                     EarFitting& out_fit, Ear& out_ear, uint8_t& out_op) {
  if (!verify_crc16_le(in, kFittingPacketBytes)) {
    return kErrCrcMismatch;
  }
  if (in[0] != kProtocolVersion || in[3] != kBandCount) {
    return kErrBadPacket;
  }
  if (in[2] != 1u && in[2] != 2u) {
    return kErrBadPacket;
  }
  EarFitting parsed;
  parsed.table_id = get_u16_le(&in[4]);
  parsed.expansion_threshold_db_spl = static_cast<float>(get_u16_le(&in[134])) * 0.1f;
  if (parsed.expansion_threshold_db_spl < 10.0f || parsed.expansion_threshold_db_spl > 80.0f) {
    return kErrOutOfRange;
  }
  for (size_t i = 0; i < kBandCount; ++i) {
    const size_t o = 6u + i * 16u;
    BandFit& b = parsed.bands[i];
    b.gain_soft_db = static_cast<float>(get_i16_le(&in[o + 0])) * 0.01f;
    b.gain_conv_db = static_cast<float>(get_i16_le(&in[o + 2])) * 0.01f;
    b.gain_loud_db = static_cast<float>(get_i16_le(&in[o + 4])) * 0.01f;
    b.kneepoint_db_spl = static_cast<float>(get_u16_le(&in[o + 6])) * 0.1f;
    b.compression_ratio = static_cast<float>(get_u16_le(&in[o + 8])) * 0.01f;
    b.attack_ms = static_cast<float>(get_u16_le(&in[o + 10])) * 0.1f;
    b.release_ms = static_cast<float>(get_u16_le(&in[o + 12]));
    b.band_mpo_db_spl = static_cast<float>(get_u16_le(&in[o + 14])) * 0.1f;

    if (b.band_mpo_db_spl > kMaxMpoDbSpl + 0.001f) {
      return kErrMpoAboveMax;
    }
    if (b.band_mpo_db_spl < kMinMpoDbSpl || b.gain_soft_db < -20.0f || b.gain_soft_db > 60.0f ||
        b.gain_conv_db < -20.0f || b.gain_conv_db > 60.0f ||
        b.gain_loud_db < -20.0f || b.gain_loud_db > 60.0f ||
        b.compression_ratio < 1.0f || b.compression_ratio > 4.0f ||
        b.attack_ms < 0.1f || b.attack_ms > 100.0f ||
        b.release_ms < 1.0f || b.release_ms > 2000.0f) {
      return kErrOutOfRange;
    }
  }
  parsed.loaded = true;
  out_fit = parsed;
  out_ear = (in[2] == 1u) ? Ear::Left : Ear::Right;
  out_op = in[1];
  return 0;
}

}  // namespace solisona
