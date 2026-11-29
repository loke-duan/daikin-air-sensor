#pragma once
#include <cstdint>
#include <cstring>
namespace esphome::daikin_wifi_reset {
class HoldFiveSeconds {
 public:
  bool update(bool pressed, uint32_t now) {
    if (!pressed) { armed_ = true; holding_ = false; fired_ = false; return false; }
    if (!armed_ || fired_) return false;
    if (!holding_) { holding_ = true; started_ = now; }
    if (uint32_t(now - started_) < 5000) return false;
    fired_ = true;
    return true;
  }
 protected:
  uint32_t started_{0};
  bool armed_{false}, holding_{false}, fired_{false};
};
// State notifications only occur on edges. Sample the retained debounced level
// from loop() so a single uninterrupted press can actually reach five seconds.
class ButtonHold {
 public:
  void set_pressed_level(bool value) { pressed_level_ = value; enabled_ = true; }
  void observe(bool level) { level_ = level; observed_ = true; }
  bool poll(uint32_t now) {
    return enabled_ && observed_ && hold_.update(level_ == pressed_level_, now);
  }
 protected:
  HoldFiveSeconds hold_;
  bool enabled_{false}, observed_{false}, level_{false}, pressed_level_{false};
};
// Write only the existing Wi-Fi credential preference. Never reset all NVS.
template<typename Record, typename Preferences>
bool clear_wifi_record(Preferences *preferences, uint32_t key) {
  Record empty{}, verify{};
  auto pref = preferences->template make_preference<Record>(key, true);
  return pref.save(&empty) && preferences->sync() && pref.load(&verify) &&
         std::memcmp(&empty, &verify, sizeof(Record)) == 0;
}
template<typename Record> bool has_named_network(const Record &record) {
  return record.ssid[0] != '\0' && std::memchr(record.ssid, 0, sizeof(record.ssid)) != nullptr &&
         std::memchr(record.password, 0, sizeof(record.password)) != nullptr;
}
// AP-only YAML makes native Wi-Fi use one stable key. Missing/empty credentials
// must mean NO record, rather than a wildcard STA with an empty SSID/password.
template<typename Record, typename Preferences, typename Erase>
bool prepare_named_wifi_boot_record(Preferences *preferences, uint32_t native_key, uint32_t stable_key,
                                   uint32_t legacy_key, bool migrated, Erase erase_native, Record &selected) {
  selected = Record{};
  auto native = preferences->template make_preference<Record>(native_key, true);
  auto stable = preferences->template make_preference<Record>(stable_key, true);
  if (migrated) {
    if (!native.load(&selected)) stable.load(&selected);
  } else {
    auto legacy = preferences->template make_preference<Record>(legacy_key, true);
    if (!legacy.load(&selected)) stable.load(&selected);
  }
  if (!has_named_network(selected)) selected = Record{};
  const bool ok = has_named_network(selected) ? native.save(&selected)
      : (preferences->sync() && erase_native());
  return ok && stable.save(&selected) && preferences->sync();
}
template<typename Record, typename Preferences, typename Preference>
bool mirror_wifi_record_cached(Preferences *preferences, Preference current, Preference stable) {
  Record saved{}, previous{};
  if (!current.load(&saved)) return true;
  if (stable.load(&previous) && std::memcmp(&saved, &previous, sizeof(saved)) == 0) return true;
  return stable.save(&saved) && preferences->sync();
}
template<typename Record, typename Preferences>
bool mirror_wifi_record(Preferences *preferences, uint32_t current_key, uint32_t stable_key) {
  return mirror_wifi_record_cached<Record>(preferences,
      preferences->template make_preference<Record>(current_key, true),
      preferences->template make_preference<Record>(stable_key, true));
}
class ResetSequence {
 public:
  template<typename Clear> bool request(uint32_t now, Clear clear) {
    if (active_ || !clear()) return false;
    started_ = now;
    active_ = true;
    return true;
  }
  bool active() const { return active_; }
  bool flash_on(uint32_t now) const {
    const uint32_t elapsed = uint32_t(now - started_);
    return active_ && elapsed < 1200 && elapsed % 400 < 200;
  }
  bool claim_reboot(uint32_t now) {
    if (!active_ || reboot_sent_ || uint32_t(now - started_) < 1200) return false;
    reboot_sent_ = true;
    return true;
  }
 protected:
  uint32_t started_{0};
  bool active_{false}, reboot_sent_{false};
};
}
