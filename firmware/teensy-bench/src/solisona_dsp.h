#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "solisona_handoff.h"
#include "solisona_types.h"

namespace solisona {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kSqrt2 = 1.41421356237309504880f;
constexpr float kMicSpacingM = 0.011f;
constexpr float kSpeedOfSound = 343.0f;

// Direct Form II Transposed biquad (float32, NaN-safe)
struct Biquad {
  float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
  float a1 = 0.0f, a2 = 0.0f;
  float z1 = 0.0f, z2 = 0.0f;

  void reset() {
    z1 = 0.0f;
    z2 = 0.0f;
  }

  inline float process(float x) {
    const float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }

  static Biquad butterworth_lp(float fc, float fs) {
    Biquad q;
    const float k = std::tan(kPi * fc / fs);
    const float k2 = k * k;
    const float norm = 1.0f / (1.0f + kSqrt2 * k + k2);
    q.b0 = k2 * norm;
    q.b1 = 2.0f * q.b0;
    q.b2 = q.b0;
    q.a1 = 2.0f * (k2 - 1.0f) * norm;
    q.a2 = (1.0f - kSqrt2 * k + k2) * norm;
    return q;
  }

  static Biquad butterworth_hp(float fc, float fs) {
    Biquad q;
    const float k = std::tan(kPi * fc / fs);
    const float k2 = k * k;
    const float norm = 1.0f / (1.0f + kSqrt2 * k + k2);
    q.b0 = 1.0f * norm;
    q.b1 = -2.0f * q.b0;
    q.b2 = q.b0;
    q.a1 = 2.0f * (k2 - 1.0f) * norm;
    q.a2 = (1.0f - kSqrt2 * k + k2) * norm;
    return q;
  }

  // Exact 2nd-order all-pass matching LR4_LP(z) + LR4_HP(z)
  static Biquad lr4_allpass(float fc, float fs) {
    Biquad q;
    const float k = std::tan(kPi * fc / fs);
    const float k2 = k * k;
    const float norm = 1.0f / (1.0f + kSqrt2 * k + k2);
    q.a1 = 2.0f * (k2 - 1.0f) * norm;
    q.a2 = (1.0f - kSqrt2 * k + k2) * norm;
    q.b0 = q.a2;
    q.b1 = q.a1;
    q.b2 = 1.0f;
    return q;
  }

  // 1st-order low-shelf compensation for end-fire cardioid frontal rolloff
  static Biquad low_shelf_1st(float fc, float gain_db, float fs) {
    Biquad q;
    const float a = std::pow(10.0f, gain_db / 20.0f);
    const float k = std::tan(kPi * fc / fs);
    // Shelving transfer function H(s) = (s + a*w0) / (s + w0), scaled for unity HF
    const float norm = 1.0f / (1.0f + k);
    q.b0 = (1.0f + a * k) * norm;
    q.b1 = (a * k - 1.0f) * norm;
    q.b2 = 0.0f;
    q.a1 = (k - 1.0f) * norm;
    q.a2 = 0.0f;
    return q;
  }
};

struct LR4Filter {
  Biquad s1, s2;

  void init_lp(float fc, float fs) {
    s1 = Biquad::butterworth_lp(fc, fs);
    s2 = Biquad::butterworth_lp(fc, fs);
  }

  void init_hp(float fc, float fs) {
    s1 = Biquad::butterworth_hp(fc, fs);
    s2 = Biquad::butterworth_hp(fc, fs);
  }

  void reset() {
    s1.reset();
    s2.reset();
  }

  inline float process(float x) {
    return s2.process(s1.process(x));
  }
};

// 8-band causal LR4 filterbank with exact AP2 phase compensation
class Filterbank8 {
 public:
  static constexpr size_t kCrossovers = kBandCount - 1;

  void init(float fs) {
    for (size_t c = 0; c < kCrossovers; ++c) {
      const float fc = std::sqrt(kBandCentresHz[c] * kBandCentresHz[c + 1]);
      crossover_hz_[c] = fc;
      lp_[c].init_lp(fc, fs);
      hp_[c].init_hp(fc, fs);
    }
    // Lower band k gets all-pass sections for crossovers k+1 .. kCrossovers-1
    for (size_t k = 0; k < kCrossovers; ++k) {
      for (size_t c = k + 1; c < kCrossovers; ++c) {
        ap_[k][c] = Biquad::lr4_allpass(crossover_hz_[c], fs);
      }
    }
  }

