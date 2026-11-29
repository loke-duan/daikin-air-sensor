// Run only when compilation is authorized. Exercises actual driver, mocked I/O.
#include "components/daikin_sgp30/daikin_sgp30.cpp"
#include <cassert>
using namespace esphome;
using namespace esphome::daikin_sgp30;
struct Fixture {
  DaikinSGP30 driver;
  sensor::Sensor temperature, humidity, tvoc, age;
  text_sensor::TextSensor status;
  binary_sensor::BinarySensor ready;
  time::RealTimeClock clock;
  Fixture() {
    driver.set_clock(&clock);
    driver.set_temperature_source(&temperature);
    driver.set_humidity_source(&humidity);
    driver.set_tvoc(&tvoc);
    driver.set_baseline_age(&age);
    driver.set_baseline_status(&status);
    driver.set_baseline_ready(&ready);
    temperature.publish_state(25);
    humidity.publish_state(50);
    driver.setup();
    advance(10);
  }
  void tick(uint32_t now) {
    advance(now); driver.update();
    advance(now + 10); advance(now + 20);
    advance(now + 50); advance(now + 60); advance(now + 70);
  }
};
static unsigned count(const DaikinSGP30 &d, uint16_t command) {
  return std::count_if(d.writes.begin(), d.writes.end(), [command](const auto &w) { return w[0] == command; });
}
static void reset() {
  events.clear(); preference.clear(); saves = 0; save_fails = false;
  test_now = 0; test_epoch = 1800000000u;
}
static void saved(uint32_t utc) {
  BaselineRecord r{};
  r.serial = (uint64_t(1) << 32) | (uint64_t(2) << 16) | 3;
  r.saved_at = utc; r.eco2 = 0x8123; r.tvoc = 0x9876;
  ESPPreferenceObject p; assert(p.save(&r)); saves = 0;
}
int main() {
  reset(); saved(test_epoch - 100);
  {
    Fixture f;
    f.tick(1000);
    assert(f.driver.writes.back() == std::vector<uint16_t>({0x201e, 0x9876, 0x8123}));
    assert(!f.ready.state && std::isnan(f.tvoc.state));
    for (uint32_t t = 2000; t <= 3602000; t += 1000) f.tick(t);
    assert(f.ready.state && saves == 1);
    assert(f.status.state == "运行中");
    assert(f.tvoc.state == 30 && f.age.state < 0.01f);
    f.driver.read_error = true; f.tick(3603000);
    assert(!f.ready.state && f.status.state == "通信异常");
    advance(3608000); f.driver.loop();
    assert(std::isnan(f.tvoc.state));
  }
  reset(); saved(test_epoch - 604802u);
  {
    Fixture f; f.tick(1000);
    assert(count(f.driver, 0x201e) == 0 && !f.ready.state);
    f.tick(21000);  // startup exclusion precedes the learning reason in HA
    assert(f.status.state == "学习中（保存基线已过期）");
  }
  reset(); saved(test_epoch + 100);
  {
    Fixture f; f.tick(1000);
    assert(count(f.driver, 0x201e) == 0 && !f.ready.state);
  }
  reset(); saved(test_epoch - 100); test_epoch = 0;
  {
    Fixture f;
    for (uint32_t t = 1000; t <= 301000; t += 1000) f.tick(t);
    test_epoch = 1800000000u; f.tick(302000);
    assert(count(f.driver, 0x201e) == 0 && !f.ready.state);
  }
  reset(); test_epoch = 0;
  {
    Fixture f;
    for (uint32_t t = 1000; t <= 43201000u; t += 1000) f.tick(t);
    assert(f.ready.state && saves == 0 && f.status.state == "运行中（等待时间保存）");
    test_epoch = 1800000000u; save_fails = true; f.tick(43202000u);
    assert(f.ready.state && f.status.state == "运行中（基线保存失败）" && saves == 0);
  }
  reset();
  {
    Fixture f;
    advance(1000); f.driver.update();
    advance(1501);  // delayed I2C response cannot be called a fresh sample
    assert(std::isnan(f.tvoc.state) && !f.ready.state);
    assert(f.status.state == "通信异常");
  }
  reset(); saved(test_epoch - 100);
  {
    Fixture f;
    advance(1000); f.driver.update();
    advance(1501);  // delayed restore also rechecks time/freshness
    assert(count(f.driver, 0x201e) == 0 && !f.ready.state);
  }
}
