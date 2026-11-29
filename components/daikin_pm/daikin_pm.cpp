#include "daikin_pm.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include <cmath>
#include <cstdio>

namespace esphome::daikin_pm {
static const char *const TAG = "daikin_pm";
void DaikinPM::setup() {
  diagnostic_at_ = millis();
  pm25_->publish_state(NAN);
  pm10_->publish_state(NAN);
}
void DaikinPM::update() {
  const uint32_t now = millis();
  if (!configured_) {
    if (backing_off_ && uint32_t(now - retry_since_) < 5000) return;
    backing_off_ = false;
    // Dynamic measuring mode. A successful bus write is not a valid sample.
    const uint8_t mode[] = {0x16, 7, 5, 0, 0, 0, uint8_t(0x16 ^ 7 ^ 5)};
    if (write(mode, sizeof(mode)) != i2c::ERROR_OK) {
      command_errors_++;
      phase_ = "mode_write_failed";
      backing_off_ = true;
      retry_since_ = now;
      status_set_warning();
      return;  // Bounded retry; never permanently fail on an absent sensor.
    }
    configured_ = true;
    read_failures_ = 0;
    phase_ = "warming";
    cycle_.started(now);
    return;
  }
  uint8_t bytes[23];
  const size_t length = read_length_;
  daikin_air_core::PmFrame frame;
  if (read(bytes, length) != i2c::ERROR_OK) {
    read_errors_++;
    phase_ = "i2c_read_failed";
    raw_size_ = 0;  // Never log bytes from an unsuccessful transaction.
    // A transient read failure is not evidence that the measuring mode was
    // lost. Reissuing mode 5 here resets warmup and can starve measurement.
    read_failures_++;
    read_length_ = read_length_ == 23 ? 22 : 23;
    if (read_failures_ >= 5) {
      configured_ = false;
      backing_off_ = true;
      retry_since_ = now;
    }
    status_set_warning();
    return;
  }
  read_failures_ = 0;
  raw_size_ = length;
  for (size_t i = 0; i < length; i++) raw_[i] = bytes[i];
  bool actual_leading = leading_;
  if (!daikin_air_core::decode_pm_response(bytes, length, leading_, frame, actual_leading)) {
    frame_errors_++;
    phase_ = "frame_rejected";
    // A 22-byte probe may contain only the first 21 bytes of a prefixed frame.
    // Retry at the other length on the NEXT poll, not in a blocking burst.
    read_length_ = read_length_ == 23 ? 22 : 23;
    status_set_warning();
    return;
  }
  leading_ = actual_leading;
  read_length_ = leading_ ? 23 : 22;
  frames_++;
  if (frame.mode != 5 || (frame.status != 3 && frame.status != 0x80)) {
    cycle_.observe(frame, now, warmup_);
    sample_.valid = false;
    pm25_->publish_state(NAN);
    pm10_->publish_state(NAN);
    phase_ = "unexpected_mode_or_status";
    configured_ = false;
    backing_off_ = true;
    retry_since_ = now;
    status_set_warning();
    return;
  }
  if (!cycle_.observe(frame, now, warmup_)) {
    phase_ = frame.status == 3 ? "measuring" : "waiting_for_new_cycle";
    return;
  }
  samples_++;
  phase_ = "sample_published";
  sample_.received(now);
  pm25_->publish_state(frame.pm25);
  pm10_->publish_state(frame.pm10);
  status_clear_warning();
}
void DaikinPM::loop() {
  if (sample_.expire(millis(), stale_after_)) {
    pm25_->publish_state(NAN);
    pm10_->publish_state(NAN);
    phase_ = "sample_expired";
    status_set_warning();
    ESP_LOGW(TAG, "PM sample expired; waiting for a new measuring/completion cycle");
  }
  const uint32_t now = millis();
  if (uint32_t(now - diagnostic_at_) >= 30000) {
    diagnostic_at_ = now;
    char hex[3 * sizeof(raw_) + 1]{};
    for (size_t i = 0; i < raw_size_; i++)
      std::snprintf(hex + i * 3, sizeof(hex) - i * 3, "%02X ", raw_[i]);
    ESP_LOGI(TAG, "phase=%s next_read=%u raw_bytes=%u frames=%u read_errors=%u frame_errors=%u samples=%u command_errors=%u raw=%s",
             phase_, unsigned(read_length_), unsigned(raw_size_), unsigned(frames_), unsigned(read_errors_), unsigned(frame_errors_),
             unsigned(samples_), unsigned(command_errors_), hex);
  }
}
void DaikinPM::dump_config() {
  ESP_LOGCONFIG(TAG, "Daikin PM: wire layout=%s; complete-frame XOR; dynamic mode", leading_ ? "prefixed" : "standard");
  LOG_I2C_DEVICE(this);
  LOG_SENSOR("  ", "PM2.5", pm25_);
  LOG_SENSOR("  ", "PM10", pm10_);
}
}  // namespace esphome::daikin_pm