  void reset() {
    for (size_t c = 0; c < kCrossovers; ++c) {
      lp_[c].reset();
      hp_[c].reset();
    }
    for (size_t k = 0; k < kCrossovers; ++k) {
      for (size_t c = k + 1; c < kCrossovers; ++c) {
        ap_[k][c].reset();
      }
    }
  }

  inline void split(float x, float bands[kBandCount]) {
    float rem = x;
    for (size_t c = 0; c < kCrossovers; ++c) {
      bands[c] = lp_[c].process(rem);
      rem = hp_[c].process(rem);
    }
    bands[kCrossovers] = rem;
    for (size_t k = 0; k < kCrossovers; ++k) {
      float b = bands[k];
      for (size_t c = k + 1; c < kCrossovers; ++c) {
        b = ap_[k][c].process(b);
      }
      bands[k] = b;
    }
  }

 private:
  float crossover_hz_[kCrossovers] = {};
  LR4Filter lp_[kCrossovers];
  LR4Filter hp_[kCrossovers];
  Biquad ap_[kCrossovers][kCrossovers];
};

// End-fire dual-mic cardioid beamformer (11 mm baseline, 3rd-order Lagrange delay)
class EndFireBeamformer {
 public:
  void init(float fs, float spacing_m = kMicSpacingM) {
    fs_ = fs;
    const float tau = (spacing_m / kSpeedOfSound) * fs;
    // 3rd-order Lagrange fractional delay FIR coefficients
    for (int i = 0; i < 4; ++i) {
      float h = 1.0f;
      for (int k = 0; k < 4; ++k) {
        if (k != i) {
          h *= (tau - static_cast<float>(k)) / static_cast<float>(i - k);
        }
      }
      delay_fir_[i] = h;
    }
    // Frontal +6 dB/oct rolloff compensation below ~2.5 kHz (capped at +18 dB)
    comp_ = Biquad::low_shelf_1st(2200.0f, 16.0f, fs);
    // Scale down by ~0.5 so 0 deg mid-band gain is ~0 dB
    frontal_norm_ = 0.5f;
    reset();
  }

  void reset() {
    for (float& s : rear_hist_) s = 0.0f;
    comp_.reset();
  }

  inline float process(float front, float rear, BeamformerMode mode) {
    // Keep rear delay line warm even in omni mode for click-free switching
    const float delayed_rear =
        delay_fir_[0] * rear +
        delay_fir_[1] * rear_hist_[0] +
        delay_fir_[2] * rear_hist_[1] +
        delay_fir_[3] * rear_hist_[2];
    rear_hist_[2] = rear_hist_[1];
    rear_hist_[1] = rear_hist_[0];
    rear_hist_[0] = rear;

    if (mode == BeamformerMode::Omni) {
      return front;
    }
    const float diff = (front - delayed_rear) * frontal_norm_;
    return comp_.process(diff);
  }

 private:
  float fs_ = kDefaultSampleRateHz;
  float delay_fir_[4] = {1.0f, 0.0f, 0.0f, 0.0f};
  float rear_hist_[3] = {0.0f, 0.0f, 0.0f};
  Biquad comp_;
  float frontal_norm_ = 0.5f;
};

// Zero-latency adaptive 2nd-order feedback notch with O(1) narrowband howling detector
class FeedbackNotch {
 public:
  void init(float fs) {
    fs_ = fs;
    hop_samples_ = static_cast<uint32_t>(std::lround(0.004f * fs));  // 4 ms hop
    if (hop_samples_ < 16) hop_samples_ = 16;
    hang_hops_ = static_cast<uint32_t>(std::lround(0.150f / (static_cast<float>(hop_samples_) / fs)));
    a_up_ = std::exp(-1.0f / (0.003f * fs));
    a_dn_ = std::exp(-1.0f / (0.040f * fs));
    max_depth_ = 1.0f - std::pow(10.0f, -30.0f / 20.0f);  // up to 30 dB notch
    min_level_ = std::pow(10.0f, -55.0f / 20.0f);
    det_hp_ = Biquad::butterworth_hp(1200.0f, fs);
    reset();
  }

  void reset() {
    z1_ = 0.0f;
    z2_ = 0.0f;
    depth_ = 0.0f;
    target_depth_ = 0.0f;
    freq_hz_ = 3000.0f;
    cos_w_ = std::cos(2.0f * kPi * freq_hz_ / fs_);
    hop_count_ = 0;
    sum_r0_ = 0.0f;
    sum_r1_ = 0.0f;
    sum_r2_ = 0.0f;
    prev1_ = 0.0f;
    prev2_ = 0.0f;
    consec_hits_ = 0;
    hang_ = 0;
    howl_active_ = false;
    det_hp_.reset();
  }

