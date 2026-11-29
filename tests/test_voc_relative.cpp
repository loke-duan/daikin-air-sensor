#include "components/daikin_air_core/voc_relative.h"
#include <cassert>
#include <cmath>
#include <limits>
using esphome::daikin_air_core::RelativeVoc;
int main() {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  RelativeVoc score;
  assert(std::isnan(score.update(0.01f, 100)));
  assert(std::isnan(score.update(0.01f, 36099)));
  assert(score.update(1.0f, 36100) == 0); // Warm-up samples never set baseline.
  assert(std::fabs(score.update(1.1f, 39100) - 300) < 0.001f);
  assert(score.update(0.9f, 42100) == 0);
  assert(std::fabs(score.update(1.1f, 45100) - 600) < 0.001f);
  assert(score.update(3.3f, 48100) == 5000);
  assert(std::isnan(score.update(nan, 63100))); // Stale ADC is not a zero score.
  assert(std::isnan(score.update(-1, 66100)));
  assert(std::isnan(score.update(INFINITY, 69100)));
  assert(std::fabs(score.update(1.1f, 72100) - 600) < 0.001f);
  RelativeVoc rebooted;
  assert(std::isnan(rebooted.update(1.1f, 0)));
  assert(rebooted.update(1.1f, 36000) == 0); // No persistent calibration implied.
  RelativeVoc rollover;
  assert(std::isnan(rollover.update(1, 0xfffff000u)));
  assert(std::isnan(rollover.update(1, 0xfffff000u + 35999u)));
  assert(rollover.update(1, 0xfffff000u + 36000u) == 0);
  assert(rollover.update(1.1f, 0xfffff000u) > 0); // No second warm-up at wrap.
}
