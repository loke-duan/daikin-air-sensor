#include "components/daikin_air_core/protocol.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace esphome::daikin_air_core;

static std::array<uint8_t, 8> co2_frame(uint16_t ppm, uint8_t df3 = 1) {
  std::array<uint8_t, 8> b{0x16, 5, 1, uint8_t(ppm >> 8), uint8_t(ppm), df3, 0, 0};
  for (size_t i = 0; i < 7; i++) b[7] = uint8_t(b[7] - b[i]);
  return b;
}
static std::array<uint8_t, 23> pm_frame(bool leading, uint16_t pm25, uint8_t status = 0x80) {
  std::array<uint8_t, 23> b{};
  size_t o = leading ? 1 : 0;
  b[o] = 0x16; b[o+1] = 22; b[o+2] = status;
  b[o+5] = uint8_t(pm25 >> 8); b[o+6] = uint8_t(pm25);
  b[o+8] = 42; b[o+10] = 5;
  for (size_t i = o; i < o+21; i++) b[o+21] ^= b[i];
  return b;
}
int main() {
  Co2Parser parser, other;
  Co2Frame output{};
  auto valid = co2_frame(750);
  for (uint8_t noise : {0xFF, 0x16, 0x02, 0x16}) assert(!parser.push(noise, output));
  unsigned count = 0;
  for (auto b : valid) count += parser.push(b, output);
  assert(count == 1 && output.ppm == 750 && output.df3 == 1);
  // An incomplete frame must not be published; reset drops it between requests.
  for (size_t i=0; i<4; i++) assert(!parser.push(valid[i], output));
  parser.reset();
  auto bad=valid; bad[7]^=1;
  for (auto b : bad) assert(!parser.push(b, output));
  assert(parser.errors == 1);
  count=0;
  for (unsigned i=0; i<2; i++) for (auto b : valid) count+=parser.push(b,output);
  assert(count==2);
  // Embedded next-header recovery after a damaged prefix, not just clean framing.
  parser.reset();
  for (uint8_t b : {0x16, 5, 1, 0, 0}) parser.push(b, output);
  count=0;
  for (auto b : valid) count+=parser.push(b,output);
  assert(count==1 && output.ppm==750);
  assert(other.errors==0);
  assert(co2_usable(output,true,180000,180000));
  assert(!co2_usable(output,false,180000,180000));
  assert(!co2_usable(output,true,179999,180000));
  output.df3=0; assert(co2_usable(output,false,180000,180000));
  output.ppm=0; assert(!co2_usable(output,true,180000,180000));
  output.ppm=10001; assert(!co2_usable(output,true,180000,180000));
  output.ppm=0x1605; assert(co2_usable(output,true,180000,180000));

  PmFrame pm{};
  for (bool leading : {false,true}) {
    auto frame=pm_frame(leading,256);
    const size_t length=leading?23:22;
    assert(decode_pm(frame.data(),length,leading,pm));
    assert(pm.pm25==256 && pm.pm10==42 && pm.mode==5);
    assert(!decode_pm(frame.data(),length-1,leading,pm));
    frame[(leading?1:0)+6]^=1;
    assert(!decode_pm(frame.data(),length,leading,pm));
  }
  auto frame=pm_frame(false,100);
  frame[0]=0; assert(!decode_pm(frame.data(),22,false,pm));
  frame=pm_frame(false,100); frame[1]=21;
  assert(!decode_pm(frame.data(),22,false,pm));
  assert(decode_pm(pm_frame(false,100).data(),22,false,pm));
  PmCycle cycle, other_cycle;
  cycle.started(100);
  assert(!cycle.observe(pm,40000,36000)); // No observed measurement.
  pm.status=3; assert(!cycle.observe(pm,1000,36000));
  pm.status=0x80; assert(!cycle.observe(pm,36099,36000));
  assert(cycle.observe(pm,36100,36000));
  assert(!cycle.observe(pm,50000,36000)); // Repeated old result cannot renew age.
  pm.status=3; cycle.observe(pm,51000,36000);
  pm.status=0x80; assert(cycle.observe(pm,52000,36000)); // Same value, new cycle.
  assert(!other_cycle.observe(pm,52000,36000));
  pm.status=3; cycle.observe(pm,53000,36000);
  pm.mode=3; pm.status=0x80; assert(!cycle.observe(pm,54000,36000));
  pm.mode=5; assert(!cycle.observe(pm,55000,36000));
  SampleAge age; assert(!age.expire(100,30));
  age.received(0xfffffff0U);
  assert(!age.expire(0x0d,30));
  assert(age.expire(0x0e,30));
  assert(!age.expire(0x0f,30)); // Invalidate once.
  cycle.started(0xfffffff0U);
  pm.status=3; cycle.observe(pm,0xfffffff1U,36);
  pm.status=0x80; assert(cycle.observe(pm,0x14,36));
  std::puts("protocol behavior: passed");
}