  inline float process(float x, bool enabled) {
    if (!enabled) {
      depth_ = a_dn_ * depth_;
      return x;
    }

    // Sidechain high-pass for howling detection above 1200 Hz
    const float s = det_hp_.process(x);
    sum_r0_ += s * s;
    sum_r1_ += s * prev1_;
    sum_r2_ += s * prev2_;
    prev2_ = prev1_;
    prev1_ = s;
    ++hop_count_;

    if (hop_count_ >= hop_samples_) {
      update_detector();
      hop_count_ = 0;
      sum_r0_ = 0.0f;
      sum_r1_ = 0.0f;
      sum_r2_ = 0.0f;
    }

    const float a = (target_depth_ > depth_) ? a_up_ : a_dn_;
    depth_ = a * depth_ + (1.0f - a) * target_depth_;

    // 2nd-order zero-latency notch matching sim/dsp/solisona_dsp/feedback.py
    constexpr float r = 0.94f;
    const float c = -2.0f * cos_w_;
    const float yn = x + z1_;
    z1_ = c * x - r * c * yn + z2_;
    z2_ = x - (r * r) * yn;
    return (1.0f - depth_) * x + depth_ * yn;
  }

  bool howl_active() const { return howl_active_; }
  float detected_freq_hz() const { return freq_hz_; }
  float current_depth() const { return depth_; }

 private:
  void update_detector() {
    const float n = static_cast<float>(hop_samples_);
    const float rms = std::sqrt(sum_r0_ / n);
    if (rms < min_level_ || sum_r0_ <= 1e-12f) {
      on_miss();
      return;
    }

    // Normalized lag-1 and lag-2 autocorrelation of sidechain
    const float c1 = clamp_f(sum_r1_ / sum_r0_, -0.9999f, 0.9999f);
    const float c2 = clamp_f(sum_r2_ / sum_r0_, -0.9999f, 0.9999f);
    const float est_freq = (fs_ / (2.0f * kPi)) * std::acos(c1);

    // For a pure sinusoid at frequency w:
    // E[(s[n] - 2*c1*s[n-1] + s[n-2])^2] / E[s^2] = 2 + 4*c1^2 - 8*c1^2 + 2*c2 = 2*(1 - 2*c1^2 + c2)
    // Pure tone has residual_ratio ~ 0; broadband/speech has residual_ratio >> 0.1
    const float residual_ratio = 2.0f * (1.0f - 2.0f * c1 * c1 + c2);
    const bool is_tonal = (residual_ratio >= -0.05f && residual_ratio < 0.12f);

    if (is_tonal && est_freq >= 1500.0f && est_freq <= 9500.0f) {
      ++consec_hits_;
      if (consec_hits_ >= 3) {
        freq_hz_ = est_freq;
        cos_w_ = c1;
        target_depth_ = max_depth_;
        hang_ = hang_hops_;
        howl_active_ = true;
      }
    } else {
      consec_hits_ = 0;
      on_miss();
    }
  }

  void on_miss() {
    if (hang_ > 0) {
      --hang_;
      target_depth_ = max_depth_;
      howl_active_ = true;
      return;
    }
    target_depth_ = 0.0f;
    howl_active_ = false;
  }

  float fs_ = kDefaultSampleRateHz;
  uint32_t hop_samples_ = 192;
  uint32_t hang_hops_ = 38;
  float a_up_ = 0.99f;
  float a_dn_ = 0.999f;
  float max_depth_ = 0.968f;
  float min_level_ = 0.00178f;

