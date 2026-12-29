#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>

#include "../src/solisona_crc16.h"
#include "../src/solisona_dsp.h"
#include "../src/solisona_handoff.h"
#include "../src/solisona_protocol.h"
#include "../src/solisona_types.h"
#include "../src/solisona_wav_logger.h"

// Track heap allocations to prove zero-allocation audio ISR path
static std::atomic<uint64_t> g_alloc_count{0};

void* operator new(std::size_t sz) {
  g_alloc_count.fetch_add(1, std::memory_order_relaxed);
  void* p = std::malloc(sz ? sz : 1);
  if (!p) throw std::bad_alloc();
  return p;
}

void operator delete(void* p) noexcept {
  std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
  std::free(p);
}

namespace {

int g_passed = 0;
int g_failed = 0;

#define EXPECT_TRUE(cond)                                                     \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
      ++g_failed;                                                             \
      return;                                                                 \
    }                                                                         \
  } while (0)

#define EXPECT_NEAR(a, b, tol)                                                              \
  do {                                                                                      \
    const double _a = static_cast<double>(a);                                               \
    const double _b = static_cast<double>(b);                                               \
    if (std::fabs(_a - _b) > static_cast<double>(tol)) {                                    \
      std::fprintf(stderr, "FAIL [%s:%d]: |%.6f - %.6f| > %.6f\n", __FILE__, __LINE__, _a, \
                   _b, static_cast<double>(tol));                                           \
      ++g_failed;                                                                           \
      return;                                                                               \
    }                                                                                       \
  } while (0)

void run_test(const char* name, void (*fn)()) {
  const int before_fail = g_failed;
  fn();
  if (g_failed == before_fail) {
    ++g_passed;
    std::printf("  PASS  %s\n", name);
  } else {
    std::printf("  FAIL  %s\n", name);
  }
}

using namespace solisona;

void test_crc16_ccitt_false() {
  const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  EXPECT_TRUE(crc16_ccitt_false(check, sizeof(check)) == 0x29B1u);

  uint8_t buf[11];
  std::memcpy(buf, check, 9);
  append_crc16_le(buf, 9);
  EXPECT_TRUE(verify_crc16_le(buf, 11));
  buf[4] ^= 0x01u;
  EXPECT_TRUE(!verify_crc16_le(buf, 11));
}

void test_filterbank_flat_reconstruction() {
  Filterbank8 fb;
  fb.init(48000.0f);

  // Measure impulse response energy and sine magnitude at several frequencies
  constexpr size_t N = 2048;
  float energy = 0.0f;
  for (size_t i = 0; i < N; ++i) {
    float x = (i == 0) ? 1.0f : 0.0f;
    float bands[kBandCount];
    fb.split(x, bands);
    float sum = 0.0f;
    for (size_t b = 0; b < kBandCount; ++b) sum += bands[b];
    energy += sum * sum;
  }
  // All-pass impulse has exact unit energy (Parseval's theorem)
  EXPECT_NEAR(energy, 1.0f, 0.02f);

  // Test sine wave at 1 kHz and 4 kHz passes with unity gain (+/- 0.3 dB)
  for (float freq : {500.0f, 1000.0f, 3000.0f, 6000.0f}) {
    fb.reset();
    float in_sq = 0.0f, out_sq = 0.0f;
    for (size_t i = 0; i < 4096; ++i) {
      float x = std::sin(2.0f * kPi * freq * static_cast<float>(i) / 48000.0f);
      float bands[kBandCount];
      fb.split(x, bands);
      float y = 0.0f;
      for (size_t b = 0; b < kBandCount; ++b) y += bands[b];
      if (i >= 1024) {
        in_sq += x * x;
        out_sq += y * y;
      }
    }
    const float ratio_db = 10.0f * std::log10(out_sq / in_sq);
    EXPECT_NEAR(ratio_db, 0.0f, 0.3f);
  }
}

