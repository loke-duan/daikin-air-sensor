#pragma once
#include "esphome/core/component.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/daikin_air_core/protocol.h"

namespace esphome::daikin_pm {
class DaikinPM : public PollingComponent, public i2c::I2CDevice {
 public:
  void setup() override;
  void update() override;
  void loop() override;
  void dump_config() override;
  void set_leading_byte(bool value) { leading_ = value; read_length_ = value ? 23 : 22; }
  void set_warmup_time(uint32_t value) { warmup_ = value; }
  void set_stale_after(uint32_t value) { stale_after_ = value; }
  void set_pm25_sensor(sensor::Sensor *value) { pm25_ = value; }
  void set_pm10_sensor(sensor::Sensor *value) { pm10_ = value; }
 protected:
  sensor::Sensor *pm25_{nullptr}, *pm10_{nullptr};
  daikin_air_core::PmCycle cycle_;
  daikin_air_core::SampleAge sample_;
  bool leading_{false}, configured_{false}, backing_off_{false};
  uint8_t read_length_{22}, read_failures_{0};
  uint8_t raw_[23]{};
  size_t raw_size_{0};
  uint32_t read_errors_{0}, frame_errors_{0}, frames_{0}, samples_{0}, command_errors_{0};
  uint32_t retry_since_{0}, diagnostic_at_{0};
  const char *phase_{"initializing"};
  uint32_t warmup_{36000}, stale_after_{120000};
};
}  // namespace esphome::daikin_pm