  Biquad det_hp_;
  float z1_ = 0.0f, z2_ = 0.0f;
  float depth_ = 0.0f, target_depth_ = 0.0f;
  float freq_hz_ = 3000.0f;
  float cos_w_ = 0.9238f;
  uint32_t hop_count_ = 0;
  float sum_r0_ = 0.0f, sum_r1_ = 0.0f, sum_r2_ = 0.0f;
  float prev1_ = 0.0f, prev2_ = 0.0f;
  uint32_t consec_hits_ = 0;
  uint32_t hang_ = 0;
  bool howl_active_ = false;
};

// Piecewise-linear static WDRC gain curve matching sim/dsp/solisona_dsp/wdrc.py
inline float wdrc_gain_for_level(float level_db_spl, const BandFit& band,
                                 float expansion_threshold_db_spl,
                                 float expansion_ratio = 2.0f) {
  const float g50 = band.gain_soft_db;
  const float g65 = band.gain_conv_db;
  const float g80 = band.gain_loud_db;
  const float knee = band.kneepoint_db_spl;
  const float exp_thr = expansion_threshold_db_spl;

  float g = 0.0f;
  if (level_db_spl < exp_thr) {
    g = g50 - (expansion_ratio - 1.0f) * (exp_thr - level_db_spl);
  } else if (level_db_spl <= knee) {
    g = g50;
  } else if (level_db_spl <= 65.0f) {
    const float span = (65.0f - knee > 1.0f) ? (65.0f - knee) : 15.0f;
    g = g50 + (g65 - g50) * (level_db_spl - knee) / span;
  } else {
    g = g65 + (g80 - g65) * (level_db_spl - 65.0f) / 15.0f;
  }

  // Per-band MPO cap (never above kMaxMpoDbSpl)
  const float band_mpo = (band.band_mpo_db_spl < kMaxMpoDbSpl) ? band.band_mpo_db_spl : kMaxMpoDbSpl;
  if (level_db_spl + g > band_mpo) {
    g = band_mpo - level_db_spl;
  }
  return g;
}

// Compute brick-wall linear ceiling amplitude from MPO dB SPL and IEC 711 coupler offset
inline float mpo_ceiling_amplitude(float mpo_db_spl, float coupler_offset_db) {
  const float safe_mpo = clamp_f(mpo_db_spl, kMinMpoDbSpl, kMaxMpoDbSpl);
  const float full_scale = kReceiverFullScaleSpl + clamp_f(coupler_offset_db, kMinCalOffsetDb, kMaxCalOffsetDb);
  const float amp = std::pow(10.0f, (safe_mpo - full_scale) / 20.0f);
  return clamp_f(amp, 0.0001f, 1.0f);
}

// Dual-mic wind-noise detector & low-frequency rumble roll-off (GATT 0x0008)
// Real acoustic waves below 350 Hz across 11 mm mic spacing have wavelength > 1 m,
// so front & rear mics are highly correlated (coherence > 0.7). Uncorrelated wind
// turbulence drops coherence below ~0.45 while carrying strong LF energy.
class WindNoiseProcessor {
 public:
  void init(float fs) {
    fs_ = fs;
    lp_f_ = Biquad::butterworth_lp(350.0f, fs);
    lp_r_ = Biquad::butterworth_lp(350.0f, fs);
    hp_rumble_ = Biquad::butterworth_hp(350.0f, fs);
    a_coh_ = std::exp(-1.0f / (0.020f * fs));
    a_att_ = std::exp(-1.0f / (0.025f * fs));
    a_rel_ = std::exp(-1.0f / (0.150f * fs));
    reset();
  }

  void reset() {
    lp_f_.reset();
    lp_r_.reset();
    hp_rumble_.reset();
    pf_ = 0.0f;
    pr_ = 0.0f;
    pfr_ = 0.0f;
    wind_mix_ = 0.0f;
  }

  inline float process(float x, float f_hp, float r_hp, bool enabled) {
    const float lf_f = lp_f_.process(f_hp);
    const float lf_r = lp_r_.process(r_hp);
    pf_ = a_coh_ * pf_ + (1.0f - a_coh_) * (lf_f * lf_f);
    pr_ = a_coh_ * pr_ + (1.0f - a_coh_) * (lf_r * lf_r);
    pfr_ = a_coh_ * pfr_ + (1.0f - a_coh_) * (lf_f * lf_r);

    const float denom = std::sqrt(pf_ * pr_) + 1e-12f;
    const float coh = pfr_ / denom;
    const bool wind_now = enabled && ((pf_ + pr_) > 1e-6f) && (coh < 0.45f);

    const float target = wind_now ? 1.0f : 0.0f;
    const float a = (target > wind_mix_) ? a_att_ : a_rel_;
    wind_mix_ = a * wind_mix_ + (1.0f - a) * target;

    const float hp = hp_rumble_.process(x);
    if (wind_mix_ <= 1e-4f) return x;
    return (1.0f - wind_mix_) * x + wind_mix_ * hp;
  }

  bool wind_detected() const { return wind_mix_ > 0.25f; }
  float wind_mix() const { return wind_mix_; }

 private:
  float fs_ = kDefaultSampleRateHz;
  Biquad lp_f_, lp_r_, hp_rumble_;
  float a_coh_ = 0.999f;
  float a_att_ = 0.999f;
  float a_rel_ = 0.999f;
  float pf_ = 0.0f, pr_ = 0.0f, pfr_ = 0.0f;
  float wind_mix_ = 0.0f;
};

// Gentle own-voice low-band reduction (-6 dB shelf below ~400 Hz, GATT 0x0008)
class OwnVoiceProcessor {
 public:
  void init(float fs) {
    shelf_ = Biquad::low_shelf_1st(400.0f, -6.0f, fs);
    alpha_ = std::exp(-1.0f / (0.020f * fs));
    reset();
  }

