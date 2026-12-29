#pragma once

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "solisona_types.h"

namespace solisona {

// Build a standard 44-byte little-endian 16-bit PCM WAV header (1, 2, or 3 channels).
inline void build_wav_header(uint8_t out[44], uint32_t sample_rate_hz,
                             uint16_t num_channels, uint32_t data_bytes) {
  const uint16_t ch = (num_channels >= 1 && num_channels <= 3) ? num_channels : 1;
  const uint16_t bits_per_sample = 16;
  const uint16_t block_align = static_cast<uint16_t>(ch * (bits_per_sample / 8));
  const uint32_t byte_rate = sample_rate_hz * static_cast<uint32_t>(block_align);
  const uint32_t riff_size = data_bytes + 36u;
  const uint32_t fmt_size = 16u;
  const uint16_t audio_fmt = 1u;  // PCM

  std::memcpy(out + 0, "RIFF", 4);
  std::memcpy(out + 4, &riff_size, 4);
  std::memcpy(out + 8, "WAVEfmt ", 8);
  std::memcpy(out + 16, &fmt_size, 4);
  std::memcpy(out + 20, &audio_fmt, 2);
  std::memcpy(out + 22, &ch, 2);
  std::memcpy(out + 24, &sample_rate_hz, 4);
  std::memcpy(out + 28, &byte_rate, 4);
  std::memcpy(out + 32, &block_align, 2);
  std::memcpy(out + 34, &bits_per_sample, 2);
  std::memcpy(out + 36, "data", 4);
  std::memcpy(out + 40, &data_bytes, 4);
}

// Lock-free SPSC ring buffer for time-aligned 1/2/3-channel WAV capture.
// Zero heap allocations anywhere — audio ISR only writes into static ring_[]
// and advances head_ with release ordering; main loop drains from tail_.
class LockFreeWavLogger {
 public:
  // Power of two in frames; 4096 frames * 3 ch * 2 B = 24 KB static RAM (~85 ms @ 48 kHz)
  static constexpr size_t kRingFrames = 4096;
  static constexpr size_t kRingMask = kRingFrames - 1;
  static constexpr size_t kMaxChannels = 3;

  void start(LogSource source) {
    active_.store(false, std::memory_order_release);
    source_.store(static_cast<uint8_t>(source), std::memory_order_relaxed);
    head_.store(0, std::memory_order_relaxed);
    tail_.store(0, std::memory_order_relaxed);
    dropped_frames_.store(0, std::memory_order_relaxed);
    active_.store(true, std::memory_order_release);
  }

  void stop() {
    active_.store(false, std::memory_order_release);
  }

  bool active() const {
    return active_.load(std::memory_order_acquire);
  }

  LogSource source() const {
    return static_cast<LogSource>(source_.load(std::memory_order_relaxed));
  }

  uint16_t num_channels() const {
    return channels_for_log_source(source());
  }

  uint32_t dropped_frames() const {
    return dropped_frames_.load(std::memory_order_relaxed);
  }

  // Called from audio ISR: pushes n time-aligned frames with zero heap allocation.
  void push_block_isr(const float* raw_front, const float* raw_rear,
                      const float* post_mpo, size_t n) {
    if (!active_.load(std::memory_order_acquire)) return;

    const LogSource src = static_cast<LogSource>(source_.load(std::memory_order_relaxed));
    uint32_t head = head_.load(std::memory_order_relaxed);
    const uint32_t tail = tail_.load(std::memory_order_acquire);
    uint32_t dropped = 0;

    for (size_t i = 0; i < n; ++i) {
      if ((head - tail) >= kRingFrames) {
        ++dropped;
        continue;
      }
      const size_t slot = static_cast<size_t>(head & kRingMask) * kMaxChannels;
      const int16_t s_front = float_to_i16(raw_front ? raw_front[i] : 0.0f);
      const int16_t s_rear  = float_to_i16(raw_rear ? raw_rear[i] : 0.0f);
      const int16_t s_mpo   = float_to_i16(post_mpo ? post_mpo[i] : 0.0f);

      switch (src) {
        case LogSource::RawFront:
          ring_[slot + 0] = s_front;
          break;
        case LogSource::PostMpo:
          ring_[slot + 0] = s_mpo;
          break;
        case LogSource::RawFrontAndPostMpo:
          ring_[slot + 0] = s_front;
          ring_[slot + 1] = s_mpo;
          break;
        case LogSource::Diag3Ch:
          ring_[slot + 0] = s_front;
          ring_[slot + 1] = s_rear;
          ring_[slot + 2] = s_mpo;
          break;
      }
      ++head;
    }

    head_.store(head, std::memory_order_release);
    if (dropped > 0) {
      dropped_frames_.fetch_add(dropped, std::memory_order_relaxed);
    }
  }

  // Called from control/main loop: drains interleaved int16 samples into dst.
  // Returns the number of int16 samples written (always a multiple of num_channels()).
  size_t drain_interleaved(int16_t* dst, size_t max_samples) {
    const uint16_t ch = num_channels();
    if (!dst || max_samples < ch) return 0;

    const uint32_t head = head_.load(std::memory_order_acquire);
    uint32_t tail = tail_.load(std::memory_order_relaxed);
    const size_t max_frames = max_samples / ch;
    size_t written_frames = 0;

    while (tail != head && written_frames < max_frames) {
      const size_t slot = static_cast<size_t>(tail & kRingMask) * kMaxChannels;
      for (uint16_t c = 0; c < ch; ++c) {
        dst[written_frames * ch + c] = ring_[slot + c];
      }
      ++tail;
      ++written_frames;
    }

    tail_.store(tail, std::memory_order_release);
    return written_frames * ch;
  }

  size_t available_frames() const {
    const uint32_t head = head_.load(std::memory_order_acquire);
    const uint32_t tail = tail_.load(std::memory_order_relaxed);
    return static_cast<size_t>(head - tail);
  }

 private:
  static inline int16_t float_to_i16(float x) {
    const float clamped = clamp_f(x, -1.0f, 1.0f);
    const long v = std::lround(clamped * 32767.0f);
    if (v > 32767L) return 32767;
    if (v < -32768L) return -32768;
    return static_cast<int16_t>(v);
  }

  std::atomic<bool> active_{false};
  std::atomic<uint8_t> source_{static_cast<uint8_t>(LogSource::Diag3Ch)};
  std::atomic<uint32_t> head_{0};
  std::atomic<uint32_t> tail_{0};
  std::atomic<uint32_t> dropped_frames_{0};
  int16_t ring_[kRingFrames * kMaxChannels] = {};
};

}  // namespace solisona
