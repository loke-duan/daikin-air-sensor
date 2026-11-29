#pragma once
#include "control_logic.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/application.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esphome/core/helpers.h"
#include <cstdio>
#include <nvs.h>

namespace esphome::daikin_wifi_reset {
class WiFiReset : public Component {
 public:
  float get_setup_priority() const override { return 260.0f; }  // Before Wi-Fi setup (250).
  void setup() override {
    static_assert(sizeof(wifi::SavedWifiSettings) == 98);
    auto migration = global_preferences->make_preference<uint32_t>(LAYOUT_KEY, true);
    uint32_t layout = 0;
    const bool migrated = migration.load(&layout) && layout == 2;
    const bool ok = prepare_named_wifi_boot_record<wifi::SavedWifiSettings>(global_preferences,
        NATIVE_KEY, STABLE_KEY, LEGACY_17_KEY, migrated, [this]() { return erase_native_(); }, last_named_);
    const uint32_t version = 2;
    storage_ok_ = ok && migration.save(&version) && global_preferences->sync();
    // This must precede native start(), not run after it. Native start loads
    // the named record, or starts AP/portal directly when no record exists.
    auto *wifi = wifi::global_wifi_component;
    wifi->clear_sta();
    if (!storage_ok_) {
      wifi->set_enable_on_boot(false);  // Fail closed; never load an unvalidated wildcard.
      status_set_error();
      ESP_LOGE("daikin_wifi_reset", "WiFi preference preparation failed; radio remains disabled");
    }
    waiting_for_credentials_ = !has_named_network(last_named_);
    current_pref_ = global_preferences->make_preference<wifi::SavedWifiSettings>(NATIVE_KEY, true);
    stable_pref_ = global_preferences->make_preference<wifi::SavedWifiSettings>(STABLE_KEY, true);
  }
  void set_button_pressed_level(bool value) { button_.set_pressed_level(value); }
  void observe_button_level(bool level) { button_.observe(level); }
  bool active() const { return sequence_.active(); }
  bool flash_on() const { return sequence_.flash_on(millis()); }
  void request() {
    if (sequence_.active()) return;
    const bool ok = sequence_.request(millis(), []() {
      // An explicit empty mirror is authoritative after reset. Legacy records
      // are never re-adopted once the layout marker is present.
      return clear_wifi_record<wifi::SavedWifiSettings>(global_preferences, NATIVE_KEY) &&
             clear_wifi_record<wifi::SavedWifiSettings>(global_preferences, STABLE_KEY) &&
             clear_wifi_record<wifi::SavedWifiSettings>(global_preferences, LEGACY_17_KEY) &&
             clear_wifi_record<wifi::SavedWifiSettings>(global_preferences, LEGACY_14_KEY);
    });
    if (!ok) {
      status_set_error();
      ESP_LOGE("daikin_wifi_reset", "WiFi credential clear failed; no success flash or reboot");
    } else {
      status_clear_error();
      ESP_LOGI("daikin_wifi_reset", "WiFi credentials cleared; flashing then restarting for provisioning");
    }
  }
  void loop() override {
    if (!App.is_setup_complete()) return;
    const uint32_t now = millis();
    if (button_.poll(now)) request();
    if (sequence_.claim_reboot(now)) App.safe_reboot();
    if (sequence_.active() || !storage_ok_) return;
    auto *wifi = wifi::global_wifi_component;
    // Captive portal accepts empty form fields. Never let such an entry reach
    // the scan matcher: restore the last named entry or keep AP-only mode.
    if (wifi->has_sta() && wifi->get_sta().get_ssid().empty()) {
      wifi::SavedWifiSettings pending{};
      if (!current_pref_.load(&pending) || !has_named_network(pending)) {
        if (has_named_network(last_named_)) {
          if (!current_pref_.save(&last_named_) || !global_preferences->sync()) status_set_error();
          set_named_sta_(last_named_);
        } else {
          wifi->clear_sta();  // AP is already started by native setup in this path.
          if (!global_preferences->sync() || !erase_native_()) status_set_error();
        }
      }
    }
    if (uint32_t(now - last_mirror_) < 500) return;
    last_mirror_ = now;
    wifi::SavedWifiSettings saved{};
    if (!current_pref_.load(&saved) || !has_named_network(saved)) return;
    if (!mirror_wifi_record_cached<wifi::SavedWifiSettings>(global_preferences, current_pref_, stable_pref_)) {
      status_set_error();
      return;
    }
    last_named_ = saved;
    if (waiting_for_credentials_) {
      waiting_for_credentials_ = false;
      set_named_sta_(saved);
      wifi->start_scanning();  // Native AP-only state needs an explicit handover.
    }
  }
 protected:
  void set_named_sta_(const wifi::SavedWifiSettings &saved) {
    wifi::WiFiAP target;
    target.set_ssid(saved.ssid);
    target.set_password(saved.password);
    wifi::global_wifi_component->set_sta(target);
  }
  bool erase_native_() {
    char key[16];
    std::snprintf(key, sizeof(key), "%lu", static_cast<unsigned long>(NATIVE_KEY));
    const auto handle = global_preferences->nvs_handle;
    const esp_err_t err = nvs_erase_key(handle, key);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) return false;
    return nvs_commit(handle) == ESP_OK;
  }
  // Native AP-only Wi-Fi uses this key before loading a saved STA. Its key no
  // longer depends on the YAML/config hash, so future OTA keeps the last network.
  static constexpr uint32_t NATIVE_KEY = 88491487UL;
  static constexpr uint32_t STABLE_KEY = 0xDA1C0F01U;
  static constexpr uint32_t LAYOUT_KEY = 0xDA1C0F02U;
  static constexpr uint32_t LEGACY_17_KEY = fnv1a_hash_extend(0x4fb177d3U, "2026.11.0");
  static constexpr uint32_t LEGACY_14_KEY = fnv1a_hash_extend(0x6deb9336U, "2026.11.0");
  ESPPreferenceObject current_pref_, stable_pref_;
  wifi::SavedWifiSettings last_named_{};
  uint32_t last_mirror_{0};
  bool waiting_for_credentials_{false}, storage_ok_{false};
  ButtonHold button_;
  ResetSequence sequence_;
};
}