  void reset() {
    shelf_.reset();
    mix_ = 0.0f;
  }

  inline float process(float x, bool enabled) {
    const float target = enabled ? 1.0f : 0.0f;
    mix_ = alpha_ * mix_ + (1.0f - alpha_) * target;
    const float y = shelf_.process(x);
    if (mix_ <= 1e-4f) return x;
    return (1.0f - mix_) * x + mix_ * y;
  }

 private:
  Biquad shelf_;
  float alpha_ = 0.999f;
  float mix_ = 0.0f;
};

// Zero-allocation on-ear tinnitus / focus masker (Paul Kellet pink + brown noise)
// Always mixed post-WDRC / pre-MPO so the hard <= 110.0 dB SPL ceiling still protects the ear.
class TinnitusMasker {
 public:
  void init(float fs) {
    alpha_ = std::exp(-1.0f / (0.020f * fs));
    reset();
  }

  void reset() {
    b0_ = b1_ = b2_ = b3_ = b4_ = b5_ = b6_ = 0.0f;
    brown_ = 0.0f;
    gain_ = 0.0f;
    rng_ = 0x5011504Au;
  }

  inline float next_sample(MaskerMode mode, uint8_t level_0_100) {
    const float norm_lvl = clamp_f(static_cast<float>(level_0_100) * 0.01f, 0.0f, 1.0f);
    // Quadratic taper up to ~0.35 peak (~-12 dBFS RMS at level=100, gentle at 20)
    const float target_gain = (mode == MaskerMode::Off) ? 0.0f : (0.35f * norm_lvl * norm_lvl);
    gain_ = alpha_ * gain_ + (1.0f - alpha_) * target_gain;
    if (gain_ <= 1e-6f) return 0.0f;

    // xorshift32 white noise in [-1, 1]
    uint32_t x = rng_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_ = x;
    const float white = static_cast<float>(static_cast<int32_t>(x)) * (1.0f / 2147483648.0f);

    if (mode == MaskerMode::Pink) {
      b0_ = 0.99886f * b0_ + white * 0.0555179f;
      b1_ = 0.99332f * b1_ + white * 0.0750759f;
      b2_ = 0.96900f * b2_ + white * 0.1538520f;
      b3_ = 0.86650f * b3_ + white * 0.3104856f;
      b4_ = 0.55000f * b4_ + white * 0.5329522f;
      b5_ = -0.7616f * b5_ - white * 0.0168980f;
      const float pink = (b0_ + b1_ + b2_ + b3_ + b4_ + b5_ + b6_ + white * 0.5362f) * 0.11f;
      b6_ = white * 0.115926f;
      return clamp_f(pink, -1.0f, 1.0f) * gain_;
    }

    // Brown noise (leaky integrator)
    brown_ = clamp_f(0.985f * brown_ + white * 0.06f, -1.0f, 1.0f);
    return brown_ * gain_;
  }

  bool active() const { return gain_ > 1e-4f; }

 private:
  float alpha_ = 0.999f;
  float gain_ = 0.0f;
  float b0_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f, b3_ = 0.0f, b4_ = 0.0f, b5_ = 0.0f, b6_ = 0.0f;
  float brown_ = 0.0f;
  uint32_t rng_ = 0x5011504Au;
};

// GATT 0x0007 Mic / Stream Blend Mixer with fast exponential release & per-type rules
class BlendMixer {
 public:
  void init(float fs) {
    fs_ = fs;
    a_det_ = std::exp(-1.0f / (0.005f * fs));
    reset();
  }

  void reset() {
    stream_env_ = 0.0f;
    gate_ = 0.0f;
    applied_stream_pct_ = 0;
    stream_detected_ = false;
    active_type_ = StreamType::None;
  }

