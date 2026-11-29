// Persisted record boundaries and continuous learning windows.
#include "components/daikin_sgp30/baseline.h"
#include <cassert>
using namespace esphome::daikin_sgp30;

int main() {
  BaselineRecord r{};
  r.serial = 0x123456789abcULL;
  r.saved_at = 1800000000u;
  r.eco2 = 0x8123;
  r.tvoc = 0x9876;
  assert(check_record(r, r.serial, r.saved_at) == RecordState::VALID);
  assert(check_record(r, r.serial, r.saved_at + 604800u) == RecordState::VALID);
  assert(check_record(r, r.serial, r.saved_at + 604801u) == RecordState::EXPIRED);
  assert(check_record(r, r.serial, r.saved_at - 1) == RecordState::FUTURE);
  assert(check_record(r, r.serial + 1, r.saved_at) == RecordState::INVALID);
  r.version = 2;
  assert(check_record(r, r.serial, r.saved_at) == RecordState::INVALID);
  r.version = 1;
  r.tvoc = 0;
  assert(check_record(r, r.serial, r.saved_at) == RecordState::INVALID);

  Learning cold;
  cold.sample(0);
  for (uint32_t t = 1000; t < 43200000u; t += 1000) cold.sample(t);
  assert(!cold.ready());
  cold.sample(43200000u);
  assert(cold.ready());
  cold.interrupt();
  assert(!cold.ready());

  Learning warm;
  warm.restored();
  const uint32_t origin = 0xffff0000u;  // crosses millis wrap during learning
  warm.sample(origin);
  for (uint32_t t = 1000; t <= 3600000u; t += 1000) warm.sample(origin + t);
  assert(warm.ready());
  warm.sample(origin + 3602001u);  // missing cadence discards the 1h shortcut
  assert(!warm.ready() && !warm.is_restored());
  assert(warm.required_ms() == 43200000u);
}
