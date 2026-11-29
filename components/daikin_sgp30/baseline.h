#pragma once
#include <cstdint>

namespace esphome::daikin_sgp30 {
// Stable across application/config versions; schema changes require a new key.
struct BaselineRecord {
  uint64_t serial{0};
  uint32_t saved_at{0};
  uint32_t version{1};
  uint16_t eco2{0}, tvoc{0};
  uint32_t reserved{0};
};
static_assert(sizeof(BaselineRecord) == 24);
enum class RecordState { VALID, INVALID, FUTURE, EXPIRED };
inline RecordState check_record(const BaselineRecord &r, uint64_t serial, uint32_t utc) {
  if (r.version != 1 || r.serial != serial || !r.saved_at || !r.eco2 || !r.tvoc)
    return RecordState::INVALID;
  if (utc < r.saved_at) return RecordState::FUTURE;
  return utc - r.saved_at <= 7u * 86400u ? RecordState::VALID : RecordState::EXPIRED;
}

// Elapsed learning time, never a claim of metrological calibration/clean air.
class Learning {
 public:
  void restored() { learned_ms_ = 0; seen_ = false; restored_ = true; }
  void interrupt() { learned_ms_ = 0; seen_ = false; restored_ = false; }
  void sample(uint32_t now) {
    if (seen_) {
      const uint32_t dt = now - last_;
      if (dt > 2000u) interrupt();
      else if (learned_ms_ < required_ms()) learned_ms_ += dt;
    }
    last_ = now;
    seen_ = true;
  }
  bool ready() const { return seen_ && learned_ms_ >= required_ms(); }
  bool is_restored() const { return restored_; }
  uint32_t required_ms() const { return restored_ ? 3600000u : 43200000u; }
 private:
  uint32_t learned_ms_{0}, last_{0};
  bool seen_{false}, restored_{false};
};
}  // namespace esphome::daikin_sgp30