  inline float process(float room_sig, float stream_sig, const BlendConfig& cfg,
                       StreamType stream_type) {
    const float abs_s = std::fabs(stream_sig);
    stream_env_ = a_det_ * stream_env_ + (1.0f - a_det_) * abs_s;
    const bool raw_detected = (stream_env_ > 1e-4f);
    const StreamType eff_type =
        raw_detected ? ((stream_type == StreamType::None) ? StreamType::Media : stream_type)
                     : StreamType::None;

    // Resolve per-type rule
    StreamRule rule = StreamRule::FollowMode;
    switch (eff_type) {
      case StreamType::Call: rule = cfg.rule_calls; break;
      case StreamType::Media: rule = cfg.rule_media; break;
      case StreamType::Notification: rule = cfg.rule_notifications; break;
      case StreamType::None: rule = StreamRule::FollowMode; break;
    }

    const bool ignored = (rule == StreamRule::Ignore);
    const bool active = raw_detected && !ignored;
    stream_detected_ = active;
    active_type_ = active ? eff_type : StreamType::None;

    BlendMode eff_mode = cfg.mode;
    if (rule == StreamRule::ForceAmbient) eff_mode = BlendMode::AmbientOnly;
    else if (rule == StreamRule::ForceBlend) eff_mode = BlendMode::Blend;
    else if (rule == StreamRule::ForceStreamFocus) eff_mode = BlendMode::StreamFocus;

    // Exponential attack / release crossfade (default 50 ms attack, 200 ms release)
    const float att_ms = clamp_f(static_cast<float>(cfg.attack_ms), 10.0f, 500.0f);
    const float rel_ms = clamp_f(static_cast<float>(cfg.release_ms), 100.0f, 1000.0f);
    const float a_att = std::exp(-3.0f / (att_ms * 1e-3f * fs_));
    const float a_rel = std::exp(-3.0f / (rel_ms * 1e-3f * fs_));

    const float target_gate = (active && eff_mode != BlendMode::AmbientOnly) ? 1.0f : 0.0f;
    const float a = (target_gate > gate_) ? a_att : a_rel;
    gate_ = a * gate_ + (1.0f - a) * target_gate;

    float mic_target = 1.0f;
    float stream_target = 0.0f;
    if (eff_mode == BlendMode::StreamFocus) {
      mic_target = 0.0f;
      stream_target = 1.0f;
    } else if (eff_mode == BlendMode::Blend) {
      const float s = clamp_f(static_cast<float>(cfg.blend_pct), 0.0f, 100.0f) * 0.01f;
      stream_target = s;
      float mic_base = 1.0f - s;
      if (cfg.auto_duck && cfg.duck_db > 0) {
        const float duck_db = clamp_f(static_cast<float>(cfg.duck_db), 0.0f, 12.0f);
        mic_base *= std::pow(10.0f, -duck_db * 0.05f);
      }
      mic_target = mic_base;
    }

    const float mic_gain = 1.0f + gate_ * (mic_target - 1.0f);
    const float stream_gain = gate_ * stream_target;
    applied_stream_pct_ =
        static_cast<uint8_t>(std::lround(clamp_f(stream_gain, 0.0f, 1.0f) * 100.0f));
    return mic_gain * room_sig + stream_gain * stream_sig;
  }

  uint8_t applied_stream_pct() const { return applied_stream_pct_; }
  bool stream_detected() const { return stream_detected_; }
  StreamType active_type() const { return active_type_; }
  float gate() const { return gate_; }

 private:
  float fs_ = kDefaultSampleRateHz;
  float a_det_ = 0.99f;
  float stream_env_ = 0.0f;
  float gate_ = 0.0f;
  uint8_t applied_stream_pct_ = 0;
  bool stream_detected_ = false;
  StreamType active_type_ = StreamType::None;
};

// Per-ear real-time DSP processor
class EarDsp {
 public:
  void init(float fs) {
    fs_ = fs;
    front_hp_ = Biquad::butterworth_hp(100.0f, fs);
    rear_hp_ = Biquad::butterworth_hp(100.0f, fs);
    beam_.init(fs);
    wind_.init(fs);
    own_voice_.init(fs);
    fb_.init(fs);
    notch_.init(fs);
    masker_.init(fs);
    blend_.init(fs);
    reset_states();
  }

  void reset_states() {
    front_hp_.reset();
    rear_hp_.reset();
    beam_.reset();
    wind_.reset();
    own_voice_.reset();
    fb_.reset();
    notch_.reset();
    masker_.reset();
    blend_.reset();
    for (float& e : env_pow_) e = 0.0f;
  }

  void reset_transient() {
    notch_.reset();
  }

