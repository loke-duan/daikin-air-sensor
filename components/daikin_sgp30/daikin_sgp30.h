#pragma once
#include "baseline.h"
#include "esphome/components/sensirion_common/i2c_sensirion.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

namespace esphome::daikin_sgp30 {
class DaikinSGP30 : public PollingComponent, public sensirion_common::SensirionI2CDevice {
 public:
  void set_clock(time::RealTimeClock *v) { clock_ = v; }
  void set_temperature_source(sensor::Sensor *v) { temperature_ = v; }
  void set_humidity_source(sensor::Sensor *v) { humidity_ = v; }
  void set_tvoc(sensor::Sensor *v) { tvoc_ = v; }
  void set_baseline_age(sensor::Sensor *v) { age_ = v; }
  void set_baseline_status(text_sensor::TextSensor *v) { status_ = v; }
  void set_baseline_ready(binary_sensor::BinarySensor *v) { ready_ = v; }
  void setup() override;
  void update() override;
  void loop() override;
  void dump_config() override;
 protected:
  uint32_t utc_() const;
  void diagnostics_();
  void error_();
  bool compensation_();
  bool restore_();
  void save_();
  time::RealTimeClock *clock_{nullptr};
  sensor::Sensor *temperature_{nullptr}, *humidity_{nullptr}, *tvoc_{nullptr}, *age_{nullptr};
  text_sensor::TextSensor *status_{nullptr};
  binary_sensor::BinarySensor *ready_{nullptr};
  ESPPreferenceObject pref_;
  BaselineRecord saved_{};
  Learning learning_;
  uint64_t serial_{0};
  uint32_t started_{0}, last_sample_{0}, last_save_try_{0}, last_diag_{0}, command_at_{0};
  bool initialized_{false}, busy_{false}, have_record_{false}, decided_{false};
  bool seen_{false}, stale_{false}, comm_error_{false}, compensation_ok_{false}, storage_error_{false};
  const char *reason_{"学习中"};
};
}  // namespace esphome::daikin_sgp30
