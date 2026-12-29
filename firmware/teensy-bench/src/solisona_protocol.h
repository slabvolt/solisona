#pragma once

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "solisona_dsp.h"
#include "solisona_handoff.h"
#include "solisona_types.h"

namespace solisona {

struct ProtocolHooks {
  // Optional callback when LOG / STOP is received. Return true on success.
  bool (*set_logging)(bool enable, void* ctx) = nullptr;
  const char* (*get_log_label)(void* ctx) = nullptr;
  void* ctx = nullptr;
  // Optional source-aware logging hook (preferred over set_logging when non-null).
  bool (*set_logging_source)(bool enable, LogSource source, void* ctx) = nullptr;
};

class SolisonaProtocol {
 public:
  explicit SolisonaProtocol(LockFreeAudioHandoff& handoff, ProtocolHooks hooks = {})
      : handoff_(handoff), hooks_(hooks) {}

  void format_status(char* out, size_t cap, float cpu_pct = 0.0f, uint16_t mem_max = 0) const {
    const DspSnapshot& s = handoff_.control_snapshot();
    const AudioTelemetry t = handoff_.read_telemetry();
    const float ceil_l = (t.ceiling_l > 0.0f)
                             ? t.ceiling_l
                             : mpo_ceiling_amplitude(s.mpo_ceiling_db_spl[0], s.coupler_offset_db);
    const float ceil_r = (t.ceiling_r > 0.0f)
                             ? t.ceiling_r
                             : mpo_ceiling_amplitude(s.mpo_ceiling_db_spl[1], s.coupler_offset_db);
    const char* log_str = (hooks_.get_log_label) ? hooks_.get_log_label(hooks_.ctx) : (logging_ ? "on" : "off");
    const char* beam_str = (s.beamformer_mode == BeamformerMode::Cardioid) ? "cardioid" : "omni";

    std::snprintf(
        out, cap,
        "STATUS armed=%d mute=%d cal=%d cal_off=%.1f prog=%u beam=%s fb=%d "
        "volL=%.1f volR=%.1f mpoL=%.1f mpoR=%.1f rmsL=%.1f rmsR=%.1f "
        "peakL=%.3f peakR=%.3f ceilL=%.3f ceilR=%.3f clip=%lu log=%s log_src=%s "
        "blend_mode=%u blend_pct=%u duck=%d rel=%u wind=%d ov=%d mask=%u mlev=%u "
        "cpu=%.1f mem=%u underruns=%lu gen=%lu",
        s.armed ? 1 : 0,
        s.safe_mute ? 1 : 0,
        s.calibration_valid ? 1 : 0,
        static_cast<double>(s.coupler_offset_db),
        static_cast<unsigned>(s.program),
        beam_str,
        s.feedback_enabled ? 1 : 0,
        static_cast<double>(s.volume_trim_db[0]),
        static_cast<double>(s.volume_trim_db[1]),
        static_cast<double>(s.mpo_ceiling_db_spl[0]),
        static_cast<double>(s.mpo_ceiling_db_spl[1]),
        static_cast<double>(t.rms_l_db_spl),
        static_cast<double>(t.rms_r_db_spl),
        static_cast<double>(t.peak_l),
        static_cast<double>(t.peak_r),
        static_cast<double>(ceil_l),
        static_cast<double>(ceil_r),
        static_cast<unsigned long>(t.clip_count),
        log_str,
        log_source_name(log_source_),
        static_cast<unsigned>(s.blend.mode),
        static_cast<unsigned>(s.blend.blend_pct),
        s.blend.auto_duck ? 1 : 0,
        static_cast<unsigned>(s.blend.release_ms),
        s.comfort.wind_mode ? 1 : 0,
        s.comfort.own_voice ? 1 : 0,
        static_cast<unsigned>(s.comfort.masker_mode),
        static_cast<unsigned>(s.comfort.masker_level),
        static_cast<double>(cpu_pct),
        static_cast<unsigned>(mem_max),
        static_cast<unsigned long>(t.underrun_count),
        static_cast<unsigned long>(t.active_generation ? t.active_generation : s.generation));
  }