  // Process one float32 sample through the complete ear chain (zero heap allocation).
  // Hard brick-wall MPO ceiling is ALWAYS last — after Blend and Tinnitus Masker.
  inline float process_sample(const DspSnapshot& snap, const EarFitting& fit,
                              float full_scale, float ceiling,
                              const float a_att[kBandCount], const float a_rel[kBandCount],
                              const float band_offset_db[kBandCount],
                              float front_x, float rear_x, float stream_x,
                              StreamType stream_type, uint32_t& out_clips) {
    const float f_hp = front_hp_.process(front_x);
    const float r_hp = rear_hp_.process(rear_x);
    const float beamed = beam_.process(f_hp, r_hp, snap.beamformer_mode);
    const float wind_clean = wind_.process(beamed, f_hp, r_hp, snap.comfort.wind_mode);
    const float ov_clean = own_voice_.process(wind_clean, snap.comfort.own_voice);

    float bands[kBandCount];
    fb_.split(ov_clean, bands);

    float summed = 0.0f;
    for (size_t b = 0; b < kBandCount; ++b) {
      const float xb = bands[b];
      const float p = xb * xb;
      const float a = (p > env_pow_[b]) ? a_att[b] : a_rel[b];
      env_pow_[b] = a * env_pow_[b] + (1.0f - a) * p;

      const float rms = std::sqrt(env_pow_[b]);
      const float rms_scaled = (rms * kSqrt2 > 1e-12f) ? (rms * kSqrt2) : 1e-12f;
      const float level_db_spl = 20.0f * std::log10(rms_scaled) + full_scale;

      const float g_db = wdrc_gain_for_level(
          level_db_spl, fit.bands[b], fit.expansion_threshold_db_spl) + band_offset_db[b];
      const float g_lin = std::pow(10.0f, g_db * 0.05f);
      summed += xb * g_lin;
    }

    const float cleaned = notch_.process(summed, snap.feedback_enabled);
    const float mixed = blend_.process(cleaned, stream_x, snap.blend, stream_type);
    const float masked = mixed + masker_.next_sample(snap.comfort.masker_mode,
                                                     snap.comfort.masker_level);

    // Brick-wall hard MPO limiter + NaN/Inf silence guard (strictly last!)
    float y = masked;
    if (!std::isfinite(y)) {
      y = 0.0f;
      ++out_clips;
    } else if (y > ceiling) {
      y = ceiling;
      ++out_clips;
    } else if (y < -ceiling) {
      y = -ceiling;
      ++out_clips;
    }
    return y;
  }

  // Process one block of float32 samples (zero heap allocation)
  void process_block(const DspSnapshot& snap, size_t ear_idx,
                     const float* front_in, const float* rear_in,
                     float* out, size_t n,
                     float& out_rms_db_spl, float& out_peak,
                     float& out_ceiling, uint32_t& out_clips,
                     const float* stream_in = nullptr,
                     StreamType stream_type = StreamType::None) {
    const float full_scale = kReceiverFullScaleSpl +
                             clamp_f(snap.coupler_offset_db, kMinCalOffsetDb, kMaxCalOffsetDb);
    const EarFitting& fit = snap.fitting[ear_idx];
    // Effective broadband ceiling: stricter of user MPO and lowest band MPO, always <= 110.0 dB SPL
    float eff_mpo = snap.mpo_ceiling_db_spl[ear_idx];
    for (size_t b = 0; b < kBandCount; ++b) {
      if (fit.bands[b].band_mpo_db_spl < eff_mpo) {
        eff_mpo = fit.bands[b].band_mpo_db_spl;
      }
    }
    const float ceiling = mpo_ceiling_amplitude(eff_mpo, snap.coupler_offset_db);
    out_ceiling = ceiling;

    // Hard safety mute gate: boot-muted, SafeMute, or uncalibrated => exact zero output
    if (!snap.armed || snap.safe_mute || !snap.calibration_valid) {
      for (size_t i = 0; i < n; ++i) out[i] = 0.0f;
      out_rms_db_spl = -96.0f;
      out_peak = 0.0f;
      return;
    }

    // Precompute per-band envelope coefficients and tone+volume offsets once per block
    float a_att[kBandCount];
    float a_rel[kBandCount];
    float band_offset_db[kBandCount];
    const float vol_db = clamp_f(snap.volume_trim_db[ear_idx], kMinVolumeDb, kMaxVolumeDb);
    for (size_t b = 0; b < kBandCount; ++b) {
      const float att_s = (fit.bands[b].attack_ms > 0.5f ? fit.bands[b].attack_ms : 0.5f) * 1e-3f;
      const float rel_s = (fit.bands[b].release_ms > 5.0f ? fit.bands[b].release_ms : 5.0f) * 1e-3f;
      a_att[b] = std::exp(-1.0f / (att_s * fs_));
      a_rel[b] = std::exp(-1.0f / (rel_s * fs_));

      // 3-band tone tilt mapped across the 8 bands: bass (0-1), speech (2-4), treble (5-7)
      float tone = 0.0f;
      if (b <= 1) tone = snap.tone_bass_db;
      else if (b <= 4) tone = snap.tone_speech_db;
      else tone = snap.tone_treble_db;
      band_offset_db[b] = vol_db + clamp_f(tone, kMinToneDb, kMaxToneDb);
    }

    float sum_sq = 0.0f;
    float peak = 0.0f;

    for (size_t i = 0; i < n; ++i) {
      const float y = process_sample(
          snap, fit, full_scale, ceiling, a_att, a_rel, band_offset_db,
          front_in[i], rear_in ? rear_in[i] : 0.0f,
          stream_in ? stream_in[i] : 0.0f, stream_type, out_clips);
      out[i] = y;
      sum_sq += y * y;
      const float ay = std::fabs(y);
      if (ay > peak) peak = ay;
    }

    out_peak = peak;
    const float block_rms = std::sqrt(sum_sq / static_cast<float>(n > 0 ? n : 1));
    if (block_rms <= 1e-10f) {
      out_rms_db_spl = -96.0f;
    } else {
      out_rms_db_spl = 20.0f * std::log10(block_rms * kSqrt2) + full_scale;
    }
  }

