#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "solisona_types.h"

namespace solisona {

// Lock-free real-time audio state handoff with control-owned return slots.
//
// Design (inspired by playback-publication-ownership):
// - All DspSnapshot instances and ReturnSlot envelopes live in fixed pre-allocated
//   arrays: zero heap allocation or deallocation anywhere, especially in the audio ISR.
// - Before publishing a snapshot, the control thread binds a control-owned ReturnSlot
//   to the publication. When the audio ISR swaps in the new snapshot, it drops the
//   displaced snapshot pointer into that ReturnSlot for off-ISR retirement.
// - Coalescing vs ordered barriers:
//   * Plain parameter tweaks (volume, tone, WDRC band sliders) publish to the
//     coalescing mailbox (pending_param_). If the audio ISR has not consumed the
//     previous parameter tweak yet, the control thread atomically replaces it and
//     immediately reclaims the superseded snapshot — preventing return-queue overflow
//     under rapid slider drags.
//   * Structural/safety transitions (ARM, MUTE, PROG, BEAM, FB, MPO, CAL_SET)
//     publish into a small lock-free SPSC barrier ring (barrier_ring_) so they are
//     never coalesced away and always execute in strict order. When the audio ISR
//     drains a barrier, it signals barrier_applied so transient DSP state can settle.

struct ReturnSlot {
  std::atomic<DspSnapshot*> retired{nullptr};
  bool in_use = false;  // Control-thread owned only.
};

struct Publication {
  DspSnapshot* snapshot = nullptr;
  ReturnSlot* return_slot = nullptr;
  bool is_barrier = false;
};

struct AudioTelemetry {
  float rms_l_db_spl = -96.0f;
  float rms_r_db_spl = -96.0f;
  float peak_l = 0.0f;
  float peak_r = 0.0f;
  float ceiling_l = 0.0f;
  float ceiling_r = 0.0f;
  uint32_t clip_count = 0;
  uint32_t underrun_count = 0;
  uint32_t blocks_processed = 0;
  uint32_t active_generation = 0;
  float cpu_pct = 0.0f;
  uint16_t mem_max = 0;
  uint8_t applied_stream_pct = 0;
  uint8_t active_stream_type = 0;
  bool stream_detected = false;
  bool wind_detected = false;
  bool masker_active = false;
};

class LockFreeAudioHandoff {
 public:
  static constexpr size_t kPoolSize = 16;
  static constexpr size_t kBarrierRingSize = 8;  // Power of two

  LockFreeAudioHandoff() {
    reset(make_boot_snapshot());
  }

  // Must be called before audio ISR starts (or with audio stopped).
  void reset(const DspSnapshot& initial) {
    for (size_t i = 0; i < kPoolSize; ++i) {
      pool_in_use_[i] = false;
      return_slots_[i].retired.store(nullptr, std::memory_order_relaxed);
      return_slots_[i].in_use = false;
      pub_busy_[i].store(false, std::memory_order_relaxed);
    }
    pool_[0] = initial;
    pool_in_use_[0] = true;
    active_audio_ = &pool_[0];
    control_shadow_ = initial;

    pending_param_.store(nullptr, std::memory_order_relaxed);
    barrier_head_.store(0, std::memory_order_relaxed);
    barrier_tail_.store(0, std::memory_order_relaxed);
    coalesced_count_ = 0;
    barriers_published_ = 0;
    barriers_consumed_.store(0, std::memory_order_relaxed);
  }

  // Control thread: read latest committed shadow snapshot.
  const DspSnapshot& control_snapshot() const { return control_shadow_; }

  // Control thread: sweep control-owned return slots and reclaim displaced snapshots.
  size_t reclaim_retired() {
    size_t reclaimed = 0;
    for (size_t i = 0; i < kPoolSize; ++i) {
      if (!return_slots_[i].in_use) continue;
      DspSnapshot* old = return_slots_[i].retired.exchange(nullptr, std::memory_order_acq_rel);
      if (old != nullptr) {
        release_snapshot(old);
        return_slots_[i].in_use = false;
        ++reclaimed;
      }
    }
    return reclaimed;
  }

  // Control thread: publish a plain parameter update (coalesces if ISR hasn't polled yet).
  // Returns false only if the pool is completely exhausted (should not happen with reclaim).
  bool publish_parameter(DspSnapshot next) {
    reclaim_retired();
    next.generation = control_shadow_.generation + 1;
    next.is_barrier = false;

    // If a barrier is currently queued in the barrier ring, fold the parameter update
    // into a barrier? No: publish to pending_param_, which the ISR applies AFTER draining
    // any earlier barriers, preserving causal order!
    DspSnapshot* snap = alloc_snapshot(next);
    ReturnSlot* rslot = alloc_return_slot();
    Publication* pub = alloc_publication(snap, rslot, false);
    if (!snap || !rslot || !pub) {
      if (snap) release_snapshot(snap);
      if (rslot) release_return_slot(rslot);
      if (pub) release_publication(pub);
      return false;
    }

    Publication* superseded = pending_param_.exchange(pub, std::memory_order_acq_rel);
    if (superseded != nullptr) {
      // ISR never saw superseded; reclaim its snapshot, return slot, and envelope immediately.
      release_snapshot(superseded->snapshot);
      release_return_slot(superseded->return_slot);
      release_publication(superseded);
      ++coalesced_count_;
    }

    control_shadow_ = next;
    return true;
  }

