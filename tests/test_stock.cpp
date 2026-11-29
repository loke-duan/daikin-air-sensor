#include "components/daikin_air_core/stock_compensation.h"
#include "stock_golden.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
using namespace esphome::daikin_air_core::stock;
float from_bits(unsigned bits) { float x; std::memcpy(&x, &bits, 4); return x; }
unsigned to_bits(float x) { unsigned bits; std::memcpy(&bits, &x, 4); return bits; }
int main() {
  for (const auto &v : VOC_GOLDEN)
    assert(voc_resistance(v.r, v.t, v.h) == float(v.result));
  for (const auto &v : PM_GOLDEN) {
    float x=pm25(from_bits(v.raw_bits),from_bits(v.t_bits),v.g2?Model::G2_PM2105:Model::G1);
    assert(v.valid ? x==v.expected : std::isnan(x));
  }
  for (const auto &v : CO2_GOLDEN) {
    float x=co2(from_bits(v.raw_bits),from_bits(v.t_bits),v.g2?Model::G2_PM2105:Model::G1);
    assert(v.valid ? x==v.expected : std::isnan(x));
  }
  for (const auto &v : HUMIDITY_GOLDEN) {
    float x=humidity(from_bits(v.raw_bits),from_bits(v.t_bits),Model::G2_PM2105);
    if (!(v.valid ? to_bits(x)==v.result_bits : std::isnan(x)))
      std::fprintf(stderr,"humidity T=%g raw=%g expected=%08x actual=%08x valid=%d\n",from_bits(v.t_bits),from_bits(v.raw_bits),v.result_bits,to_bits(x),v.valid);
    assert(v.valid ? to_bits(x)==v.result_bits : std::isnan(x));
  }
  assert(temperature(33, Model::G1) == 31);
  assert(std::fabs(temperature(33, Model::G2_PM2105) - 28.1f) < 0.00001f);
  assert(std::isnan(temperature(0, Model::G2_PM2105)));
  assert(humidity(50, 25, Model::G1) == 51);
  assert(std::fabs(humidity(50, 25.1f, Model::G2_PM2105) - 60.7934379578f) < 0.00002f);
  assert(std::isnan(humidity(90, 25.1f, Model::G2_PM2105)));
  assert(pm25(100, 33, Model::G1) == 108);
  assert(pm25(100, 28.1f, Model::G2_PM2105) == 114);
  assert(co2(1000, 33, Model::G1) == 950);
  assert(co2(1000, 28.1f, Model::G2_PM2105) == 999);
  assert(co2(400, 33, Model::G1) == 380);
  assert(std::isnan(co2(400, 33, Model::G2_PM2105)));
  assert(std::isnan(pm25(0, 25, Model::G2_PM2105)));
  assert(std::isnan(pm25(100, unavailable(), Model::G1)));
  assert(std::isnan(co2(unavailable(), 30, Model::G1)));
  assert(std::fabs(tvoc_curve(255) - 0.530399978f) < 1e-7f);
  assert(std::fabs(tvoc_curve(256) - 0.543998599f) < 1e-7f);
  assert(tvoc_curve(0) == 0.01f && tvoc_curve(60000) == 2);
  TvocDisplay batch;
  for (unsigned i=0; i<79; ++i) assert(std::isnan(batch.update(100, i*1000)));
  assert(std::fabs(batch.update(100, 79000) - 0.208f) < 1e-6f);
  assert(std::isnan(batch.update(unavailable(), 80000)));
  assert(std::isnan(batch.update(100, 81000)));
  TvocDisplay isolated;
  assert(std::isnan(isolated.update(100, 100000)));
  VocLevel grade;
  assert(std::isnan(grade.update(1.0f, 25, 50, 0)));
  for (uint32_t t=3000;t<=300000;t+=3000) {
    const float value=grade.update(1.0f,25,50,t);
    assert(t<300000 ? std::isnan(value) : value==1);
  }
  assert(grade.update(1.5f,25,50,303000) >= 2);
  assert(std::isnan(grade.update(unavailable(),25,50,306000)));
  assert(std::isnan(grade.update(1.0f,unavailable(),50,309000)));
}
