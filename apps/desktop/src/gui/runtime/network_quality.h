/*
 * @Author: DI JUNKUN
 * @Date: 2026-12-03
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _NETWORK_QUALITY_H_
#define _NETWORK_QUALITY_H_

#include <chrono>
#include <cmath>

namespace crossdesk::gui_detail {

// One presentation sample of the live media path. Every field is a plain
// snapshot so the tracker stays pure logic and can be unit tested without a
// session, a socket or a UI.
struct NetworkQualitySample {
  bool connected = false;
  // NetTrafficStatsCache::HasRecentReport(): a peer that stopped reporting must
  // not keep showing a healthy indicator forever.
  bool has_recent_report = false;
  double rtt_ms = 0.0;
  // Fraction in [0, 1], matching InboundStats::loss_rate.
  float loss_rate = 0.0f;
};

// Maps loss/latency onto the four signal bars drawn in the session bar.
// 0 means unknown: not connected, or no report within the freshness window.
class NetworkQualityTracker {
 public:
  using Clock = std::chrono::steady_clock;

  static constexpr int kUnknown = 0;
  static constexpr int kBad = 1;
  static constexpr int kFair = 2;
  static constexpr int kGood = 3;
  static constexpr int kExcellent = 4;

  // Consecutive agreeing samples needed before the visible level changes, so a
  // single jittery report does not make the bars flicker.
  static constexpr int kSettleSamples = 2;

  int Update(const NetworkQualitySample& sample,
             Clock::time_point /*now*/ = Clock::now()) {
    const int measured = Classify(sample);
    if (measured == kUnknown) {
      // Losing the peer is immediate; only improvements and downgrades settle.
      Reset();
      return last_level_;
    }
    if (measured == last_level_) {
      pending_level_ = measured;
      pending_count_ = 0;
      return last_level_;
    }
    if (measured == pending_level_) {
      ++pending_count_;
    } else {
      pending_level_ = measured;
      pending_count_ = 1;
    }
    if (pending_count_ >= kSettleSamples) {
      last_level_ = measured;
      pending_count_ = 0;
    }
    return last_level_;
  }

  int Level() const { return last_level_; }

  void Reset() {
    last_level_ = kUnknown;
    pending_level_ = kUnknown;
    pending_count_ = 0;
  }

 private:
  static int Classify(const NetworkQualitySample& sample) {
    if (!sample.connected || !sample.has_recent_report) return kUnknown;
    if (!std::isfinite(sample.rtt_ms) || sample.rtt_ms < 0) return kUnknown;
    const float loss = std::isfinite(sample.loss_rate) && sample.loss_rate > 0.0f
                           ? sample.loss_rate
                           : 0.0f;
    if (loss < 0.005f && sample.rtt_ms < 60.0) return kExcellent;
    if (loss < 0.02f && sample.rtt_ms < 120.0) return kGood;
    if (loss < 0.05f && sample.rtt_ms < 250.0) return kFair;
    return kBad;
  }

  int last_level_ = kUnknown;
  int pending_level_ = kUnknown;
  int pending_count_ = 0;
};

}  // namespace crossdesk::gui_detail

#endif