  // Control thread: publish an ordered safety/structural barrier.
  // Never coalesced away; applied by the audio ISR in exact FIFO order.
  bool publish_barrier(DspSnapshot next) {
    reclaim_retired();

    // Cancel any unconsumed older parameter tweak so the barrier carries the complete
    // latest state and isn't overwritten by an older pending_param_ after the barrier!
    Publication* stale_param = pending_param_.exchange(nullptr, std::memory_order_acq_rel);
    if (stale_param != nullptr) {
      release_snapshot(stale_param->snapshot);
      release_return_slot(stale_param->return_slot);
      release_publication(stale_param);
      ++coalesced_count_;
    }

    const size_t head = barrier_head_.load(std::memory_order_relaxed);
    const size_t next_head = (head + 1u) & (kBarrierRingSize - 1u);
    if (next_head == barrier_tail_.load(std::memory_order_acquire)) {
      return false;  // Barrier ring full (ISR has not drained yet)
    }

    next.generation = control_shadow_.generation + 1;
    next.is_barrier = true;

    DspSnapshot* snap = alloc_snapshot(next);
    ReturnSlot* rslot = alloc_return_slot();
    Publication* pub = alloc_publication(snap, rslot, true);
    if (!snap || !rslot || !pub) {
      if (snap) release_snapshot(snap);
      if (rslot) release_return_slot(rslot);
      if (pub) release_publication(pub);
      return false;
    }

    barrier_ring_[head] = pub;
    barrier_head_.store(next_head, std::memory_order_release);
    control_shadow_ = next;
    ++barriers_published_;
    return true;
  }

  // Audio ISR: wait-free, zero-allocation poll for new DSP snapshots.
  // Returns the currently active DspSnapshot pointer and sets *out_barrier_applied
  // if one or more ordered barriers were installed on this poll.
  const DspSnapshot* poll_audio_isr(bool* out_barrier_applied = nullptr) {
    bool barrier_applied = false;

    // 1. Drain ordered barriers first (FIFO).
    size_t tail = barrier_tail_.load(std::memory_order_relaxed);
    const size_t head = barrier_head_.load(std::memory_order_acquire);
    while (tail != head) {
      Publication* pub = barrier_ring_[tail];
      tail = (tail + 1u) & (kBarrierRingSize - 1u);
      barrier_tail_.store(tail, std::memory_order_release);
      if (pub != nullptr) {
        install_in_isr(pub);
        barrier_applied = true;
        barriers_consumed_.fetch_add(1u, std::memory_order_relaxed);
      }
    }

    // 2. Check coalescing parameter mailbox.
    Publication* param_pub = pending_param_.exchange(nullptr, std::memory_order_acq_rel);
    if (param_pub != nullptr) {
      install_in_isr(param_pub);
    }

    if (out_barrier_applied) *out_barrier_applied = barrier_applied;
    return active_audio_;
  }

  // Audio ISR: publish live telemetry without locking.
  void publish_telemetry_isr(const AudioTelemetry& t) {
    telem_rms_l_.store(t.rms_l_db_spl, std::memory_order_relaxed);
    telem_rms_r_.store(t.rms_r_db_spl, std::memory_order_relaxed);
    telem_peak_l_.store(t.peak_l, std::memory_order_relaxed);
    telem_peak_r_.store(t.peak_r, std::memory_order_relaxed);
    telem_ceil_l_.store(t.ceiling_l, std::memory_order_relaxed);
    telem_ceil_r_.store(t.ceiling_r, std::memory_order_relaxed);
    telem_clip_.store(t.clip_count, std::memory_order_relaxed);
    telem_underrun_.store(t.underrun_count, std::memory_order_relaxed);
    telem_blocks_.store(t.blocks_processed, std::memory_order_relaxed);
    telem_gen_.store(t.active_generation, std::memory_order_release);
  }