void test_wdrc_gain_curve_and_compression() {
  BandFit b{20.0f, 12.0f, 4.0f, 50.0f, 2.0f, 5.0f, 80.0f, 100.0f};
  // Expansion below 40 dB SPL: 20 - (2-1)*(40-30) = 10 dB
  EXPECT_NEAR(wdrc_gain_for_level(30.0f, b, 40.0f), 10.0f, 0.01f);
  // Linear 40..50 dB SPL
  EXPECT_NEAR(wdrc_gain_for_level(45.0f, b, 40.0f), 20.0f, 0.01f);
  // 50, 65, 80 dB SPL anchor points
  EXPECT_NEAR(wdrc_gain_for_level(50.0f, b, 40.0f), 20.0f, 0.01f);
  EXPECT_NEAR(wdrc_gain_for_level(65.0f, b, 40.0f), 12.0f, 0.01f);
  EXPECT_NEAR(wdrc_gain_for_level(80.0f, b, 40.0f), 4.0f, 0.01f);
  // Per-band MPO cap: at 98 dB SPL, output must not exceed 100 dB SPL -> gain <= 2 dB
  EXPECT_TRUE(98.0f + wdrc_gain_for_level(98.0f, b, 40.0f) <= 100.01f);

  // Real-time compression check: soft 2 kHz tone gets more gain than loud 2 kHz tone
  SolisonaDspEngine dsp;
  dsp.init(48000.0f);
  DspSnapshot snap = make_boot_snapshot();
  snap.calibration_valid = true;
  snap.armed = true;
  snap.safe_mute = false;
  snap.feedback_enabled = false;
  snap.mpo_ceiling_db_spl[0] = 108.0f;
  snap.mpo_ceiling_db_spl[1] = 108.0f;
  for (size_t i = 0; i < kBandCount; ++i) {
    snap.fitting[0].bands[i].band_mpo_db_spl = 108.0f;
  }

  auto measure_gain_db = [&](float input_db_spl) -> float {
    dsp.init(48000.0f);
    const float amp = std::pow(10.0f, (input_db_spl - kReceiverFullScaleSpl) / 20.0f);
    constexpr size_t kBlock = 128;
    float lf[kBlock], lr[kBlock], rf[kBlock], rr[kBlock], lo[kBlock], ro[kBlock];
    AudioTelemetry t;
    float in_sq = 0.0f, out_sq = 0.0f;
    for (int blk = 0; blk < 40; ++blk) {
      for (size_t i = 0; i < kBlock; ++i) {
        const size_t n = static_cast<size_t>(blk) * kBlock + i;
        const float x = amp * std::sin(2.0f * kPi * 2000.0f * static_cast<float>(n) / 48000.0f);
        lf[i] = x;
        lr[i] = x;
        rf[i] = x;
        rr[i] = x;
      }
      dsp.process_block(snap, blk == 0, lf, lr, rf, rr, lo, ro, kBlock, t);
      if (blk >= 25) {
        for (size_t i = 0; i < kBlock; ++i) {
          in_sq += lf[i] * lf[i];
          out_sq += lo[i] * lo[i];
        }
      }
    }
    return 10.0f * std::log10(out_sq / in_sq);
  };

  const float gain_soft = measure_gain_db(50.0f);
  const float gain_loud = measure_gain_db(80.0f);
  EXPECT_TRUE(gain_soft > gain_loud + 4.0f);
}

void test_endfire_beamformer_cardioid() {
  EndFireBeamformer bf;
  constexpr float fs = 48000.0f;
  bf.init(fs);
  const float tau = (kMicSpacingM / kSpeedOfSound) * fs;  // ~1.539 samples
  const float freq = 2000.0f;
  const float w = 2.0f * kPi * freq / fs;

  auto run_dir = [&](float sign) -> float {
    bf.reset();
    float sq = 0.0f;
    for (int i = 0; i < 2048; ++i) {
      // sign=+1: frontal wave hits front first, rear delayed by tau
      // sign=-1: rear wave hits rear first, front delayed by tau
      const float front = std::sin(w * static_cast<float>(i));
      const float rear = std::sin(w * (static_cast<float>(i) - sign * tau));
      const float y = bf.process(front, rear, BeamformerMode::Cardioid);
      if (i >= 512) sq += y * y;
    }
    return std::sqrt(sq / 1536.0f);
  };

  const float rms_front = run_dir(+1.0f);
  const float rms_rear = run_dir(-1.0f);
  const float fbr_db = 20.0f * std::log10(rms_front / (rms_rear + 1e-9f));
  EXPECT_TRUE(fbr_db > 15.0f);

  // Omni mode passes front directly
  bf.reset();
  EXPECT_NEAR(bf.process(0.42f, -0.9f, BeamformerMode::Omni), 0.42f, 1e-6f);
}

void test_adaptive_feedback_notch() {
  FeedbackNotch notch;
  constexpr float fs = 48000.0f;
  notch.init(fs);

  const float freq = 3200.0f;
  const float w = 2.0f * kPi * freq / fs;
  float early_sq = 0.0f, late_sq = 0.0f;
  for (int i = 0; i < 9600; ++i) {  // 200 ms
    const float x = 0.25f * std::sin(w * static_cast<float>(i));
    const float y = notch.process(x, true);
    if (i >= 100 && i < 300) early_sq += y * y;
    if (i >= 8000 && i < 9600) late_sq += y * y;
  }
  EXPECT_TRUE(notch.howl_active());
  EXPECT_NEAR(notch.detected_freq_hz(), freq, 120.0f);
  const float atten_db = 10.0f * std::log10((early_sq / 200.0f) / ((late_sq / 1600.0f) + 1e-12f));
  EXPECT_TRUE(atten_db > 14.0f);
}

