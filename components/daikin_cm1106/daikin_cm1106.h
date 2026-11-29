#pragma once
#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/daikin_air_core/protocol.h"

namespace esphome::daikin_cm1106 {
class DaikinCM1106 : public PollingComponent, public uart::UARTDevice {
 public:
  void setup() override;
  void update() override;
  void loop() override;
  void dump_config() override;
  void set_legacy(bool value) { legacy_ = value; }
  void set_warmup_time(uint32_t value) { warmup_ = value; }
  void set_response_timeout(uint32_t value) { response_timeout_ = value; }
  void set_stale_after(uint32_t value) { stale_after_ = value; }
  void set_co2_sensor(sensor::Sensor *value) { co2_ = value; }
  void set_status_sensor(sensor::Sensor *value) { status_ = value; }
 protected:
  void invalidate_();
  sensor::Sensor *co2_{nullptr};
  sensor::Sensor *status_{nullptr};
  daikin_air_core::Co2Parser parser_;
  daikin_air_core::SampleAge sample_;
  uint32_t started_{0}, sent_{0}, warmup_{180000}, response_timeout_{500}, stale_after_{30000};
  bool legacy_{false}, waiting_{false};
};
}  // namespace esphome::daikin_cm1106