  // Control thread: read latest audio telemetry.
  AudioTelemetry read_telemetry() const {
    AudioTelemetry t;
    t.active_generation = telem_gen_.load(std::memory_order_acquire);
    t.rms_l_db_spl = telem_rms_l_.load(std::memory_order_relaxed);
    t.rms_r_db_spl = telem_rms_r_.load(std::memory_order_relaxed);
    t.peak_l = telem_peak_l_.load(std::memory_order_relaxed);
    t.peak_r = telem_peak_r_.load(std::memory_order_relaxed);
    t.ceiling_l = telem_ceil_l_.load(std::memory_order_relaxed);
    t.ceiling_r = telem_ceil_r_.load(std::memory_order_relaxed);
    t.clip_count = telem_clip_.load(std::memory_order_relaxed);
    t.underrun_count = telem_underrun_.load(std::memory_order_relaxed);
    t.blocks_processed = telem_blocks_.load(std::memory_order_relaxed);
    return t;
  }

  // Diagnostics for host unit tests
  uint32_t coalesced_count() const { return coalesced_count_; }
  uint32_t barriers_published() const { return barriers_published_; }
  uint32_t barriers_consumed() const { return barriers_consumed_.load(std::memory_order_relaxed); }
  size_t active_pool_slots() const {
    size_t n = 0;
    for (size_t i = 0; i < kPoolSize; ++i) {
      if (pool_in_use_[i]) ++n;
    }
    return n;
  }

 private:
  void install_in_isr(Publication* pub) {
    DspSnapshot* displaced = active_audio_;
    active_audio_ = pub->snapshot;
    // Drop displaced snapshot into the control-owned return slot.
    pub->return_slot->retired.store(displaced, std::memory_order_release);
    // Mark publication envelope free for control thread reuse via its own atomic flag.
    pub_busy_[pub - pub_pool_].store(false, std::memory_order_release);
  }

  DspSnapshot* alloc_snapshot(const DspSnapshot& src) {
    for (size_t i = 0; i < kPoolSize; ++i) {
      if (!pool_in_use_[i]) {
        pool_in_use_[i] = true;
        pool_[i] = src;
        return &pool_[i];
      }
    }
    return nullptr;
  }

  void release_snapshot(DspSnapshot* ptr) {
    if (!ptr) return;
    const ptrdiff_t idx = ptr - pool_;
    if (idx >= 0 && static_cast<size_t>(idx) < kPoolSize) {
      pool_in_use_[idx] = false;
    }
  }

  ReturnSlot* alloc_return_slot() {
    for (size_t i = 0; i < kPoolSize; ++i) {
      if (!return_slots_[i].in_use) {
        return_slots_[i].retired.store(nullptr, std::memory_order_relaxed);
        return_slots_[i].in_use = true;
        return &return_slots_[i];
      }
    }
    return nullptr;
  }

  void release_return_slot(ReturnSlot* slot) {
    if (!slot) return;
    slot->retired.store(nullptr, std::memory_order_relaxed);
    slot->in_use = false;
  }

  Publication* alloc_publication(DspSnapshot* snap, ReturnSlot* rslot, bool barrier) {
    for (size_t i = 0; i < kPoolSize; ++i) {
      if (!pub_busy_[i].load(std::memory_order_acquire)) {
        pub_busy_[i].store(true, std::memory_order_relaxed);
        pub_pool_[i] = Publication{snap, rslot, barrier};
        return &pub_pool_[i];
      }
    }
    return nullptr;
  }

  void release_publication(Publication* pub) {
    if (!pub) return;
    const ptrdiff_t idx = pub - pub_pool_;
    if (idx >= 0 && static_cast<size_t>(idx) < kPoolSize) {
      pub_busy_[idx].store(false, std::memory_order_release);
    }
  }

  DspSnapshot pool_[kPoolSize];
  bool pool_in_use_[kPoolSize] = {};

  ReturnSlot return_slots_[kPoolSize];

  Publication pub_pool_[kPoolSize];
  std::atomic<bool> pub_busy_[kPoolSize] = {};

  DspSnapshot* active_audio_ = nullptr;
  DspSnapshot control_shadow_;

  std::atomic<Publication*> pending_param_{nullptr};
  Publication* barrier_ring_[kBarrierRingSize] = {};
  std::atomic<size_t> barrier_head_{0};
  std::atomic<size_t> barrier_tail_{0};

  uint32_t coalesced_count_ = 0;
  uint32_t barriers_published_ = 0;
  std::atomic<uint32_t> barriers_consumed_{0};

  std::atomic<float> telem_rms_l_{-96.0f};
  std::atomic<float> telem_rms_r_{-96.0f};
  std::atomic<float> telem_peak_l_{0.0f};
  std::atomic<float> telem_peak_r_{0.0f};
  std::atomic<float> telem_ceil_l_{0.0f};
  std::atomic<float> telem_ceil_r_{0.0f};
  std::atomic<uint32_t> telem_clip_{0};
  std::atomic<uint32_t> telem_underrun_{0};
  std::atomic<uint32_t> telem_blocks_{0};
  std::atomic<uint32_t> telem_gen_{0};
};

}  // namespace solisona
