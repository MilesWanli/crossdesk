/*
 * @Author: DI JUNKUN
 * @Date: 2026-12-03
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#include <iostream>
#include <string>

#include "runtime/network_quality.h"

namespace {

using crossdesk::gui_detail::NetworkQualitySample;
using crossdesk::gui_detail::NetworkQualityTracker;

int failures = 0;

void Expect(const std::string& name, int actual, int expected) {
  if (actual == expected) return;
  std::cerr << name << ": expected " << expected << ", got " << actual << "\n";
  ++failures;
}

NetworkQualitySample Sample(bool connected, bool recent, double rtt_ms,
                            float loss_rate) {
  NetworkQualitySample sample;
  sample.connected = connected;
  sample.has_recent_report = recent;
  sample.rtt_ms = rtt_ms;
  sample.loss_rate = loss_rate;
  return sample;
}

// Feeding the same sample twice always settles: the first sample only arms the
// pending level, the second one commits it.
int Settle(NetworkQualityTracker& tracker, const NetworkQualitySample& sample) {
  tracker.Update(sample);
  return tracker.Update(sample);
}

void TestClassification() {
  NetworkQualityTracker tracker;
  Expect("excellent", Settle(tracker, Sample(true, true, 30.0, 0.0f)),
         NetworkQualityTracker::kExcellent);

  tracker.Reset();
  Expect("good", Settle(tracker, Sample(true, true, 90.0, 0.0f)),
         NetworkQualityTracker::kGood);

  tracker.Reset();
  Expect("fair", Settle(tracker, Sample(true, true, 200.0, 0.0f)),
         NetworkQualityTracker::kFair);

  tracker.Reset();
  Expect("bad-latency", Settle(tracker, Sample(true, true, 400.0, 0.0f)),
         NetworkQualityTracker::kBad);

  tracker.Reset();
  Expect("bad-loss", Settle(tracker, Sample(true, true, 20.0, 0.12f)),
         NetworkQualityTracker::kBad);

  // Both thresholds must hold; a great RTT cannot rescue a lossy link.
  tracker.Reset();
  Expect("loss-dominates", Settle(tracker, Sample(true, true, 10.0, 0.03f)),
         NetworkQualityTracker::kFair);
}

void TestThresholdBoundaries() {
  NetworkQualityTracker tracker;
  // Exclusive upper bounds: exactly 60 ms is no longer excellent.
  Expect("rtt-60", Settle(tracker, Sample(true, true, 60.0, 0.0f)),
         NetworkQualityTracker::kGood);
  tracker.Reset();
  Expect("rtt-59.9", Settle(tracker, Sample(true, true, 59.9, 0.0f)),
         NetworkQualityTracker::kExcellent);
  tracker.Reset();
  Expect("rtt-120", Settle(tracker, Sample(true, true, 120.0, 0.0f)),
         NetworkQualityTracker::kFair);
  tracker.Reset();
  Expect("rtt-250", Settle(tracker, Sample(true, true, 250.0, 0.0f)),
         NetworkQualityTracker::kBad);
  tracker.Reset();
  Expect("loss-0.005", Settle(tracker, Sample(true, true, 30.0, 0.005f)),
         NetworkQualityTracker::kGood);
}

void TestUnavailable() {
  NetworkQualityTracker tracker;
  Settle(tracker, Sample(true, true, 30.0, 0.0f));

  // Disconnected drops straight to unknown, with no settling delay.
  Expect("disconnected", tracker.Update(Sample(false, true, 30.0, 0.0f)),
         NetworkQualityTracker::kUnknown);
  Expect("disconnected-stays", tracker.Level(),
         NetworkQualityTracker::kUnknown);

  tracker.Reset();
  Settle(tracker, Sample(true, true, 30.0, 0.0f));
  // A peer that stopped reporting must not keep a healthy indicator.
  Expect("stale-report", tracker.Update(Sample(true, false, 30.0, 0.0f)),
         NetworkQualityTracker::kUnknown);

  tracker.Reset();
  Expect("not-connected", Settle(tracker, Sample(false, false, 0.0, 0.0f)),
         NetworkQualityTracker::kUnknown);

  // Malformed samples degrade to unknown instead of a bogus bar count.
  tracker.Reset();
  Expect("nan-rtt", Settle(tracker, Sample(true, true, -1.0, 0.0f)),
         NetworkQualityTracker::kUnknown);
  tracker.Reset();
  Expect("negative-loss", Settle(tracker, Sample(true, true, 20.0, -0.5f)),
         NetworkQualityTracker::kExcellent);
}

void TestHysteresis() {
  NetworkQualityTracker tracker;
  Settle(tracker, Sample(true, true, 30.0, 0.0f));
  Expect("baseline", tracker.Level(), NetworkQualityTracker::kExcellent);

  // One dissenting sample must not move the bars.
  Expect("single-dip", tracker.Update(Sample(true, true, 400.0, 0.0f)),
         NetworkQualityTracker::kExcellent);
  // Two agreeing samples commit.
  Expect("settled-dip", tracker.Update(Sample(true, true, 400.0, 0.0f)),
         NetworkQualityTracker::kBad);

  // A sample that disagrees with the pending candidate restarts the count.
  Expect("single-rise", tracker.Update(Sample(true, true, 30.0, 0.0f)),
         NetworkQualityTracker::kBad);
  Expect("flap-back", tracker.Update(Sample(true, true, 400.0, 0.0f)),
         NetworkQualityTracker::kBad);
  Expect("restart-count", tracker.Update(Sample(true, true, 30.0, 0.0f)),
         NetworkQualityTracker::kBad);
  Expect("committed-rise", tracker.Update(Sample(true, true, 30.0, 0.0f)),
         NetworkQualityTracker::kExcellent);
}

void TestReset() {
  NetworkQualityTracker tracker;
  Settle(tracker, Sample(true, true, 30.0, 0.0f));
  tracker.Reset();
  Expect("after-reset", tracker.Level(), NetworkQualityTracker::kUnknown);

  // Reset also clears a half-armed pending level.
  tracker.Update(Sample(true, true, 400.0, 0.0f));
  tracker.Reset();
  Expect("pending-cleared", tracker.Update(Sample(true, true, 400.0, 0.0f)),
         NetworkQualityTracker::kUnknown);
}

}  // namespace

int main() {
  TestClassification();
  TestThresholdBoundaries();
  TestUnavailable();
  TestHysteresis();
  TestReset();
  if (failures != 0) {
    std::cerr << failures << " network quality assertion(s) failed\n";
    return 1;
  }
  std::cout << "network_quality_test passed\n";
  return 0;
}
