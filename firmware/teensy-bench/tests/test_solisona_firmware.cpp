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
  std::printf("Result: %d passed, %d failed\n", g_passed, g_failed);
  return (g_failed == 0) ? 0 : 1;
}