void test_mpo_hard_clamp_and_boot_mute() {
  SolisonaDspEngine dsp;
  dsp.init(48000.0f);

  constexpr size_t kBlock = 128;
  float lf[kBlock], lr[kBlock], rf[kBlock], rr[kBlock], lo[kBlock], ro[kBlock];
  for (size_t i = 0; i < kBlock; ++i) {
    lf[i] = (i == 0) ? 1.0f : ((i == 1) ? -1.0f : 0.95f);
    lr[i] = lf[i];
    rf[i] = lf[i];
    rr[i] = lf[i];
  }
  lf[5] = std::nanf("");
  rf[6] = INFINITY;

  // 1. Boot snapshot is muted & uncalibrated -> exact zero output
  DspSnapshot boot = make_boot_snapshot();
  AudioTelemetry t;
  dsp.process_block(boot, true, lf, lr, rf, rr, lo, ro, kBlock, t);
  for (size_t i = 0; i < kBlock; ++i) {
    EXPECT_TRUE(lo[i] == 0.0f && ro[i] == 0.0f);
  }

  // 2. Armed + calibrated, even with a bogus snapshot trying mpo=130 dB SPL,
  //    firmware hard-clamps to <= 110.0 dB SPL!
  DspSnapshot hot = boot;
  hot.calibration_valid = true;
  hot.armed = true;
  hot.safe_mute = false;
  hot.mpo_ceiling_db_spl[0] = 100.0f;
  hot.mpo_ceiling_db_spl[1] = 135.0f;  // Attempted out-of-range bypass
  for (size_t b = 0; b < kBandCount; ++b) {
    hot.fitting[1].bands[b].band_mpo_db_spl = 135.0f;
  }

  const float max_l = mpo_ceiling_amplitude(100.0f, 0.0f);
  const float max_r = mpo_ceiling_amplitude(110.0f, 0.0f);  // Hard max 110 dB SPL
  dsp.process_block(hot, true, lf, lr, rf, rr, lo, ro, kBlock, t);

  for (size_t i = 0; i < kBlock; ++i) {
    EXPECT_TRUE(std::isfinite(lo[i]) && std::isfinite(ro[i]));
    EXPECT_TRUE(std::fabs(lo[i]) <= max_l + 1e-6f);
    EXPECT_TRUE(std::fabs(ro[i]) <= max_r + 1e-6f);
  }
  EXPECT_TRUE(t.clip_count > 0);
}

void test_lock_free_handoff_coalescing_barriers_and_zero_alloc() {
  LockFreeAudioHandoff handoff;
  SolisonaDspEngine dsp;
  dsp.init(48000.0f);

  // 1. Rapid coalescing stress test: 5000 slider drags before a single ISR poll
  for (int i = 0; i < 5000; ++i) {
    DspSnapshot s = handoff.control_snapshot();
    s.volume_trim_db[0] = -10.0f + static_cast<float>(i % 20) * 0.5f;
    EXPECT_TRUE(handoff.publish_parameter(s));
  }
  EXPECT_TRUE(handoff.coalesced_count() == 4999u);
  EXPECT_TRUE(handoff.active_pool_slots() <= 2u);

  // 2. Audio ISR poll + DSP block must perform ZERO heap allocations
  constexpr size_t kBlock = 128;
  float zeros[kBlock] = {}, lo[kBlock] = {}, ro[kBlock] = {};
  const uint64_t alloc_before = g_alloc_count.load(std::memory_order_relaxed);
  bool barrier = false;
  const DspSnapshot* active = handoff.poll_audio_isr(&barrier);
  AudioTelemetry telem;
  dsp.process_block(*active, barrier, zeros, zeros, zeros, zeros, lo, ro, kBlock, telem);
  handoff.publish_telemetry_isr(telem);
  const uint64_t alloc_after = g_alloc_count.load(std::memory_order_relaxed);
  EXPECT_TRUE(alloc_after == alloc_before);
  EXPECT_TRUE(!barrier);
  EXPECT_TRUE(active->generation == 5001u);

  // Reclaim displaced snapshot from control-owned return slot
  EXPECT_TRUE(handoff.reclaim_retired() == 1u);
  EXPECT_TRUE(handoff.active_pool_slots() == 1u);

  // 3. Ordered barriers: param tweak + 3 barriers in sequence -> none dropped
  DspSnapshot b1 = handoff.control_snapshot();
  b1.calibration_valid = true;
  EXPECT_TRUE(handoff.publish_barrier(b1));

  DspSnapshot b2 = handoff.control_snapshot();
  b2.armed = true;
  b2.safe_mute = false;
  EXPECT_TRUE(handoff.publish_barrier(b2));

  DspSnapshot b3 = handoff.control_snapshot();
  b3.program = Program::Restaurant;
  b3.beamformer_mode = BeamformerMode::Cardioid;
  EXPECT_TRUE(handoff.publish_barrier(b3));

  barrier = false;
  active = handoff.poll_audio_isr(&barrier);
  EXPECT_TRUE(barrier);
  EXPECT_TRUE(handoff.barriers_consumed() == 3u);
  EXPECT_TRUE(active->armed && active->program == Program::Restaurant &&
              active->beamformer_mode == BeamformerMode::Cardioid);
  EXPECT_TRUE(handoff.reclaim_retired() == 3u);
  EXPECT_TRUE(handoff.active_pool_slots() == 1u);
}