  // Handle one newline-stripped command line and write a single-line response into out.
  // Returns true if a response was produced.
  bool handle_line(const char* line, char* out, size_t cap,
                   float cpu_pct = 0.0f, uint16_t mem_max = 0) {
    if (!line || !out || cap == 0) return false;
    out[0] = '\0';

    // Trim leading whitespace
    while (*line && std::isspace(static_cast<unsigned char>(*line))) ++line;
    if (*line == '\0') return false;

    // Extract command verb
    char cmd[24];
    size_t ci = 0;
    while (*line && !std::isspace(static_cast<unsigned char>(*line)) && ci + 1 < sizeof(cmd)) {
      cmd[ci++] = static_cast<char>(std::toupper(static_cast<unsigned char>(*line++)));
    }
    cmd[ci] = '\0';
    while (*line && std::isspace(static_cast<unsigned char>(*line))) ++line;

    // STATUS / ?
    if (std::strcmp(cmd, "STATUS") == 0 || std::strcmp(cmd, "?") == 0) {
      format_status(out, cap, cpu_pct, mem_max);
      return true;
    }

    // ARM
    if (std::strcmp(cmd, "ARM") == 0) {
      DspSnapshot next = handoff_.control_snapshot();
      if (!next.calibration_valid) {
        std::snprintf(out, cap, "ERR 0x%02X calibration_required", kErrArmRefused);
        return true;
      }
      next.armed = true;
      next.safe_mute = false;
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK ARM armed=1 mute=0");
      return true;
    }

    // MUTE (SafeMute)
    if (std::strcmp(cmd, "MUTE") == 0) {
      DspSnapshot next = handoff_.control_snapshot();
      next.safe_mute = true;
      next.armed = false;
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK MUTE armed=0 mute=1");
      return true;
    }

    // PROG <0..3>
    if (std::strcmp(cmd, "PROG") == 0) {
      char* end = nullptr;
      long p = std::strtol(line, &end, 10);
      if (end == line || p < 0 || p > 3) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_program", kErrOutOfRange);
        return true;
      }
      DspSnapshot next = handoff_.control_snapshot();
      next.program = static_cast<Program>(p);
      // Program defaults: Restaurant & Calls use end-fire cardioid; Quiet & Music use omni
      if (next.program == Program::Restaurant || next.program == Program::CallsStream) {
        next.beamformer_mode = BeamformerMode::Cardioid;
      } else {
        next.beamformer_mode = BeamformerMode::Omni;
      }
      next.feedback_enabled = (next.program != Program::Music);
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK PROG prog=%ld beam=%s fb=%d",
                    p,
                    next.beamformer_mode == BeamformerMode::Cardioid ? "cardioid" : "omni",
                    next.feedback_enabled ? 1 : 0);
      return true;
    }

