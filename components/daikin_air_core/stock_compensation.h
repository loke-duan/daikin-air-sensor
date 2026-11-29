#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("fp-contract=off")
#endif

namespace esphome::daikin_air_core::stock {
// Independently implemented from local original applications; see
// docs/stock-sensor-followup.md. No network/time/NVS/calibration commands.
enum class Model { G1, G2_PM2105 };
inline float unavailable() { return std::numeric_limits<float>::quiet_NaN(); }
inline float temperature(float raw, Model model) {
  if (!std::isfinite(raw)) return unavailable();
  const float result = raw - (model == Model::G1 ? 2.0f : 4.9f);
  if (model == Model::G2_PM2105 &&
      (raw == 0 || raw < -20 || raw > 60 || result < -20 || result > 60)) return unavailable();
  return result;
}

inline double log_pressure(float kelvin) {
  const float r = 273.16f / kelvin;
  const float first = (1.0f - r) * 10.79574f + 0.78614f;
  double value = double(first) - std::log10(double(kelvin / 273.16f)) * 5.0279998779296875;
  value += (1.0 - std::pow(10.0, (double(kelvin) / 273.16 - 1.0) * -8.296899795532227)) *
           0.00011504750000312924;
  // Original 2022 application has no '-1' after this final power term.
  value += std::pow(10.0, (1.0 - 273.16 / double(kelvin)) * 4.76954984664917) *
           0.0004287300107534975;
  return value;
}
inline float pressure(float kelvin) { return float(100.0 * std::pow(10.0, log_pressure(kelvin))); }
inline float humidity(float raw, float corrected_t, Model model) {
  if (!std::isfinite(raw)) return unavailable();
  if (model == Model::G1) return std::clamp(raw + 1.0f, 0.0f, 100.0f);
  if (!std::isfinite(corrected_t) || raw < 1 || raw > 100) return unavailable();
  const float e_raw = pressure((corrected_t + 4.9f) + 273.15f);
  const float q = (e_raw * (raw * 622.0f)) / (10132500.0f - e_raw * raw);
  const float q1 = q * 0.8915f + 0.2632f;
  const float e = pressure(corrected_t + 273.15f);
  const float result = (q1 * 10132500.0f) / (e * (q1 + 622.0f));
  return std::isfinite(result) && result >= 1 && result <= 100 ? result : unavailable();
}
inline float factor(float source_t) {
  return source_t > 28.0f ? 1.0f - (source_t - 28.0f) / 100.0f : 1.0f;
}
// source_t is raw HDC temperature for G1, corrected HDC temperature for G2.
// Invalid source values remain unavailable; never reproduce indefinite old data.
inline float pm25(float raw, float source_t, Model model) {
  if (!std::isfinite(raw) || !std::isfinite(source_t) || raw < 0 || source_t < -40 || source_t > 125)
    return unavailable();
  if (model == Model::G2_PM2105 && (raw < 1 || raw > 1000)) return unavailable();
  float result = raw + ((raw * (raw * 0.0013f) - raw * 0.0357f) + 5.2954f);
  if (source_t > 28) result *= factor(source_t);
  return std::trunc(std::clamp(result, 0.0f, 300.0f));
}
inline float co2(float raw, float source_t, Model model) {
  if (!std::isfinite(raw) || !std::isfinite(source_t) || raw < 0 || source_t < -40 || source_t > 125)
    return unavailable();
  if (model == Model::G2_PM2105 && (raw < 400 || raw > 3000)) return unavailable();
  const float result = std::trunc(raw * factor(source_t));
  if (model == Model::G2_PM2105 && (result < 400 || result > 3000)) return unavailable();
  return result;
}

// Numeric lookup data from the local G1 application, not copied driver code.
// Table B @3f40a300 (101 float32 values), A @3f40a494 (16 values).
inline constexpr float VOC_B[] = {
  2.66829991f, 2.66829991f, 1.97510004f, 1.65639997f, 1.46200001f, 1.32700002f,
  1.22609997f, 1.14670002f, 1.08220005f, 1.02820003f, 0.982299984f, 0.942499995f,
  0.907500029f, 0.876600027f, 0.848800004f, 0.823800027f, 0.800999999f, 0.780200005f,
  0.761099994f, 0.743499994f, 0.727100015f, 0.711899996f, 0.697600007f, 0.684300005f,
  0.671800017f, 0.660000026f, 0.648800015f, 0.638300002f, 0.628300011f, 0.618799984f,
  0.609799981f, 0.601199985f, 0.592899978f, 0.585099995f, 0.577499986f, 0.570299983f,
  0.563399971f, 0.556699991f, 0.550300002f, 0.544099987f, 0.538200021f, 0.532500029f,
  0.526899993f, 0.521600008f, 0.51639998f, 0.511399984f, 0.506500006f, 0.501800001f,
  0.497299999f, 0.492799997f, 0.488499999f, 0.484299988f, 0.480300009f, 0.476300001f,
  0.472499996f, 0.468699992f, 0.46509999f, 0.461499989f, 0.458000004f, 0.454699993f,
  0.451400012f, 0.448100001f, 0.444999993f, 0.441900015f, 0.438899994f, 0.435900003f,
  0.433099985f, 0.430200011f, 0.42750001f, 0.424800009f, 0.422100008f, 0.41960001f,
  0.416999996f, 0.414499998f, 0.412099987f, 0.409700006f, 0.407299995f, 0.405000001f,
  0.402799994f, 0.400599986f, 0.398400009f, 0.396200001f, 0.39410001f, 0.392100006f,
  0.389999986f, 0.388000011f, 0.386099994f, 0.38409999f, 0.382200003f, 0.380400002f,
  0.378500015f, 0.376700014f, 0.374900013f, 0.373199999f, 0.371399999f, 0.369700015f,
  0.368099988f, 0.366400003f, 0.364800006f, 0.363200009f, 0.361600012f
};
inline constexpr float VOC_A[] = {
  1.0f, 1.25890005f, 1.58490002f, 1.99530005f, 2.51189995f, 3.16230011f,
  3.98110008f, 5.01189995f, 6.30959988f, 7.94329977f, 10.0f, 12.5889997f,
  15.849f, 19.9529991f, 25.1189995f, 31.6280003f
};
inline float interpolate(const float *table, float x) {
  const unsigned i = unsigned(x);
  return table[i] + (table[i + 1] - table[i]) * (x - float(i));
}
inline float voc_resistance(float resistance, float t, float h) {
  if (!std::isfinite(resistance) || !std::isfinite(t) || !std::isfinite(h) ||
      t < -42 || t > 125 || h < 0 || h > 100 || std::fabs(resistance) > 1.0e8f) return unavailable();
  const float a = std::clamp((t * 7.5f / (t + 237.3f)) * 10.0f, 0.0f, 14.99f);
  const float e = (h * (interpolate(VOC_A, a) * 6.11f)) / 100.0f;
  const float q = float((double(e) * 0.622 / (1013.25 - double(e))) * 1000.0);
  const float b = std::clamp(q + (((q * (q * 0.0021f)) + q * 0.3247f) + 1.0e-14f), 0.0f, 99.9f);
  return std::trunc(std::trunc(resistance) / interpolate(VOC_B, b));
}

class VocLevel {
 public:
  float update(float voltage, float t, float h, uint32_t now) {
    if (!std::isfinite(voltage) || voltage <= 0 || !std::isfinite(t) || !std::isfinite(h)) return unavailable();
    if (!started_) { started_ = true; started_at_ = now; }
    const float r = 34000.0f / voltage - 10700.0f;
    if (r <= 0) return unavailable();
    smooth_ = smooth_ * 0.846482f + r * 0.15351802f;
    const float current = voc_resistance(smooth_, t, h);
    if (!std::isfinite(current) || current <= 0) return unavailable();
    if (uint32_t(now - started_at_) < 300000u) return unavailable();
    if (!ready_) { ready_ = true; window_at_ = last_change_ = now; }
    if (baseline_ <= 0) baseline_ = current;
    if (uint32_t(now - window_at_) < 1200000u) {
      if (state_ == 0 && current > baseline_) baseline_ = current;
    } else {
      if (state_ == 0) baseline_ = std::max(current, maximum_);
      maximum_ = 0;
      window_at_ = now;
    }
    maximum_ = std::max(maximum_, current);
    const float ratio = current / baseline_;
    const bool worsening = state_ == 0 || (state_ == 1 && ratio < 0.94) ||
                           (state_ == 2 && ratio < 0.89) || (state_ == 3 && ratio < 0.84);
    const double up[] = {0.94, 0.89, 0.84, 0.78};
    const double down[] = {0.97, 0.92, 0.86, 0.82};
    const double *thresholds = worsening ? up : down;
    unsigned target = 0;
    while (target < 4 && double(ratio) < thresholds[target]) ++target;
    if (target > state_) { state_ = target; last_change_ = now; }
    else if (target < state_ && uint32_t(now - last_change_) >= 45000u) {
      --state_;
      last_change_ = now;
      if (state_ == 0) { baseline_ = maximum_ = current; window_at_ = now; }
    }
    return state_ == 0 ? 1.0f : state_ < 3 ? 2.0f : 4.0f;
  }
 private:
  bool started_{false}, ready_{false};
  unsigned state_{0};
  uint32_t started_at_{0}, window_at_{0}, last_change_{0};
  float smooth_{0}, baseline_{0}, maximum_{0};
};

inline float tvoc_curve(float ppb) {
  if (!std::isfinite(ppb) || ppb < 0) return unavailable();
  const float value = ppb <= 255 ? ppb * 0.00208f : float(0.38999998569488525 * std::exp(double(ppb * 0.0013f)));
  return std::clamp(value, 0.01f, 2.0f);
}
class TvocDisplay {
 public:
  float update(float raw, uint32_t now) {
    if (!std::isfinite(raw) || raw < 0) { reset_(); return unavailable(); }
    if (seen_ && uint32_t(now - last_at_) >= 5000u) reset_();
    seen_ = true;
    last_at_ = now;
    // Keep native startup conditioning. No invented baseline age or wall time.
    if (initial_ < 20) { ++initial_; return unavailable(); }
    sum_ += uint32_t(std::min(raw, 60000.0f));
    if (++count_ == 60) {
      last_ = tvoc_curve(float(sum_) / 60.0f);
      count_ = sum_ = 0;
    }
    return last_;
  }
 private:
  void reset_() { count_ = sum_ = 0; last_ = unavailable(); }
  unsigned initial_{0}, count_{0};
  uint32_t sum_{0}, last_at_{0};
  bool seen_{false};
  float last_{unavailable()};
};
}  // namespace esphome::daikin_air_core::stock

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