void test_serial_protocol_and_fitting_roundtrip() {
  LockFreeAudioHandoff handoff;
  SolisonaProtocol proto(handoff);
  char resp[512];

  // ARM refused before calibration
  EXPECT_TRUE(proto.handle_line("ARM", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x83") != nullptr);

  // CAL_SET then ARM succeeds
  EXPECT_TRUE(proto.handle_line("CAL_SET -1.5", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK CAL_SET cal=1 offset=-1.5") != nullptr);
  EXPECT_TRUE(proto.handle_line("ARM", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK ARM armed=1") != nullptr);

  // PROG 1 -> Restaurant -> Cardioid
  EXPECT_TRUE(proto.handle_line("PROG 1", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK PROG prog=1 beam=cardioid fb=1") != nullptr);

  // VOL & TONE
  EXPECT_TRUE(proto.handle_line("VOL L 3.5", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK VOL volL=3.5 volR=0.0") != nullptr);
  EXPECT_TRUE(proto.handle_line("TONE 2.0 -1.0 3.0", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK TONE bass=2.0 speech=-1.0 treble=3.0") != nullptr);

  // MPO > 110 rejected
  EXPECT_TRUE(proto.handle_line("MPO_REQ 110.5", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x80") != nullptr);

  // MPO raise requires two-step token
  EXPECT_TRUE(proto.handle_line("MPO_REQ left 106.0", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK MPO_PENDING ear=left req=106.0 token=") != nullptr);
  const char* tok_str = std::strstr(resp, "token=");
  EXPECT_TRUE(tok_str != nullptr);
  char tok_hex[16];
  std::strncpy(tok_hex, tok_str + 6, 4);
  tok_hex[4] = '\0';

  // Wrong token rejected
  EXPECT_TRUE(proto.handle_line("MPO_CONFIRM 0001", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x82") != nullptr);
  EXPECT_NEAR(handoff.control_snapshot().mpo_ceiling_db_spl[0], 100.0f, 0.01f);

  // Correct token applies
  char confirm_cmd[32];
  std::snprintf(confirm_cmd, sizeof(confirm_cmd), "MPO_CONFIRM %s", tok_hex);
  EXPECT_TRUE(proto.handle_line(confirm_cmd, resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK MPO_APPLIED ear=left mpoL=106.0") != nullptr);
  EXPECT_NEAR(handoff.control_snapshot().mpo_ceiling_db_spl[0], 106.0f, 0.01f);

  // Lowering MPO applies immediately without token
  EXPECT_TRUE(proto.handle_line("MPO_REQ left 96.0", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK MPO_APPLIED ear=left mpoL=96.0") != nullptr);

  // 138-byte GATT fitting table stage -> commit -> readback round-trip
  EarFitting custom = make_default_fitting(42);
  custom.bands[3].gain_soft_db = 24.50f;
  custom.bands[3].gain_conv_db = 16.25f;
  custom.bands[3].gain_loud_db = 8.75f;
  custom.bands[3].band_mpo_db_spl = 104.5f;
  uint8_t pkt[kFittingPacketBytes];
  encode_fitting_packet(custom, Ear::Right, static_cast<uint8_t>(FittingOp::Stage), pkt);

  char stage_cmd[320];
  std::strcpy(stage_cmd, "FIT_STAGE ");
  static constexpr char kHex[] = "0123456789abcdef";
  char* p = stage_cmd + std::strlen(stage_cmd);
  for (size_t i = 0; i < kFittingPacketBytes; ++i) {
    *p++ = kHex[(pkt[i] >> 4) & 0xF];
    *p++ = kHex[pkt[i] & 0xF];
  }
  *p = '\0';

  // Corrupt 1 hex nibble -> CRC mismatch
  char bad_cmd[320];
  std::strcpy(bad_cmd, stage_cmd);
  bad_cmd[20] = (bad_cmd[20] == '0') ? '1' : '0';
  EXPECT_TRUE(proto.handle_line(bad_cmd, resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x81") != nullptr);

  // Valid stage -> commit mismatch -> commit valid -> readback
  EXPECT_TRUE(proto.handle_line(stage_cmd, resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK FIT_STAGE ear=right table_id=42") != nullptr);

  EXPECT_TRUE(proto.handle_line("FIT_COMMIT right 99", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x86") != nullptr);

  EXPECT_TRUE(proto.handle_line("FIT_COMMIT right 42", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK FIT_COMMIT ear=right table_id=42") != nullptr);

  EXPECT_TRUE(proto.handle_line("FIT_READ right", resp, sizeof(resp)));
  const char* hex_ptr = std::strstr(resp, "hex=");
  EXPECT_TRUE(hex_ptr != nullptr);
  hex_ptr += 4;
  EXPECT_TRUE(std::strlen(hex_ptr) == kFittingPacketBytes * 2);

  // Decode readback and compare fields
  uint8_t rb_pkt[kFittingPacketBytes];
  for (size_t i = 0; i < kFittingPacketBytes; ++i) {
    auto hv = [](char c) -> uint8_t {
      return (c >= '0' && c <= '9') ? static_cast<uint8_t>(c - '0')
                                    : static_cast<uint8_t>(c - 'a' + 10);
    };
    rb_pkt[i] = static_cast<uint8_t>((hv(hex_ptr[i * 2]) << 4) | hv(hex_ptr[i * 2 + 1]));
  }
  EarFitting rb_fit;
  Ear rb_ear = Ear::Left;
  uint8_t rb_op = 0;
  EXPECT_TRUE(decode_fitting_packet(rb_pkt, rb_fit, rb_ear, rb_op) == 0);
  EXPECT_TRUE(rb_ear == Ear::Right);
  EXPECT_TRUE(rb_fit.table_id == 42);
  EXPECT_NEAR(rb_fit.bands[3].gain_soft_db, 24.50f, 0.01f);
  EXPECT_NEAR(rb_fit.bands[3].gain_conv_db, 16.25f, 0.01f);
  EXPECT_NEAR(rb_fit.bands[3].gain_loud_db, 8.75f, 0.01f);
  EXPECT_NEAR(rb_fit.bands[3].band_mpo_db_spl, 104.5f, 0.1f);

  // STATUS line contains all telemetry keys
  EXPECT_TRUE(proto.handle_line("STATUS", resp, sizeof(resp), 4.2f, 12));
  EXPECT_TRUE(std::strstr(resp, "STATUS armed=1 mute=0 cal=1") != nullptr);
  EXPECT_TRUE(std::strstr(resp, "prog=1 beam=cardioid") != nullptr);
  EXPECT_TRUE(std::strstr(resp, "cpu=4.2 mem=12") != nullptr);
}


void test_blend_mixer_modes_release_and_notification_ignore() {
  constexpr float fs = 48000.0f;
  BlendMixer mixer;
  mixer.init(fs);

  // 1. AmbientOnly ignores stream completely
  BlendConfig cfg;
  cfg.mode = BlendMode::AmbientOnly;
  cfg.blend_pct = 50;
  cfg.release_ms = 200;
  cfg.attack_ms = 20;
  for (int i = 0; i < 4800; ++i) {
    const float y = mixer.process(0.25f, 0.80f, cfg, StreamType::Media);
    EXPECT_NEAR(y, 0.25f, 1e-4f);
  }
  EXPECT_TRUE(mixer.applied_stream_pct() == 0);

  // 2. Notification with default rule_notifications=Ignore leaves room untouched
  mixer.reset();
  cfg.mode = BlendMode::StreamFocus;
  cfg.rule_notifications = StreamRule::Ignore;
  for (int i = 0; i < 4800; ++i) {
    const float y = mixer.process(0.30f, 0.90f, cfg, StreamType::Notification);
    EXPECT_NEAR(y, 0.30f, 1e-4f);
  }
  EXPECT_TRUE(!mixer.stream_detected());
  EXPECT_TRUE(mixer.applied_stream_pct() == 0);

  // 3. StreamFocus engages smoothly on active Media stream, then releases exponentially over 200 ms
  mixer.reset();
  cfg.mode = BlendMode::StreamFocus;
  cfg.attack_ms = 30;
  cfg.release_ms = 200;
  float last_active = 0.0f;
  for (int i = 0; i < 9600; ++i) {  // 200 ms active
    last_active = mixer.process(0.20f, 0.70f, cfg, StreamType::Media);
  }
  EXPECT_TRUE(mixer.stream_detected());
  EXPECT_TRUE(mixer.applied_stream_pct() >= 95);
  EXPECT_NEAR(last_active, 0.70f, 0.03f);

  // Now stream stops -> mid-release (~67 ms) should be partially back, after 250 ms mostly back to room
  float mid_y = 0.0f;
  for (int i = 0; i < 3200; ++i) {
    mid_y = mixer.process(0.20f, 0.0f, cfg, StreamType::None);
  }
  EXPECT_TRUE(mid_y > 0.05f && mid_y < 0.19f);

  float after_rel = 0.0f;
  for (int i = 0; i < 12000; ++i) {  // +250 ms
    after_rel = mixer.process(0.20f, 0.0f, cfg, StreamType::None);
  }
  EXPECT_NEAR(after_rel, 0.20f, 0.01f);
  EXPECT_TRUE(mixer.applied_stream_pct() <= 5);

  // 4. Blend mode (50% stream, auto_duck off vs on)
  mixer.reset();
  cfg.mode = BlendMode::Blend;
  cfg.blend_pct = 50;
  cfg.auto_duck = false;
  float y_noduck = 0.0f;
  for (int i = 0; i < 9600; ++i) {
    y_noduck = mixer.process(0.40f, 0.20f, cfg, StreamType::Call);
  }
  // Expected: 0.5*0.40 + 0.5*0.20 = 0.30
  EXPECT_NEAR(y_noduck, 0.30f, 0.02f);

  cfg.auto_duck = true;
  cfg.duck_db = 6;  // ~0.5x mic duck
  float y_duck = 0.0f;
  for (int i = 0; i < 9600; ++i) {
    y_duck = mixer.process(0.40f, 0.20f, cfg, StreamType::Call);
  }
  // Room component is ducked by 6 dB (~0.5x), so output is lower than y_noduck
  EXPECT_TRUE(y_duck < y_noduck - 0.05f);
}

void test_comfort_wind_own_voice_and_masker_mpo_clamp() {
  constexpr float fs = 48000.0f;
  constexpr size_t N = 24000;  // 0.5 s

  // 1. Dual-mic wind detector attenuates uncorrelated 180 Hz rumble
  WindNoiseProcessor wind;
  wind.init(fs);
  uint32_t rng = 0x13579BDFu;
  auto next_white = [&]() -> float {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return static_cast<float>(static_cast<int32_t>(rng)) * (1.0f / 2147483648.0f);
  };
  Biquad lp1 = Biquad::butterworth_lp(220.0f, fs);
  Biquad lp2 = Biquad::butterworth_lp(220.0f, fs);
  double in_e = 0.0, out_e = 0.0;
  for (size_t i = 0; i < N; ++i) {
    const float f_wind = lp1.process(next_white()) * 0.2f;
    const float r_wind = lp2.process(next_white()) * 0.2f;
    const float y = wind.process(f_wind, f_wind, r_wind, true);
    if (i > N / 2) {
      in_e += static_cast<double>(f_wind) * f_wind;
      out_e += static_cast<double>(y) * y;
    }
  }
  EXPECT_TRUE(wind.wind_detected());
  EXPECT_TRUE(out_e < in_e * 0.45);  // Significant LF rumble attenuation

  // 2. Own-voice gentle low-band attenuation at 200 Hz
  OwnVoiceProcessor ov;
  ov.init(fs);
  double ov_in = 0.0, ov_out = 0.0;
  for (size_t i = 0; i < N; ++i) {
    const float x = 0.1f * std::sin(2.0f * kPi * 200.0f * static_cast<float>(i) / fs);
    const float y = ov.process(x, true);
    if (i > N / 2) {
      ov_in += static_cast<double>(x) * x;
      ov_out += static_cast<double>(y) * y;
    }
  }
  const double ov_gain_db = 10.0 * std::log10(ov_out / ov_in);
  EXPECT_TRUE(ov_gain_db < -2.5 && ov_gain_db > -7.5);

  // 3. Pink & Brown masker + strict MPO hard clamp <= 110.0 dB SPL
  SolisonaDspEngine eng;
  eng.init(fs);
  DspSnapshot snap = make_boot_snapshot();
  snap.calibration_valid = true;
  snap.armed = true;
  snap.safe_mute = false;
  snap.mpo_ceiling_db_spl[0] = kMaxMpoDbSpl;
  snap.mpo_ceiling_db_spl[1] = kMaxMpoDbSpl;
  for (size_t b = 0; b < kBandCount; ++b) {
    snap.fitting[0].bands[b].band_mpo_db_spl = kMaxMpoDbSpl;
    snap.fitting[1].bands[b].band_mpo_db_spl = kMaxMpoDbSpl;
  }

  float zeros[128] = {};
  float loud[128] = {};
  float lo[128] = {};
  float ro[128] = {};
  for (size_t i = 0; i < 128; ++i) {
    loud[i] = 0.85f * std::sin(2.0f * kPi * 1000.0f * static_cast<float>(i) / fs);
  }

  // Pink masker alone produces audible output
  snap.comfort.masker_mode = MaskerMode::Pink;
  snap.comfort.masker_level = 60;
  AudioTelemetry telem;
  for (int blk = 0; blk < 20; ++blk) {
    eng.process_block(snap, blk == 0, zeros, zeros, zeros, zeros, lo, ro, 128, telem);
  }
  EXPECT_TRUE(telem.masker_active);
  EXPECT_TRUE(telem.peak_l > 0.005f);

  // Brown masker at max level (100) + loud 1 kHz room audio STILL hard-clamped by MPO
  snap.comfort.masker_mode = MaskerMode::Brown;
  snap.comfort.masker_level = 100;
  const float max_ceil = mpo_ceiling_amplitude(kMaxMpoDbSpl, 0.0f);
  for (int blk = 0; blk < 20; ++blk) {
    eng.process_block(snap, false, loud, loud, loud, loud, lo, ro, 128, telem);
    for (size_t i = 0; i < 128; ++i) {
      EXPECT_TRUE(std::isfinite(lo[i]));
      EXPECT_TRUE(std::fabs(lo[i]) <= max_ceil + 1e-6f);
      EXPECT_TRUE(std::fabs(ro[i]) <= max_ceil + 1e-6f);
    }
  }
}

void test_wav_logger_3ch_alignment_header_and_zero_isr_alloc() {
  // 1. Validate 44-byte 3-ch 48 kHz 16-bit PCM WAV header
  uint8_t hdr[44];
  build_wav_header(hdr, 48000u, 3u, 128u * 3u * 2u);
  EXPECT_TRUE(std::memcmp(hdr + 0, "RIFF", 4) == 0);
  EXPECT_TRUE(std::memcmp(hdr + 8, "WAVEfmt ", 8) == 0);
  EXPECT_TRUE(std::memcmp(hdr + 36, "data", 4) == 0);
  uint16_t ch = 0, bps = 0, align = 0;
  uint32_t sr = 0, br = 0, dbytes = 0;
  std::memcpy(&ch, hdr + 22, 2);
  std::memcpy(&sr, hdr + 24, 4);
  std::memcpy(&br, hdr + 28, 4);
  std::memcpy(&align, hdr + 32, 2);
  std::memcpy(&bps, hdr + 34, 2);
  std::memcpy(&dbytes, hdr + 40, 4);
  EXPECT_TRUE(ch == 3);
  EXPECT_TRUE(sr == 48000u);
  EXPECT_TRUE(align == 6);
  EXPECT_TRUE(br == 48000u * 6u);
  EXPECT_TRUE(bps == 16);
  EXPECT_TRUE(dbytes == 768u);

  // 2. Push 3-ch block in simulated ISR with 0 heap allocations and verify exact sample alignment
  static LockFreeWavLogger logger;
  logger.start(LogSource::Diag3Ch);

  float front[64], rear[64], mpo[64];
  for (size_t i = 0; i < 64; ++i) {
    front[i] = static_cast<float>(i) / 100.0f;
    rear[i] = -static_cast<float>(i) / 120.0f;
    mpo[i] = 0.25f + static_cast<float>(i) / 200.0f;
  }

  const uint64_t alloc_before = g_alloc_count.load(std::memory_order_relaxed);
  logger.push_block_isr(front, rear, mpo, 64);
  const uint64_t alloc_after = g_alloc_count.load(std::memory_order_relaxed);
  EXPECT_TRUE(alloc_after == alloc_before);  // Strictly 0 ISR heap allocations
  EXPECT_TRUE(logger.dropped_frames() == 0);
  EXPECT_TRUE(logger.available_frames() == 64);

  int16_t out[64 * 3];
  const size_t drained = logger.drain_interleaved(out, 64 * 3);
  EXPECT_TRUE(drained == 64 * 3);
  for (size_t i = 0; i < 64; ++i) {
    const int16_t exp_f = static_cast<int16_t>(std::lround(front[i] * 32767.0f));
    const int16_t exp_r = static_cast<int16_t>(std::lround(rear[i] * 32767.0f));
    const int16_t exp_m = static_cast<int16_t>(std::lround(mpo[i] * 32767.0f));
    EXPECT_TRUE(out[i * 3 + 0] == exp_f);
    EXPECT_TRUE(out[i * 3 + 1] == exp_r);
    EXPECT_TRUE(out[i * 3 + 2] == exp_m);
  }
  logger.stop();
}

void test_serial_blend_comfort_log_roundtrip() {
  struct HookState {
    bool on = false;
    LogSource src = LogSource::RawFront;
  } hstate;

  ProtocolHooks hooks;
  hooks.ctx = &hstate;
  hooks.set_logging_source = [](bool enable, LogSource src, void* ctx) -> bool {
    auto* st = static_cast<HookState*>(ctx);
    st->on = enable;
    st->src = src;
    return true;
  };
  hooks.get_log_label = [](void* ctx) -> const char* {
    auto* st = static_cast<HookState*>(ctx);
    return st->on ? "DIAG_001.WAV" : "off";
  };

  LockFreeAudioHandoff handoff;
  SolisonaProtocol proto(handoff, hooks);
  char resp[512];

  // Valid BLEND command
  EXPECT_TRUE(proto.handle_line("BLEND 1 65 1 8 250 40 0 2 4", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK BLEND mode=1 pct=65 duck=1 duck_db=8 rel=250 att=40 rc=0 rm=2 rn=4") != nullptr);
  const auto& b = handoff.control_snapshot().blend;
  EXPECT_TRUE(b.mode == BlendMode::Blend);
  EXPECT_TRUE(b.blend_pct == 65);
  EXPECT_TRUE(b.auto_duck);
  EXPECT_TRUE(b.duck_db == 8);
  EXPECT_TRUE(b.release_ms == 250);
  EXPECT_TRUE(b.attack_ms == 40);
  EXPECT_TRUE(b.rule_notifications == StreamRule::Ignore);

  // Out-of-range BLEND release_ms -> ERR 0x84
  EXPECT_TRUE(proto.handle_line("BLEND 1 50 1 6 50 40 0 0 4", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x84") != nullptr);

  // Valid COMFORT command
  EXPECT_TRUE(proto.handle_line("COMFORT 1 1 pink 35 1 2", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK COMFORT wind=1 ov=1 mask=1 mlev=35 td=1 tt=2") != nullptr);
  const auto& c = handoff.control_snapshot().comfort;
  EXPECT_TRUE(c.wind_mode);
  EXPECT_TRUE(c.own_voice);
  EXPECT_TRUE(c.masker_mode == MaskerMode::Pink);
  EXPECT_TRUE(c.masker_level == 35);
  EXPECT_TRUE(c.tap_triple == 2);

  // Default LOG -> diag_3ch (3 channels)
  EXPECT_TRUE(proto.handle_line("LOG", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK LOG log=on src=diag_3ch ch=3") != nullptr);
  EXPECT_TRUE(hstate.on && hstate.src == LogSource::Diag3Ch);

  // Explicit LOG post_mpo -> 1 channel
  EXPECT_TRUE(proto.handle_line("LOG post_mpo", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK LOG log=on src=post_mpo ch=1") != nullptr);
  EXPECT_TRUE(hstate.on && hstate.src == LogSource::PostMpo);

  // STATUS reflects blend, comfort, and log_src
  EXPECT_TRUE(proto.handle_line("STATUS", resp, sizeof(resp), 3.1f, 10));
  EXPECT_TRUE(std::strstr(resp, "blend_mode=1 blend_pct=65") != nullptr);
  EXPECT_TRUE(std::strstr(resp, "wind=1 ov=1 mask=1 mlev=35") != nullptr);
  EXPECT_TRUE(std::strstr(resp, "log_src=post_mpo") != nullptr);

  EXPECT_TRUE(proto.handle_line("STOP", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK STOP log=off") != nullptr);
  EXPECT_TRUE(!hstate.on);

  // Volume trim aligned to BLE GATT spec (-20..+10 dB)
  EXPECT_TRUE(proto.handle_line("VOL BOTH -20.0", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK VOL") != nullptr);
  EXPECT_TRUE(proto.handle_line("VOL BOTH 10.0", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "OK VOL") != nullptr);
  EXPECT_TRUE(proto.handle_line("VOL BOTH -20.5", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x84") != nullptr);
  EXPECT_TRUE(proto.handle_line("VOL BOTH 10.5", resp, sizeof(resp)));
  EXPECT_TRUE(std::strstr(resp, "ERR 0x84") != nullptr);

  // Fitting 0x0004 range bounds aligned to BLE GATT spec (CR 1..4, attack 0.1..100 ms, release 1..2000 ms)
  EarFitting bad_fit = make_default_fitting(9);
  uint8_t pkt[kFittingPacketBytes];
  Ear out_ear = Ear::Left;
  uint8_t out_op = 0;
  EarFitting decoded;

  bad_fit.bands[0].compression_ratio = 4.5f;
  encode_fitting_packet(bad_fit, Ear::Left, 1, pkt);
  EXPECT_TRUE(decode_fitting_packet(pkt, decoded, out_ear, out_op) == kErrOutOfRange);

  bad_fit = make_default_fitting(9);
  bad_fit.bands[0].attack_ms = 120.0f;
  encode_fitting_packet(bad_fit, Ear::Left, 1, pkt);
  EXPECT_TRUE(decode_fitting_packet(pkt, decoded, out_ear, out_op) == kErrOutOfRange);

  bad_fit = make_default_fitting(9);
  bad_fit.bands[0].release_ms = 2500.0f;
  encode_fitting_packet(bad_fit, Ear::Left, 1, pkt);
  EXPECT_TRUE(decode_fitting_packet(pkt, decoded, out_ear, out_op) == kErrOutOfRange);
}

}  // namespace

int main() {
  std::printf("Running Solisona Teensy 4.1 C++17 firmware unit tests...\n");
  run_test("crc16_ccitt_false", test_crc16_ccitt_false);
  run_test("filterbank_flat_reconstruction", test_filterbank_flat_reconstruction);
  run_test("wdrc_gain_curve_and_compression", test_wdrc_gain_curve_and_compression);
  run_test("endfire_beamformer_cardioid", test_endfire_beamformer_cardioid);
  run_test("adaptive_feedback_notch", test_adaptive_feedback_notch);
  run_test("mpo_hard_clamp_and_boot_mute", test_mpo_hard_clamp_and_boot_mute);
  run_test("lock_free_handoff_coalescing_barriers_and_zero_alloc",
           test_lock_free_handoff_coalescing_barriers_and_zero_alloc);
  run_test("serial_protocol_and_fitting_roundtrip", test_serial_protocol_and_fitting_roundtrip);
  run_test("blend_mixer_modes_release_and_notification_ignore",
           test_blend_mixer_modes_release_and_notification_ignore);
  run_test("comfort_wind_own_voice_and_masker_mpo_clamp",
           test_comfort_wind_own_voice_and_masker_mpo_clamp);
  run_test("wav_logger_3ch_alignment_header_and_zero_isr_alloc",
           test_wav_logger_3ch_alignment_header_and_zero_isr_alloc);
  run_test("serial_blend_comfort_log_roundtrip", test_serial_blend_comfort_log_roundtrip);
  std::printf("Result: %d passed, %d failed\n", g_passed, g_failed);
  return (g_failed == 0) ? 0 : 1;
}