    // BEAM <omni|cardioid>
    if (std::strcmp(cmd, "BEAM") == 0) {
      char arg[16];
      extract_word(line, arg, sizeof(arg));
      DspSnapshot next = handoff_.control_snapshot();
      if (std::strcmp(arg, "OMNI") == 0 || std::strcmp(arg, "0") == 0) {
        next.beamformer_mode = BeamformerMode::Omni;
      } else if (std::strcmp(arg, "CARDIOID") == 0 || std::strcmp(arg, "1") == 0) {
        next.beamformer_mode = BeamformerMode::Cardioid;
      } else {
        std::snprintf(out, cap, "ERR 0x%02X invalid_beam_mode", kErrOutOfRange);
        return true;
      }
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK BEAM beam=%s",
                    next.beamformer_mode == BeamformerMode::Cardioid ? "cardioid" : "omni");
      return true;
    }

    // FB <0|1>
    if (std::strcmp(cmd, "FB") == 0) {
      char* end = nullptr;
      long v = std::strtol(line, &end, 10);
      if (end == line || (v != 0 && v != 1)) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_fb", kErrOutOfRange);
        return true;
      }
      DspSnapshot next = handoff_.control_snapshot();
      next.feedback_enabled = (v == 1);
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK FB fb=%ld", v);
      return true;
    }

    // VOL <db>  OR  VOL <L|R|LEFT|RIGHT|BOTH> <db>
    if (std::strcmp(cmd, "VOL") == 0) {
      int target = 2;  // 0=L, 1=R, 2=both
      const char* num_ptr = line;
      if (std::isalpha(static_cast<unsigned char>(*line))) {
        char side[16];
        num_ptr = extract_word(line, side, sizeof(side));
        if (std::strcmp(side, "L") == 0 || std::strcmp(side, "LEFT") == 0) target = 0;
        else if (std::strcmp(side, "R") == 0 || std::strcmp(side, "RIGHT") == 0) target = 1;
        else if (std::strcmp(side, "BOTH") == 0) target = 2;
        else {
          std::snprintf(out, cap, "ERR 0x%02X invalid_ear", kErrBadPacket);
          return true;
        }
      }
      float db = 0.0f;
      if (!parse_float(num_ptr, db) || db < kMinVolumeDb || db > kMaxVolumeDb) {
        std::snprintf(out, cap, "ERR 0x%02X vol_out_of_range", kErrOutOfRange);
        return true;
      }
      DspSnapshot next = handoff_.control_snapshot();
      if (target == 0 || target == 2) next.volume_trim_db[0] = db;
      if (target == 1 || target == 2) next.volume_trim_db[1] = db;
      if (!handoff_.publish_parameter(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK VOL volL=%.1f volR=%.1f",
                    static_cast<double>(next.volume_trim_db[0]),
                    static_cast<double>(next.volume_trim_db[1]));
      return true;
    }

    // TONE <bass> <speech> <treble>
    if (std::strcmp(cmd, "TONE") == 0) {
      float bass = 0.0f, speech = 0.0f, treble = 0.0f;
      char* e1 = nullptr;
      char* e2 = nullptr;
      char* e3 = nullptr;
      bass = std::strtof(line, &e1);
      speech = std::strtof(e1, &e2);
      treble = std::strtof(e2, &e3);
      if (e1 == line || e2 == e1 || e3 == e2 ||
          !std::isfinite(bass) || !std::isfinite(speech) || !std::isfinite(treble) ||
          bass < kMinToneDb || bass > kMaxToneDb ||
          speech < kMinToneDb || speech > kMaxToneDb ||
          treble < kMinToneDb || treble > kMaxToneDb) {
        std::snprintf(out, cap, "ERR 0x%02X tone_out_of_range", kErrOutOfRange);
        return true;
      }
      DspSnapshot next = handoff_.control_snapshot();
      next.tone_bass_db = bass;
      next.tone_speech_db = speech;
      next.tone_treble_db = treble;
      if (!handoff_.publish_parameter(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK TONE bass=%.1f speech=%.1f treble=%.1f",
                    static_cast<double>(bass),
                    static_cast<double>(speech),
                    static_cast<double>(treble));
      return true;
    }

    // CAL_SET <offset_db>
    if (std::strcmp(cmd, "CAL_SET") == 0) {
      float offset = 0.0f;
      if (!parse_float(line, offset) || offset < kMinCalOffsetDb || offset > kMaxCalOffsetDb) {
        std::snprintf(out, cap, "ERR 0x%02X cal_offset_out_of_range", kErrOutOfRange);
        return true;
      }
      DspSnapshot next = handoff_.control_snapshot();
      next.calibration_valid = true;
      next.coupler_offset_db = offset;
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK CAL_SET cal=1 offset=%.1f", static_cast<double>(offset));
      return true;
    }

    // CAL_CLEAR
    if (std::strcmp(cmd, "CAL_CLEAR") == 0) {
      DspSnapshot next = handoff_.control_snapshot();
      next.calibration_valid = false;
      next.armed = false;
      next.safe_mute = true;
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK CAL_CLEAR cal=0 armed=0 mute=1");
      return true;
    }

    // MPO_REQ <db>  OR  MPO_REQ <left|right|both> <db>
    if (std::strcmp(cmd, "MPO_REQ") == 0) {
      int target = 2;  // both
      const char* num_ptr = line;
      if (std::isalpha(static_cast<unsigned char>(*line))) {
        char side[16];
        num_ptr = extract_word(line, side, sizeof(side));
        if (std::strcmp(side, "L") == 0 || std::strcmp(side, "LEFT") == 0) target = 0;
        else if (std::strcmp(side, "R") == 0 || std::strcmp(side, "RIGHT") == 0) target = 1;
        else if (std::strcmp(side, "BOTH") == 0) target = 2;
        else {
          std::snprintf(out, cap, "ERR 0x%02X invalid_ear", kErrBadPacket);
          return true;
        }
      }
      float req_db = 0.0f;
      if (!parse_float(num_ptr, req_db)) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_mpo", kErrOutOfRange);
        return true;
      }
      if (req_db > kMaxMpoDbSpl + 0.001f) {
        std::snprintf(out, cap, "ERR 0x%02X mpo_above_110", kErrMpoAboveMax);
        return true;
      }
      if (req_db < kMinMpoDbSpl) {
        std::snprintf(out, cap, "ERR 0x%02X mpo_below_60", kErrOutOfRange);
        return true;
      }
      req_db = clamp_f(req_db, kMinMpoDbSpl, kMaxMpoDbSpl);

      const DspSnapshot& cur = handoff_.control_snapshot();
      const bool is_raise =
          ((target == 0 || target == 2) && req_db > cur.mpo_ceiling_db_spl[0] + 0.01f) ||
          ((target == 1 || target == 2) && req_db > cur.mpo_ceiling_db_spl[1] + 0.01f);

      const char* ear_label = (target == 0) ? "left" : (target == 1 ? "right" : "both");
      if (is_raise) {
        const uint16_t tok = next_token();
        pending_mpo_.active = true;
        pending_mpo_.target = target;
        pending_mpo_.target_db = req_db;
        pending_mpo_.token = tok;
        std::snprintf(out, cap, "OK MPO_PENDING ear=%s req=%.1f token=%04X",
                      ear_label, static_cast<double>(req_db), static_cast<unsigned>(tok));
        return true;
      }

      // Lowering or equal applies immediately via barrier
      pending_mpo_.active = false;
      DspSnapshot next = cur;
      if (target == 0 || target == 2) next.mpo_ceiling_db_spl[0] = req_db;
      if (target == 1 || target == 2) next.mpo_ceiling_db_spl[1] = req_db;
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK MPO_APPLIED ear=%s mpoL=%.1f mpoR=%.1f token=0000",
                    ear_label,
                    static_cast<double>(next.mpo_ceiling_db_spl[0]),
                    static_cast<double>(next.mpo_ceiling_db_spl[1]));
      return true;
    }

    // MPO_CONFIRM <hex4_token>
    if (std::strcmp(cmd, "MPO_CONFIRM") == 0) {
      if (!pending_mpo_.active) {
        std::snprintf(out, cap, "ERR 0x%02X no_pending_mpo", kErrBadConfirmToken);
        return true;
      }
      char* end = nullptr;
      unsigned long tok = std::strtoul(line, &end, 16);
      if (end == line || tok == 0 || tok != pending_mpo_.token) {
        std::snprintf(out, cap, "ERR 0x%02X bad_confirm_token", kErrBadConfirmToken);
        return true;
      }
      if (pending_mpo_.target_db > kMaxMpoDbSpl + 0.001f) {
        pending_mpo_.active = false;
        std::snprintf(out, cap, "ERR 0x%02X mpo_above_110", kErrMpoAboveMax);
        return true;
      }
      DspSnapshot next = handoff_.control_snapshot();
      const int target = pending_mpo_.target;
      const float clamped = clamp_f(pending_mpo_.target_db, kMinMpoDbSpl, kMaxMpoDbSpl);
      if (target == 0 || target == 2) next.mpo_ceiling_db_spl[0] = clamped;
      if (target == 1 || target == 2) next.mpo_ceiling_db_spl[1] = clamped;
      if (!handoff_.publish_barrier(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      const uint16_t applied_tok = pending_mpo_.token;
      pending_mpo_.active = false;
      const char* ear_label = (target == 0) ? "left" : (target == 1 ? "right" : "both");
      std::snprintf(out, cap, "OK MPO_APPLIED ear=%s mpoL=%.1f mpoR=%.1f token=%04X",
                    ear_label,
                    static_cast<double>(next.mpo_ceiling_db_spl[0]),
                    static_cast<double>(next.mpo_ceiling_db_spl[1]),
                    static_cast<unsigned>(applied_tok));
      return true;
    }

    // FIT_STAGE <276-char-hex>
    if (std::strcmp(cmd, "FIT_STAGE") == 0) {
      uint8_t pkt[kFittingPacketBytes];
      if (!decode_hex(line, pkt, kFittingPacketBytes)) {
        std::snprintf(out, cap, "ERR 0x%02X bad_hex_length", kErrBadPacket);
        return true;
      }
      EarFitting fit;
      Ear ear = Ear::Left;
      uint8_t op = 0;
      const uint8_t err = decode_fitting_packet(pkt, fit, ear, op);
      if (err != 0) {
        std::snprintf(out, cap, "ERR 0x%02X fitting_rejected", err);
        return true;
      }
      const size_t idx = ear_index(ear);
      staged_fitting_[idx] = fit;
      staged_valid_[idx] = true;
      std::snprintf(out, cap, "OK FIT_STAGE ear=%s table_id=%u",
                    ear == Ear::Left ? "left" : "right",
                    static_cast<unsigned>(fit.table_id));
      return true;
    }

    // FIT_COMMIT <left|right> [table_id]
    if (std::strcmp(cmd, "FIT_COMMIT") == 0) {
      char side[16];
      const char* rest = extract_word(line, side, sizeof(side));
      size_t idx = 0;
      if (std::strcmp(side, "L") == 0 || std::strcmp(side, "LEFT") == 0) idx = 0;
      else if (std::strcmp(side, "R") == 0 || std::strcmp(side, "RIGHT") == 0) idx = 1;
      else {
        std::snprintf(out, cap, "ERR 0x%02X invalid_ear", kErrBadPacket);
        return true;
      }
      if (!staged_valid_[idx]) {
        std::snprintf(out, cap, "ERR 0x%02X nothing_staged", kErrNothingStaged);
        return true;
      }
      if (*rest != '\0') {
        char* end = nullptr;
        unsigned long tid = std::strtoul(rest, &end, 10);
        if (end == rest || tid != staged_fitting_[idx].table_id) {
          std::snprintf(out, cap, "ERR 0x%02X table_id_mismatch", kErrNothingStaged);
          return true;
        }
      }
      DspSnapshot next = handoff_.control_snapshot();
      next.fitting[idx] = staged_fitting_[idx];
      if (!handoff_.publish_parameter(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      staged_valid_[idx] = false;
      std::snprintf(out, cap, "OK FIT_COMMIT ear=%s table_id=%u",
                    idx == 0 ? "left" : "right",
                    static_cast<unsigned>(next.fitting[idx].table_id));
      return true;
    }

    // FIT_READ <left|right>
    if (std::strcmp(cmd, "FIT_READ") == 0) {
      char side[16];
      extract_word(line, side, sizeof(side));
      Ear ear = Ear::Left;
      if (std::strcmp(side, "L") == 0 || std::strcmp(side, "LEFT") == 0) ear = Ear::Left;
      else if (std::strcmp(side, "R") == 0 || std::strcmp(side, "RIGHT") == 0) ear = Ear::Right;
      else {
        std::snprintf(out, cap, "ERR 0x%02X invalid_ear", kErrBadPacket);
        return true;
      }
      const size_t idx = ear_index(ear);
      uint8_t pkt[kFittingPacketBytes];
      encode_fitting_packet(handoff_.control_snapshot().fitting[idx], ear,
                            static_cast<uint8_t>(FittingOp::Read), pkt);
      char hex[kFittingPacketBytes * 2 + 1];
      encode_hex(pkt, kFittingPacketBytes, hex);
      std::snprintf(out, cap, "OK FIT_READ ear=%s hex=%s",
                    ear == Ear::Left ? "left" : "right", hex);
      return true;
    }

    // BLEND <mode> <blend_pct> <auto_duck> <duck_db> <release_ms> <attack_ms> <rc> <rm> <rn>
    if (std::strcmp(cmd, "BLEND") == 0) {
      char mode_tok[16];
      const char* p = extract_word(line, mode_tok, sizeof(mode_tok));
      int mode_val = -1;
      if (std::strcmp(mode_tok, "0") == 0 || std::strcmp(mode_tok, "AMBIENT") == 0) mode_val = 0;
      else if (std::strcmp(mode_tok, "1") == 0 || std::strcmp(mode_tok, "BLEND") == 0) mode_val = 1;
      else if (std::strcmp(mode_tok, "2") == 0 || std::strcmp(mode_tok, "STREAM") == 0) mode_val = 2;
      if (mode_val < 0) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_blend_mode", kErrOutOfRange);
        return true;
      }

      unsigned long pct = 0, duck = 0, duck_db = 0, rel_ms = 0, att_ms = 0;
      unsigned long rc = 0, rm = 0, rn = 4;
      char* e = nullptr;
      auto next_ul = [&](unsigned long& dst) -> bool {
        while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
        if (!*p || *p == '-') return false;
        dst = std::strtoul(p, &e, 10);
        if (e == p) return false;
        p = e;
        return true;
      };
      if (!next_ul(pct) || !next_ul(duck) || !next_ul(duck_db) ||
          !next_ul(rel_ms) || !next_ul(att_ms) ||
          !next_ul(rc) || !next_ul(rm) || !next_ul(rn)) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_blend_args", kErrBadPacket);
        return true;
      }
      if (pct > 100 || duck > 1 || duck_db > 12 ||
          rel_ms < 100 || rel_ms > 1000 ||
          att_ms < 10 || att_ms > 500 ||
          rc > 4 || rm > 4 || rn > 4) {
        std::snprintf(out, cap, "ERR 0x%02X blend_out_of_range", kErrOutOfRange);
        return true;
      }

      DspSnapshot next = handoff_.control_snapshot();
      next.blend.mode = static_cast<BlendMode>(mode_val);
      next.blend.blend_pct = static_cast<uint8_t>(pct);
      next.blend.auto_duck = (duck != 0);
      next.blend.duck_db = static_cast<uint8_t>(duck_db);
      next.blend.release_ms = static_cast<uint16_t>(rel_ms);
      next.blend.attack_ms = static_cast<uint16_t>(att_ms);
      next.blend.rule_calls = static_cast<StreamRule>(rc);
      next.blend.rule_media = static_cast<StreamRule>(rm);
      next.blend.rule_notifications = static_cast<StreamRule>(rn);
      if (!handoff_.publish_parameter(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(
          out, cap,
          "OK BLEND mode=%d pct=%lu duck=%lu duck_db=%lu rel=%lu att=%lu rc=%lu rm=%lu rn=%lu",
          mode_val, pct, duck, duck_db, rel_ms, att_ms, rc, rm, rn);
      return true;
    }

    // COMFORT <wind> <own_voice> <masker_mode> <masker_level> [tap_double] [tap_triple]
    if (std::strcmp(cmd, "COMFORT") == 0) {
      const char* p = line;
      char* e = nullptr;
      auto next_ul = [&](unsigned long& dst) -> bool {
        while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
        if (!*p || *p == '-') return false;
        dst = std::strtoul(p, &e, 10);
        if (e == p) return false;
        p = e;
        return true;
      };
      unsigned long wind = 0, ov = 0, mlev = 0;
      if (!next_ul(wind) || !next_ul(ov)) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_comfort_args", kErrBadPacket);
        return true;
      }
      char mask_tok[16];
      p = extract_word(p, mask_tok, sizeof(mask_tok));
      int mask_val = -1;
      if (std::strcmp(mask_tok, "0") == 0 || std::strcmp(mask_tok, "OFF") == 0) mask_val = 0;
      else if (std::strcmp(mask_tok, "1") == 0 || std::strcmp(mask_tok, "PINK") == 0) mask_val = 1;
      else if (std::strcmp(mask_tok, "2") == 0 || std::strcmp(mask_tok, "BROWN") == 0) mask_val = 2;
      if (mask_val < 0 || !next_ul(mlev)) {
        std::snprintf(out, cap, "ERR 0x%02X invalid_comfort_args", kErrBadPacket);
        return true;
      }
      const DspSnapshot& cur = handoff_.control_snapshot();
      unsigned long td = cur.comfort.tap_double;
      unsigned long tt = cur.comfort.tap_triple;
      while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
      if (*p) {
        if (!next_ul(td)) {
          std::snprintf(out, cap, "ERR 0x%02X invalid_comfort_args", kErrBadPacket);
          return true;
        }
        while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
        if (*p && !next_ul(tt)) {
          std::snprintf(out, cap, "ERR 0x%02X invalid_comfort_args", kErrBadPacket);
          return true;
        }
      }
      if (wind > 1 || ov > 1 || mlev > 100 || td > 1 || tt > 3) {
        std::snprintf(out, cap, "ERR 0x%02X comfort_out_of_range", kErrOutOfRange);
        return true;
      }
      DspSnapshot next = cur;
      next.comfort.wind_mode = (wind != 0);
      next.comfort.own_voice = (ov != 0);
      next.comfort.masker_mode = static_cast<MaskerMode>(mask_val);
      next.comfort.masker_level = static_cast<uint8_t>(mlev);
      next.comfort.tap_double = static_cast<uint8_t>(td);
      next.comfort.tap_triple = static_cast<uint8_t>(tt);
      if (!handoff_.publish_parameter(next)) {
        std::snprintf(out, cap, "ERR 0x87 busy");
        return true;
      }
      std::snprintf(out, cap, "OK COMFORT wind=%lu ov=%lu mask=%d mlev=%lu td=%lu tt=%lu",
                    wind, ov, mask_val, mlev, td, tt);
      return true;
    }

    // LOG [raw_front|post_mpo|raw_post_mpo|diag_3ch] / STOP
    if (std::strcmp(cmd, "LOG") == 0) {
      LogSource src = LogSource::Diag3Ch;
      char src_tok[24];
      extract_word(line, src_tok, sizeof(src_tok));
      if (src_tok[0] != '\0') {
        if (std::strcmp(src_tok, "RAW_FRONT") == 0 || std::strcmp(src_tok, "0") == 0) {
          src = LogSource::RawFront;
        } else if (std::strcmp(src_tok, "POST_MPO") == 0 || std::strcmp(src_tok, "1") == 0) {
          src = LogSource::PostMpo;
        } else if (std::strcmp(src_tok, "RAW_POST_MPO") == 0 || std::strcmp(src_tok, "2") == 0) {
          src = LogSource::RawFrontAndPostMpo;
        } else if (std::strcmp(src_tok, "DIAG_3CH") == 0 || std::strcmp(src_tok, "3") == 0) {
          src = LogSource::Diag3Ch;
        } else {
          std::snprintf(out, cap, "ERR 0x%02X invalid_log_source", kErrOutOfRange);
          return true;
        }
      }
      bool ok = true;
      if (hooks_.set_logging_source) {
        ok = hooks_.set_logging_source(true, src, hooks_.ctx);
      } else if (hooks_.set_logging) {
        ok = hooks_.set_logging(true, hooks_.ctx);
      }
      if (ok) {
        logging_ = true;
        log_source_ = src;
        std::snprintf(out, cap, "OK LOG log=on src=%s ch=%u",
                      log_source_name(src),
                      static_cast<unsigned>(channels_for_log_source(src)));
      } else {
        std::snprintf(out, cap, "ERR 0x87 sd_unavailable");
      }
      return true;
    }

    if (std::strcmp(cmd, "STOP") == 0) {
      if (hooks_.set_logging_source) {
        hooks_.set_logging_source(false, log_source_, hooks_.ctx);
      } else if (hooks_.set_logging) {
        hooks_.set_logging(false, hooks_.ctx);
      }
      logging_ = false;
      std::snprintf(out, cap, "OK STOP log=off");
      return true;
    }

    std::snprintf(out, cap, "ERR 0x%02X unknown_command", kErrBadPacket);
    return true;
  }

 private:
  struct PendingMpo {
    bool active = false;
    int target = 2;
    float target_db = kDefaultMpoDbSpl;
    uint16_t token = 0;
  };

  uint16_t next_token() {
    token_state_ = static_cast<uint32_t>(token_state_ * 1664525u + 1013904223u);
    uint16_t tok = static_cast<uint16_t>((token_state_ >> 16) & 0xFFFFu);
    if (tok == 0) tok = 0x5A3Cu;
    return tok;
  }

  static const char* extract_word(const char* src, char* dst, size_t cap) {
    while (*src && std::isspace(static_cast<unsigned char>(*src))) ++src;
    size_t i = 0;
    while (*src && !std::isspace(static_cast<unsigned char>(*src)) && i + 1 < cap) {
      dst[i++] = static_cast<char>(std::toupper(static_cast<unsigned char>(*src++)));
    }
    dst[i] = '\0';
    while (*src && std::isspace(static_cast<unsigned char>(*src))) ++src;
    return src;
  }

  static bool parse_float(const char* s, float& out) {
    if (!s || !*s) return false;
    char* end = nullptr;
    float v = std::strtof(s, &end);
    if (end == s || !std::isfinite(v)) return false;
    out = v;
    return true;
  }

  static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }

  static bool decode_hex(const char* s, uint8_t* out, size_t expected_bytes) {
    while (*s && std::isspace(static_cast<unsigned char>(*s))) ++s;
    for (size_t i = 0; i < expected_bytes; ++i) {
      const int hi = hex_val(s[i * 2]);
      const int lo = hex_val(s[i * 2 + 1]);
      if (hi < 0 || lo < 0) return false;
      out[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    const char tail = s[expected_bytes * 2];
    return tail == '\0' || std::isspace(static_cast<unsigned char>(tail));
  }

  static void encode_hex(const uint8_t* in, size_t len, char* out) {
    static constexpr char kHex[] = "0123456789abcdef";
    for (size_t i = 0; i < len; ++i) {
      out[i * 2] = kHex[(in[i] >> 4) & 0x0Fu];
      out[i * 2 + 1] = kHex[in[i] & 0x0Fu];
    }
    out[len * 2] = '\0';
  }

  LockFreeAudioHandoff& handoff_;
  ProtocolHooks hooks_;
  EarFitting staged_fitting_[2] = {};
  bool staged_valid_[2] = {false, false};
  PendingMpo pending_mpo_;
  uint32_t token_state_ = 0x5011504Au;
  bool logging_ = false;
  LogSource log_source_ = LogSource::Diag3Ch;
};

}  // namespace solisona
