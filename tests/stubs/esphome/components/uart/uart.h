#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>
namespace esphome::uart {
class UARTDevice {
 public:
  size_t available() { return rx.size(); }
  bool read_byte(uint8_t *out) { if(rx.empty()) return false; *out=rx.front(); rx.pop_front(); return true; }
  void write_array(const uint8_t *b, size_t n) { tx.insert(tx.end(),b,b+n); }
  std::deque<uint8_t> rx;
  std::vector<uint8_t> tx;
};
}
