#pragma once
#include <vector>
namespace esphome::sensor {
class Sensor {
 public:
  void publish_state(float v) { state=v; history.push_back(v); }
  float state{0};
  std::vector<float> history;
};
}
