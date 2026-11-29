#include "components/daikin_cm1106/daikin_cm1106.cpp"
#include "components/daikin_pm/daikin_pm.cpp"
#include <cassert>
#include <cstdio>
using namespace esphome;
static std::vector<uint8_t> co2_reply(uint16_t value, uint8_t status=1) {
  std::vector<uint8_t> f{0x16,5,1,uint8_t(value>>8),uint8_t(value),status,0,0};
  for(size_t i=0;i<7;i++) f[7]=uint8_t(f[7]-f[i]);
  return f;
}
static void feed(daikin_cm1106::DaikinCM1106 &c, const std::vector<uint8_t> &f) {
  c.rx.insert(c.rx.end(),f.begin(),f.end());
  c.loop();
}
static void pm_reply(daikin_pm::DaikinPM &p, uint8_t status, uint16_t value) {
  p.data.assign(23,0);p.data[0]=0x16;p.data[1]=22;p.data[2]=status;
  p.data[5]=uint8_t(value>>8);p.data[6]=uint8_t(value);p.data[8]=42;p.data[10]=5;
  for(size_t i=0;i<21;i++) p.data[21]^=p.data[i];
  p.update();
}
int main() {
  sensor::Sensor co2,status;
  daikin_cm1106::DaikinCM1106 c;
  c.set_co2_sensor(&co2);c.set_status_sensor(&status);c.set_legacy(true);
  test_now=100;c.setup();assert(std::isnan(co2.state));
  c.update(); assert(c.tx==std::vector<uint8_t>({0x11,1,1,0xED}));
  feed(c,co2_reply(550));assert(std::isnan(co2.state));
  test_now=180100;c.update();
  auto f=co2_reply(800);
  feed(c,std::vector<uint8_t>(f.begin(),f.begin()+3)); assert(std::isnan(co2.state));
  feed(c,std::vector<uint8_t>(f.begin()+3,f.end()));assert(co2.state==800 && status.state==1);
  test_now+=5000;c.update();
  auto bad=co2_reply(999);bad.back()^=1;feed(c,bad);assert(co2.state==800);
  test_now+=500;c.loop();assert(c.warning);
  test_now=210099;c.loop();assert(co2.state==800);
  test_now=210100;c.loop();assert(std::isnan(co2.state));
  c.update();feed(c,co2_reply(900));assert(co2.state==900 && !c.warning);
  // A late response must not become a fresh sample.
  test_now+=5000;c.update();test_now+=500;feed(c,co2_reply(1100));assert(co2.state==900);
  c.set_legacy(false);test_now+=5000;c.update();feed(c,co2_reply(700,1));assert(std::isnan(co2.state));
  test_now+=5000;c.update();feed(c,co2_reply(700,0));assert(co2.state==700);
  assert(c.tx.size()%4==0);
  for(size_t i=0;i<c.tx.size();i+=4) assert(c.tx[i+2]==1); // Never calibration/ABC.

  sensor::Sensor pm25,pm10;
  daikin_pm::DaikinPM p;p.set_pm25_sensor(&pm25);p.set_pm10_sensor(&pm10);
  test_now=0;p.setup();assert(std::isnan(pm25.state));
  p.write_error=true;p.update();assert(p.warning && p.writes==1);
  p.write_error=false;test_now=5000;p.update();assert(p.writes==2);
  assert(p.sent==std::vector<uint8_t>({0x16,7,5,0,0,0,0x14}));
  test_now=42000;pm_reply(p,0x80,100);assert(std::isnan(pm25.state));
  pm_reply(p,3,100);test_now++;pm_reply(p,0x80,100);assert(pm25.state==100 && pm10.state==42);
  size_t n=pm25.history.size();test_now++;pm_reply(p,0x80,200);assert(pm25.history.size()==n);
  test_now=162001;p.loop();assert(std::isnan(pm25.state));
  pm_reply(p,3,200);test_now++;pm_reply(p,0x80,200);assert(pm25.state==200);
  p.data[21]^=1;p.update();assert(p.warning && pm25.state==200);
  // Fault invalidates immediately, and requires a new start + warmup + cycle.
  pm_reply(p,2,200);assert(std::isnan(pm25.state));
  test_now+=5000;p.update();assert(p.writes==3);
  // A sporadic I2C failure must NOT restart mode/warmup. Reproduce after
  // 30 seconds, then complete the original cycle at 36 seconds.
  sensor::Sensor a,b;
  daikin_pm::DaikinPM transient;
  transient.set_pm25_sensor(&a);transient.set_pm10_sensor(&b);
  test_now=0;transient.setup();transient.update();
  test_now=30000;transient.read_error=true;transient.update();
  assert(transient.writes==1);
  transient.read_error=false;
  // The length probe switches after a read error; supply a valid prefixed frame.
  transient.data.assign(23,0);transient.data[1]=0x16;transient.data[2]=22;
  transient.data[3]=3;transient.data[11]=5;
  for(size_t i=1;i<22;i++) transient.data[22]^=transient.data[i];
  test_now=31000;transient.update();
  transient.data[22]^=3^0x80;transient.data[3]=0x80;
  test_now=36000;transient.update();
  assert(transient.writes==1 && a.state==0); // Original warmup was preserved.
  // PM2005 must also accept the documented 22-byte layout, even if the initial
  // read requested 23 bytes. This is a literal protocol fixture, not a helper
  // that repeats the production field indexing.
  sensor::Sensor c25,c10;
  daikin_pm::DaikinPM canonical;
  canonical.set_pm25_sensor(&c25);canonical.set_pm10_sensor(&c10);canonical.set_leading_byte(true);
  test_now=0;canonical.setup();canonical.update();
  canonical.data={0x16,0x16,0x03,0,0,0,0x19,0,0x28,0,5,0,0,0,0,0,0,0,0,0,0,0x37,0xff};
  test_now=1000;canonical.update();
  canonical.data.pop_back();canonical.data[2]=0x80;canonical.data[21]=0xb4;
  test_now=36000;canonical.update();
  assert(c25.state==25 && c10.state==40 && canonical.writes==1);
  // Several real read failures cause bounded recovery, with no write storm.
  canonical.read_error=true;
  for(unsigned i=0;i<5;i++) {test_now+=1000;canonical.update();}
  const unsigned writes_before=canonical.writes;
  test_now+=1000;canonical.update();assert(canonical.writes==writes_before);
  test_now+=4000;canonical.update();assert(canonical.writes==writes_before+1);
  std::puts("component behavior with fake UART/I2C: passed");
}
