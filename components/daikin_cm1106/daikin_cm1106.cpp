#include "daikin_cm1106.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include <cmath>

namespace esphome::daikin_cm1106 {
static const char *const TAG = "daikin_cm1106";
void DaikinCM1106::setup() {
  started_ = millis();
  co2_->publish_state(NAN);
}
void DaikinCM1106::update() {
  // One outstanding read; never send calibration or ABC commands.
  if (waiting_) return;
  uint8_t byte;
  for (unsigned n = 0; n < 64 && available() && read_byte(&byte); n++) {}
  if (available()) return;
  parser_.reset();
  const uint8_t query[] = {0x11, 0x01, 0x01, 0xED};
  write_array(query, sizeof(query));
  sent_ = millis();
  waiting_ = true;
}
void DaikinCM1106::invalidate_() {
  sample_.valid = false;
  co2_->publish_state(NAN);
}
void DaikinCM1106::loop() {
  const uint32_t now = millis();
  // Check the deadline before accepting a late reply.
  if (waiting_ && uint32_t(now - sent_) >= response_timeout_) {
    waiting_ = false;
    parser_.reset();
    status_set_warning();
    ESP_LOGW(TAG, "CO2 response timeout");
  }
  uint8_t byte;
  // Bound loop work; unexpected serial traffic must not starve other sensors.
  for (unsigned n = 0; n < 64 && available() && read_byte(&byte); n++) {
    if (!waiting_) continue;
    daikin_air_core::Co2Frame frame;
    if (!parser_.push(byte, frame)) continue;
    waiting_ = false;
    if (status_ != nullptr) status_->publish_state(frame.df3);
    if (!daikin_air_core::co2_usable(frame, legacy_, uint32_t(now - started_), warmup_)) {
      invalidate_();
      status_set_warning();
      continue;
    }
    sample_.received(now);
    co2_->publish_state(frame.ppm);
    status_clear_warning();
  }
  if (sample_.expire(now, stale_after_)) {
    co2_->publish_state(NAN);
    status_set_warning();
  }
}
void DaikinCM1106::dump_config() {
  ESP_LOGCONFIG(TAG, "Daikin CM1106; protocol=%s; warmup=%ums; stale=%ums",
                legacy_ ? "legacy_reserved" : "status_flags", unsigned(warmup_), unsigned(stale_after_));
  LOG_SENSOR("  ", "CO2", co2_);
}
}  // namespace esphome::daikin_cm1106
