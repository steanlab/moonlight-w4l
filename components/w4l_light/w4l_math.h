#pragma once
// Pure math, no ESPHome dependencies, so it can be unit-tested on a PC.
// All constants are taken from the NVS of the stock firmware (app_data.light_data_dual / light_data_rgb).
#include <cmath>

namespace esphome {
namespace w4l_light {

// ---- Tunable white: stock cct_tbl, percent of warm / cold per colour temperature (sum is always 100) ----
constexpr int CCT_N = 14;
constexpr float CCT_K[CCT_N] = {2700, 3000, 3400, 3700, 4000, 4500, 4750, 5000, 5250, 5500, 5800, 6000, 6300, 6500};
constexpr float CCT_WARM[CCT_N] = {95.83f, 83.58f, 68.47f, 58.07f, 48.49f, 34.30f, 27.91f,
                                   22.01f, 16.50f, 11.42f, 5.84f,  3.36f,  2.52f,  0.0f};
constexpr float CCT_COLD[CCT_N] = {4.17f,  16.42f, 31.53f, 41.93f, 51.51f, 65.70f, 72.09f,
                                   77.99f, 83.50f, 88.58f, 94.16f, 96.64f, 97.48f, 100.0f};

// kelvin -> fractions (0..1) of warm and cold, linear interpolation inside the stock table
inline void cct_to_duties(float kelvin, float *warm, float *cold) {
  if (kelvin <= CCT_K[0]) {
    *warm = CCT_WARM[0] / 100.0f;
    *cold = CCT_COLD[0] / 100.0f;
    return;
  }
  if (kelvin >= CCT_K[CCT_N - 1]) {
    *warm = CCT_WARM[CCT_N - 1] / 100.0f;
    *cold = CCT_COLD[CCT_N - 1] / 100.0f;
    return;
  }
  for (int i = 1; i < CCT_N; i++) {
    if (kelvin <= CCT_K[i]) {
      float t = (kelvin - CCT_K[i - 1]) / (CCT_K[i] - CCT_K[i - 1]);
      *warm = (CCT_WARM[i - 1] + t * (CCT_WARM[i] - CCT_WARM[i - 1])) / 100.0f;
      *cold = (CCT_COLD[i - 1] + t * (CCT_COLD[i] - CCT_COLD[i - 1])) / 100.0f;
      return;
    }
  }
}

// ---- RGB: stock matrix XYZ -> LED duty (Y normalised so that all three LEDs at 100 % give Y = 1) ----
constexpr float RGB_M[3][3] = {{1.6826f, -0.2300f, -0.2657f},
                               {-0.8598f, 1.9477f, -0.0009f},
                               {0.0649f, -0.1478f, 0.4610f}};

inline float srgb_eotf(float c) {
  if (c <= 0.0f) return 0.0f;
  if (c > 1.0f) c = 1.0f;
  return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

inline float max3(float a, float b, float c) { return a > b ? (a > c ? a : c) : (b > c ? b : c); }

// r, g, b: colour as coded values (0..1) already multiplied by brightness.
// match_luminance=false: strongest LED = brightest sRGB channel (vivid colours)
// match_luminance=true:  luminance follows the sRGB colour (saturated colours get dimmer)
inline void rgb_to_duties(float r, float g, float b, bool match_luminance, float out[3]) {
  const float lr = srgb_eotf(r), lg = srgb_eotf(g), lb = srgb_eotf(b);
  const float X = 0.4124564f * lr + 0.3575761f * lg + 0.1804375f * lb;
  const float Y = 0.2126729f * lr + 0.7151522f * lg + 0.0721750f * lb;
  const float Z = 0.0193339f * lr + 0.1191920f * lg + 0.9503041f * lb;

  // scale so that sRGB white (D65) puts the strongest LED exactly at 100 %
  static const float norm = [] {
    float w[3];
    for (int i = 0; i < 3; i++) w[i] = RGB_M[i][0] * 0.95047f + RGB_M[i][1] * 1.0f + RGB_M[i][2] * 1.08883f;
    return 1.0f / max3(w[0], w[1], w[2]);
  }();

  float d[3];
  for (int i = 0; i < 3; i++) {
    d[i] = (RGB_M[i][0] * X + RGB_M[i][1] * Y + RGB_M[i][2] * Z) * norm;
    if (d[i] < 0.0f) d[i] = 0.0f;  // outside of the LED gamut
  }
  const float m = max3(d[0], d[1], d[2]);
  if (m <= 0.0f) {
    out[0] = out[1] = out[2] = 0.0f;
    return;
  }
  float scale = match_luminance ? 1.0f : max3(lr, lg, lb) / m;
  if (m * scale > 1.0f) scale = 1.0f / m;
  for (int i = 0; i < 3; i++) out[i] = d[i] * scale;
}

// Lift the strongest channel to at least min_duty without changing the colour. Zero stays zero.
inline void apply_floor(float *v, int n, float min_duty) {
  float m = 0.0f;
  for (int i = 0; i < n; i++) m = v[i] > m ? v[i] : m;
  if (m > 0.0f && m < min_duty) {
    const float k = min_duty / m;
    for (int i = 0; i < n; i++) v[i] *= k;
  }
}

}  // namespace w4l_light
}  // namespace esphome

// Stock "daylight_min_bri" / RGB min brightness: the lowest brightness slider position (1 %) maps to
// min_bri, 100 % stays 100 %. level is 0..1, 0 stays 0.
inline float remap_min_bri(float level, float min_bri) {
  if (level <= 0.0f)
    return 0.0f;
  if (level > 1.0f)
    level = 1.0f;
  return min_bri + (1.0f - min_bri) * level;
}

// Insect lure: exactly (0, 0, 1) in RGB means "the blue LED alone", without the colour correction
// (which would add about 8 % red to hit the sRGB blue).
inline bool is_pure_blue(float r, float g, float b) { return r == 0.0f && g == 0.0f && b >= 0.999f; }
