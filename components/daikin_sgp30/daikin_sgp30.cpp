#include "daikin_sgp30.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>

namespace esphome::daikin_sgp30 {
static const char *const TAG = "daikin_sgp30";

uint32_t DaikinSGP30::utc_() const {
  const auto now = clock_->utcnow();
  return now.is_valid() ? uint32_t(now.timestamp) : 0;
}

void DaikinSGP30::setup() {
  started_ = last_sample_ = millis();
  tvoc_->publish_state(NAN);
  age_->publish_state(NAN);
  ready_->publish_state(false);
  status_->publish_state("初始化");
  uint16_t serial[3], feature;
  if (!get_register(uint16_t(0x3682), serial, 3, 10) ||
      !get_register(uint16_t(0x202f), feature, 10) || (feature >> 12) != 0 ||
      !write_command(uint16_t(0x2003))) {
    status_->publish_state("初始化失败");
    mark_failed();
    return;
  }
  serial_ = (uint64_t(serial[0]) << 32) | (uint64_t(serial[1]) << 16) | serial[2];
  const auto key = fnv1a_hash_extend(fnv1a_hash("daikin.sgp30.baseline.v1"), serial_);
  pref_ = global_preferences->make_preference<BaselineRecord>(key, true);
  have_record_ = pref_.load(&saved_);
  decided_ = !have_record_;
  set_timeout(10, [this]() { initialized_ = true; diagnostics_(); });
}

bool DaikinSGP30::restore_() {
  if (decided_) return false;
  // Loading late would overwrite an already adapting live baseline.
  if (uint32_t(millis() - started_) >= 300000u) {
    decided_ = true;
    reason_ = "学习中（恢复窗口已过）";
    return false;
  }
  const auto utc = utc_();
  if (!utc) return false;  // Continue 1Hz measurement while waiting for HA time.
  decided_ = true;
  switch (check_record(saved_, serial_, utc)) {
    case RecordState::INVALID:
      have_record_ = false;
      reason_ = "学习中（保存记录无效）";
      return false;
    case RecordState::FUTURE: reason_ = "学习中（时间早于保存时间）"; return false;
    case RecordState::EXPIRED: reason_ = "学习中（保存基线已过期）"; return false;
    case RecordState::VALID: break;
  }
  // Re-init before applying a delayed restore, as specified by the datasheet.
  if (!write_command(uint16_t(0x2003))) {
    reason_ = "学习中（基线恢复失败）";
    error_();
    return true;
  }
  learning_.interrupt();
  seen_ = false;
  started_ = last_sample_ = millis();
  command_at_ = started_;
  // Restart the software startup exclusion after a delayed baseline restore.
  tvoc_->publish_state(NAN);
  busy_ = true;
  set_timeout(10, [this]() {
    const auto utc = utc_();
    if (uint32_t(millis() - command_at_) > 500u || !utc ||
        check_record(saved_, serial_, utc) != RecordState::VALID) {
      busy_ = false;
      error_();
      return;
    }
    // get-baseline returns eCO2,TVOC; set-baseline expects TVOC,eCO2.
    const uint16_t words[] = {saved_.tvoc, saved_.eco2};
    if (!write_command(uint16_t(0x201e), words, 2)) {
      busy_ = false;
      error_();
      reason_ = "学习中（基线恢复失败）";
      return;
    }
    learning_.restored();
    set_timeout(10, [this]() { busy_ = false; diagnostics_(); });
  });
  return true;
}

bool DaikinSGP30::compensation_() {
  const float t = temperature_->state, h = humidity_->state;
  if (!std::isfinite(t) || !std::isfinite(h) || t < -40 || t > 85 || h < 0 || h > 100) {
    // SGP30 keeps its previous humidity input. Do not label that as compensated.
    return false;
  }
  // Buck vapor pressure over ice/water; same equations used by native sgp30.
  const float a = t < 0 ? 23.036f : 18.678f;
  const float b = t < 0 ? 333.7f : 234.5f;
  const float c = t < 0 ? 279.82f : 257.14f;
  const float ah = 216.67f * ((h * 0.061121f * std::exp((a - t / b) * (t / (c + t)))) / (273.15f + t));
  const auto word = uint16_t(std::clamp(ah * 256.0f, 0.0f, 65535.0f));
  return write_command(uint16_t(0x2061), word);
}

void DaikinSGP30::update() {
  if (!initialized_ || busy_ || is_failed()) return;
  if (restore_()) { diagnostics_(); return; }
  if (!write_command(uint16_t(0x2008))) { error_(); return; }
  command_at_ = millis();
  busy_ = true;
  set_timeout(50, [this]() {
    uint16_t words[2];
    if (uint32_t(millis() - command_at_) > 500u || !read_data(words, 2)) {
      busy_ = false;
      error_();
      return;
    }
    last_sample_ = millis();
    seen_ = true;
    stale_ = comm_error_ = false;
    compensation_ok_ = compensation_();
    if (compensation_ok_) learning_.sample(last_sample_);
    else learning_.interrupt();
    // Keep initialization output out of BOTH native TVOC and Stock Estimate.
    if (uint32_t(last_sample_ - started_) >= 20000u) tvoc_->publish_state(words[1]);
    if (compensation_ok_) status_clear_warning();
    else status_set_warning();
    // Humidity command needs up to 10ms before another sensor command.
    set_timeout(10, [this]() { busy_ = false; save_(); diagnostics_(); });
  });
}

void DaikinSGP30::save_() {
  const auto utc = utc_();
  if (!learning_.ready() || !utc || !decided_ ||
      uint32_t(millis() - last_save_try_) < 3600000u) return;
  // Rollback/future stamps cannot be made fresh by overwriting their date.
  if (have_record_ && utc < saved_.saved_at) return;
  last_save_try_ = millis();
  if (!write_command(uint16_t(0x2015))) { storage_error_ = true; return; }
  command_at_ = millis();
  busy_ = true;
  set_timeout(10, [this]() {
    uint16_t words[2];
    const auto utc = utc_();
    if (uint32_t(millis() - command_at_) > 500u || !read_data(words, 2) || !words[0] || !words[1] || !utc ||
        !learning_.ready() || (have_record_ && utc < saved_.saved_at)) {
      storage_error_ = true;
    } else {
      BaselineRecord record{};
      record.serial = serial_;
      record.saved_at = utc;
      record.eco2 = words[0];
      record.tvoc = words[1];
      storage_error_ = !pref_.save(&record);
      if (!storage_error_) { saved_ = record; have_record_ = true; }
    }
    busy_ = false;
    diagnostics_();
  });
}

void DaikinSGP30::error_() {
  learning_.interrupt();
  // Do not restore over a live session after a communication interruption.
  decided_ = true;
  reason_ = "学习中（通信中断后重建）";
  comm_error_ = true;
  status_set_warning();
  diagnostics_();
}

void DaikinSGP30::loop() {
  const auto now = millis();
  if (initialized_ && !stale_ && uint32_t(now - last_sample_) >= 5000u) {
    stale_ = true;
    tvoc_->publish_state(NAN);
    error_();
  }
  if (initialized_ && uint32_t(now - last_diag_) >= 60000u) diagnostics_();
}

void DaikinSGP30::diagnostics_() {
  last_diag_ = millis();
  const auto utc = utc_();
  const bool fresh = seen_ && !comm_error_ && uint32_t(last_diag_ - last_sample_) < 5000u;
  const bool ready = fresh && compensation_ok_ && learning_.ready();
  const char *state;
  if (comm_error_) state = "通信异常";
  else if (!decided_) state = "学习中（等待时间确认旧基线）";
  else if (!compensation_ok_) state = "等待有效温湿度补偿";
  else if (uint32_t(last_diag_ - started_) < 20000u) state = "初始化";
  else if (!ready) state = learning_.is_restored() ? "恢复适应中" : reason_;
  else if (storage_error_) state = "运行中（基线保存失败）";
  else if (!utc) state = "运行中（等待时间保存）";
  else if (have_record_ && utc < saved_.saved_at) state = "运行中（时间回退，暂停保存）";
  else state = "运行中";
  if (!status_->has_state() || status_->state != state) status_->publish_state(state);
  if (!ready_->has_state() || ready_->state != ready) ready_->publish_state(ready);
  // Age is the stored snapshot's age, not calibration age or learning duration.
  const bool valid = have_record_ && utc && saved_.serial == serial_ && saved_.version == 1 &&
                     saved_.eco2 && saved_.tvoc && utc >= saved_.saved_at;
  const float age = valid ? float(utc - saved_.saved_at) / 3600.0f : NAN;
  if (!age_->has_state() || (std::isfinite(age) != std::isfinite(age_->state)) ||
      (std::isfinite(age) && std::fabs(age - age_->state) >= 1.0f / 60.0f)) age_->publish_state(age);
}

void DaikinSGP30::dump_config() {
  ESP_LOGCONFIG(TAG, "G2 SGP30: 1Hz; baseline lifetime 7d; restore window 5min; learning 12h/1h");
  LOG_I2C_DEVICE(this);
}
}  // namespace esphome::daikin_sgp30
