#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

namespace esphome::daikin_air_core {
// Heuristic voltage excursion, not gas concentration or a standardized index.
// 36 s is a startup exclusion borrowed from the reference configuration's
// sampling policy, NOT a claim of manufacturer-specified conditioning.
class RelativeVoc {
 public:
  float update(float voltage, uint32_t now) {
    if (!started_) {
      started_ = true;
      since_ = now;
    }
    if (!std::isfinite(voltage) || voltage < 0) return unavailable_();
    if (!warm_) {
      if (uint32_t(now - since_) < 36000u) return unavailable_();
      warm_ = true;
    }
    if (!baseline_valid_ || voltage < baseline_) {
      baseline_ = voltage;
      baseline_valid_ = true;
    }
    const float result = (voltage - baseline_) * 3000.0f;
    return result > 5000.0f ? 5000.0f : result;
  }
 protected:
  static float unavailable_() { return std::numeric_limits<float>::quiet_NaN(); }
  uint32_t since_{0};
  float baseline_{0};
  bool started_{false}, warm_{false}, baseline_valid_{false};
};
}
