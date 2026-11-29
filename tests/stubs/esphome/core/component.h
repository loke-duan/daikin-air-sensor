#pragma once
#include <cstdint>
namespace esphome {
class PollingComponent {
 public:
  virtual ~PollingComponent() = default;
  virtual void setup() {}
  virtual void update() {}
  virtual void loop() {}
  virtual void dump_config() {}
  void status_set_warning() { warning = true; }
  void status_clear_warning() { warning = false; }
  bool warning{false};
};
}