  const FeedbackNotch& notch() const { return notch_; }
  const WindNoiseProcessor& wind() const { return wind_; }
  const TinnitusMasker& masker() const { return masker_; }
  const BlendMixer& blend() const { return blend_; }

 private:
  float fs_ = kDefaultSampleRateHz;
  Biquad front_hp_, rear_hp_;
  EndFireBeamformer beam_;
  WindNoiseProcessor wind_;
  OwnVoiceProcessor own_voice_;
  Filterbank8 fb_;
  FeedbackNotch notch_;
  TinnitusMasker masker_;
  BlendMixer blend_;
  float env_pow_[kBandCount] = {};
};

class SolisonaDspEngine {
 public:
  void init(float fs = kDefaultSampleRateHz) {
    fs_ = fs;
    ear_[0].init(fs);
    ear_[1].init(fs);
    clip_count_ = 0;
    blocks_processed_ = 0;
    last_beam_ = BeamformerMode::Omni;
    last_armed_ = false;
  }

  void process_block(const DspSnapshot& snap, bool barrier_applied,
                     const float* l_front, const float* l_rear,
                     const float* r_front, const float* r_rear,
                     float* l_out, float* r_out, size_t n,
                     AudioTelemetry& telem,
                     const float* l_stream = nullptr,
                     const float* r_stream = nullptr,
                     StreamType stream_type = StreamType::None) {
    if (barrier_applied) {
      if (!snap.armed || snap.safe_mute || snap.beamformer_mode != last_beam_ ||
          snap.armed != last_armed_) {
        ear_[0].reset_transient();
        ear_[1].reset_transient();
      }
      last_beam_ = snap.beamformer_mode;
      last_armed_ = snap.armed;
    }

    float rms_l = -96.0f, rms_r = -96.0f;
    float peak_l = 0.0f, peak_r = 0.0f;
    float ceil_l = 0.0f, ceil_r = 0.0f;

    ear_[0].process_block(snap, 0, l_front, l_rear, l_out, n, rms_l, peak_l, ceil_l, clip_count_,
                          l_stream, stream_type);
    ear_[1].process_block(snap, 1, r_front, r_rear, r_out, n, rms_r, peak_r, ceil_r, clip_count_,
                          r_stream, stream_type);

    ++blocks_processed_;
    telem.rms_l_db_spl = rms_l;
    telem.rms_r_db_spl = rms_r;
    telem.peak_l = peak_l;
    telem.peak_r = peak_r;
    telem.ceiling_l = ceil_l;
    telem.ceiling_r = ceil_r;
    telem.clip_count = clip_count_;
    telem.blocks_processed = blocks_processed_;
    telem.active_generation = snap.generation;
    telem.applied_stream_pct = ear_[0].blend().applied_stream_pct();
    telem.active_stream_type = static_cast<uint8_t>(ear_[0].blend().active_type());
    telem.stream_detected = ear_[0].blend().stream_detected() || ear_[1].blend().stream_detected();
    telem.wind_detected = ear_[0].wind().wind_detected() || ear_[1].wind().wind_detected();
    telem.masker_active = ear_[0].masker().active() || ear_[1].masker().active();
  }

  const EarDsp& ear(size_t idx) const { return ear_[idx & 1u]; }

 private:
  float fs_ = kDefaultSampleRateHz;
  EarDsp ear_[2];
  uint32_t clip_count_ = 0;
  uint32_t blocks_processed_ = 0;
  BeamformerMode last_beam_ = BeamformerMode::Omni;
  bool last_armed_ = false;
};

}  // namespace solisona
