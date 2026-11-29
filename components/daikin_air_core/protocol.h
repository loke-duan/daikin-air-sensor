#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome::daikin_air_core {

// All ages use unsigned subtraction so the millis() rollover is harmless.
struct SampleAge {
  uint32_t at{0};
  bool valid{false};
  void received(uint32_t now) { at = now; valid = true; }
  bool expire(uint32_t now, uint32_t limit) {
    if (!valid || uint32_t(now - at) < limit) return false;
    valid = false;
    return true;
  }
};

struct Co2Frame { uint16_t ppm; uint8_t df3; uint8_t df4; };

// Fixed-size sliding window: a bad frame can contain the next frame's header.
// No dynamic allocation, and independent state for each UART owner.
class Co2Parser {
 public:
  void reset() { used_ = 0; }
  bool push(uint8_t byte, Co2Frame &out) {
    bytes_[used_++] = byte;
    while (used_ && (bytes_[0] != 0x16 || (used_ >= 2 && bytes_[1] != 5) ||
                    (used_ >= 3 && bytes_[2] != 1))) shift_();
    if (used_ != sizeof(bytes_)) return false;
    uint8_t sum = 0;
    for (uint8_t b : bytes_) sum = uint8_t(sum + b);
    if (sum != 0) { errors++; shift_(); return false; }
    out = {uint16_t((uint16_t(bytes_[3]) << 8) | bytes_[4]), bytes_[5], bytes_[6]};
    reset();
    return true;
  }
  uint32_t errors{0};
 protected:
  void shift_() {
    for (size_t i = 1; i < used_; i++) bytes_[i - 1] = bytes_[i];
    used_--;
  }
  uint8_t bytes_[8]{};
  size_t used_{0};
};

inline bool co2_usable(const Co2Frame &frame, bool legacy, uint32_t elapsed, uint32_t warmup) {
  return elapsed >= warmup && frame.ppm >= 250 && frame.ppm <= 10000 &&
         (legacy || (frame.df3 & 0x7F) == 0);
}

struct PmFrame { uint16_t pm25; uint16_t pm10; uint16_t mode; uint8_t status; };
inline bool decode_pm(const uint8_t *data, size_t size, bool leading_byte, PmFrame &out) {
  const size_t offset = leading_byte ? 1 : 0;
  if (size != 22 + offset || data[offset] != 0x16 || data[offset + 1] != 22) return false;
  uint8_t checksum = 0;
  for (size_t i = offset; i < offset + 21; i++) checksum ^= data[i];
  if (checksum != data[offset + 21]) return false;
  const uint8_t *p = data + offset;
  out = {uint16_t((uint16_t(p[5]) << 8) | p[6]), uint16_t((uint16_t(p[7]) << 8) | p[8]),
         uint16_t((uint16_t(p[9]) << 8) | p[10]), p[2]};
  return true;
}

// Model names do not uniquely identify the on-wire layout. The manufacturer
// documents 22 bytes; some community variants expose one leading byte. In a
// 23-byte read a standard 22-byte frame can also be followed by an idle byte.
// Accept either layout only after complete header/length/XOR validation.
inline bool decode_pm_response(const uint8_t *data, size_t size, bool prefer_leading,
                               PmFrame &out, bool &leading) {
  if (size == 23 && prefer_leading && decode_pm(data, size, true, out)) {
    leading = true;
    return true;
  }
  if ((size == 22 || size == 23) && decode_pm(data, 22, false, out)) {
    leading = false;
    return true;
  }
  if (size == 23 && decode_pm(data, size, true, out)) {
    leading = true;
    return true;
  }
  return false;
}

// Dynamic mode can repeat the old result. A new completion is accepted only
// after an observed measuring state, never by comparing the concentration.
class PmCycle {
 public:
  void started(uint32_t now) { started_at_ = now; measuring_ = false; }
  bool observe(const PmFrame &frame, uint32_t now, uint32_t warmup) {
    if (frame.mode != 5) { measuring_ = false; return false; }
    if (frame.status == 3) { measuring_ = true; return false; }
    if (frame.status != 0x80) { measuring_ = false; return false; }
    if (!measuring_ || uint32_t(now - started_at_) < warmup) return false;
    measuring_ = false;
    return true;
  }
 protected:
  uint32_t started_at_{0};
  bool measuring_{false};
};
}  // namespace esphome::daikin_air_core
