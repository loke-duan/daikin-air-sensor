#include "components/daikin_pm/daikin_pm.cpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace esphome;

// Literal 22-byte fixture from PM2005 I2C V0.04 field definitions. This is
// specification-derived, NOT a capture from the user's hardware. P22 is XOR.
static const std::vector<uint8_t> MEASURING{
    0x16,0x16,0x03,0,0,0,0x19,0,0x28,0,5,0,0,0,0,0,0,0,0,0,0,0x37};
static const std::vector<uint8_t> COMPLETED{
    0x16,0x16,0x80,0,0,0,0x19,0,0x28,0,5,0,0,0,0,0,0,0,0,0,0,0xb4};

static std::vector<uint8_t> wire(const std::vector<uint8_t> &frame, bool prefix) {
  auto result=frame;
  if(prefix) result.insert(result.begin(),0x51);
  else result.push_back(0xff); // Idle byte if a 23-byte probe is requested.
  return result;
}

static void check_layout(bool initial_preference, bool actual_prefix) {
  sensor::Sensor pm25,pm10;
  daikin_pm::DaikinPM p;
  p.set_pm25_sensor(&pm25);p.set_pm10_sensor(&pm10);p.set_leading_byte(initial_preference);
  test_now=0;p.setup();p.update();
  p.data=wire(MEASURING,actual_prefix);
  test_now=1000;p.update();
  test_now=2000;p.update(); // Second poll can discover a leading-byte layout.
  p.data=wire(COMPLETED,actual_prefix);
  test_now=36000;p.update();
  assert(pm25.state==25 && pm10.state==40 && p.writes==1);
  const size_t publishes=pm25.history.size();
  test_now=37000;p.update();
  assert(pm25.history.size()==publishes); // Repeated response is still stale.
  p.data=wire(MEASURING,actual_prefix);test_now=38000;p.update();
  p.data=wire(COMPLETED,actual_prefix);p.data[actual_prefix?22:21]^=1;
  test_now=39000;p.update();
  assert(pm25.history.size()==publishes); // Bad XOR never becomes a reading.
}
int main() {
  check_layout(true,false);   // G1/PM2005, manufacturer standard frame.
  check_layout(true,true);    // Community prefixed variant.
  check_layout(false,false);
  check_layout(false,true);
  std::puts("PM wire-layout regression: passed");
}
