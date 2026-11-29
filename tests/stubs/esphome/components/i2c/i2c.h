#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
namespace esphome::i2c {
enum ErrorCode { ERROR_OK, ERROR_UNKNOWN };
class I2CDevice {
 public:
  ErrorCode read(uint8_t *b, size_t n) {
    if(read_error || data.size()<n) return ERROR_UNKNOWN;
    for(size_t i=0;i<n;i++) b[i]=data[i];
    return ERROR_OK;
  }
  ErrorCode write(const uint8_t *b, size_t n) { writes++; sent.assign(b,b+n); return write_error?ERROR_UNKNOWN:ERROR_OK; }
  bool read_error{false}, write_error{false};
  unsigned writes{0};
  std::vector<uint8_t> data, sent;
};
}
