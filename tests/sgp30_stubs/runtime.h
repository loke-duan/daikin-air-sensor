#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#define ESP_LOGCONFIG(tag, ...) (void)(tag)
#define LOG_I2C_DEVICE(ptr) (void)(ptr)
namespace esphome {
inline uint32_t test_now = 0, test_epoch = 1800000000u;
inline uint32_t millis() { return test_now; }
struct Event { uint32_t at; std::function<void()> callback; };
inline std::vector<Event> events;
inline void advance(uint32_t now) {
  test_now = now;
  while (true) {
    auto it = std::find_if(events.begin(), events.end(), [now](const auto &e) { return e.at <= now; });
    if (it == events.end()) break;
    auto cb = it->callback;
    events.erase(it);
    cb();
  }
}
class PollingComponent {
 public:
  virtual ~PollingComponent() = default;
  virtual void setup() {}
  virtual void update() {}
  virtual void loop() {}
  virtual void dump_config() {}
  void set_timeout(uint32_t ms, std::function<void()> cb) { events.push_back({test_now + ms, cb}); }
  void mark_failed() { failed_ = true; }
  bool is_failed() const { return failed_; }
  void status_set_warning() {}
  void status_clear_warning() {}
 private:
  bool failed_{false};
};
inline uint32_t fnv1a_hash(const char *) { return 1234; }
inline uint32_t fnv1a_hash_extend(uint32_t hash, uint64_t serial) { return hash ^ uint32_t(serial); }
inline std::vector<uint8_t> preference;
inline bool save_fails = false;
inline unsigned saves = 0;
class ESPPreferenceObject {
 public:
  template<class T> bool load(T *v) {
    if (preference.size() != sizeof(T)) return false;
    std::memcpy(v, preference.data(), sizeof(T));
    return true;
  }
  template<class T> bool save(const T *v) {
    if (save_fails) return false;
    ++saves;
    const auto *p = reinterpret_cast<const uint8_t *>(v);
    preference.assign(p, p + sizeof(T));
    return true;
  }
};
struct Preferences {
  template<class T> ESPPreferenceObject make_preference(uint32_t, bool) { return {}; }
};
inline Preferences preferences;
inline Preferences *global_preferences = &preferences;
namespace sensor {
class Sensor {
 public:
  float state{NAN};
  bool has_state() const { return has_; }
  void publish_state(float v) { state = v; has_ = true; }
 private:
  bool has_{false};
};
}
namespace text_sensor {
class TextSensor {
 public:
  std::string state;
  bool has_state() const { return has_; }
  void publish_state(const char *v) { state = v; has_ = true; }
 private:
  bool has_{false};
};
}
namespace binary_sensor {
class BinarySensor {
 public:
  bool state{false};
  bool has_state() const { return has_; }
  void publish_state(bool v) { state = v; has_ = true; }
 private:
  bool has_{false};
};
}
namespace time {
struct Now {
  uint32_t timestamp;
  bool is_valid() const { return timestamp >= 1546300800u; }
};
class RealTimeClock {
 public:
  Now utcnow() { return {test_epoch ? test_epoch + test_now / 1000 : 0}; }
};
}
namespace sensirion_common {
// Mock the shared CRC/I2C transport; read_error models NACK or failed word CRC.
class SensirionI2CDevice {
 public:
  bool get_register(uint16_t command, uint16_t *words, uint8_t len, uint8_t) {
    if (read_error) return false;
    for (uint8_t i = 0; i < len; ++i) words[i] = command == 0x3682 ? uint16_t(i + 1) : 0x22;
    return true;
  }
  bool get_register(uint16_t command, uint16_t &word, uint8_t delay) {
    return get_register(command, &word, 1, delay);
  }
  bool write_command(uint16_t command, const uint16_t *words = nullptr, uint8_t len = 0) {
    writes.push_back({command});
    for (uint8_t i = 0; i < len; ++i) writes.back().push_back(words[i]);
    last_command = command;
    return !write_error;
  }
  bool write_command(uint16_t command, uint16_t word) { return write_command(command, &word, 1); }
  bool read_data(uint16_t *words, uint8_t) {
    if (read_error) return false;
    words[0] = last_command == 0x2015 ? 0x8123 : 500;
    words[1] = last_command == 0x2015 ? 0x9876 : 30;
    return true;
  }
  uint16_t last_command{0};
  bool read_error{false}, write_error{false};
  std::vector<std::vector<uint16_t>> writes;
};
}
}  // namespace esphome
