#pragma once
#include <cmath>
#include "esphome/core/component.h"
#include "esphome/components/output/float_output.h"
#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "w4l_math.h"

namespace esphome {
namespace w4l_light {

// Stock transition engine (decoded from the firmware, yglc_trans_manager). Not ported as a curve yet:
// ESPHome fades the brightness linearly and the gamma below shapes it. For reference, per step p of N, t = p/N:
//   type 0 linear, 1 value follows t^3 up and (1-t)^3 down, 2 t^3 up / 1-t^3 down (time based),
//   3 linear up / 1-t^3 down, 4 t^3 up / linear down.
// Stock values: white colour 0, white brightness 4; RGB colour 1, RGB brightness 0; step 10 ms.
class W4LLight : public light::LightOutput {
 public:
  void set_red(output::FloatOutput *o) { red_ = o; }
  void set_green(output::FloatOutput *o) { green_ = o; }
  void set_blue(output::FloatOutput *o) { blue_ = o; }
  void set_warm_white(output::FloatOutput *o) { warm_ = o; }
  void set_cold_white(output::FloatOutput *o) { cold_ = o; }
  void set_gamma(float g) { gamma_ = g; }
  void set_min_rgb(float v) { min_rgb_ = v; }
  void set_min_white(float v) { min_white_ = v; }
  void set_match_luminance(bool v) { match_luminance_ = v; }
  void set_min_bri_white(float v) { min_bri_white_ = v; }
  void set_min_bri_rgb(float v) { min_bri_rgb_ = v; }
  // Armed by the scene "Insect lure"; cleared automatically by the first write with any other colour.
  void set_raw_blue(bool v) { raw_blue_ = v; }

  light::LightTraits get_traits() override {
    auto traits = light::LightTraits();
    traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::COLD_WARM_WHITE});
    traits.set_min_mireds(1000000.0f / 6500.0f);  // cold end of the stock range
    traits.set_max_mireds(1000000.0f / 2700.0f);  // warm end of the stock range
    return traits;
  }

  void write_state(light::LightState *state) override {
    const auto &v = state->current_values;
    float rgb[3] = {0, 0, 0};
    float white[2] = {0, 0};  // warm, cold

    if (v.get_color_mode() == light::ColorMode::RGB) {
      if (raw_blue_ && !is_pure_blue(v.get_red(), v.get_green(), v.get_blue()))
        raw_blue_ = false;
      if (raw_blue_) {
        rgb[2] = v.get_state() * v.get_brightness() * v.get_color_brightness();  // blue LED alone, no correction
      } else {
        const float s = remap_min_bri(v.get_state() * v.get_brightness(), min_bri_rgb_) * v.get_color_brightness();
        rgb_to_duties(v.get_red() * s, v.get_green() * s, v.get_blue() * s, match_luminance_, rgb);
        apply_floor(rgb, 3, min_rgb_);
      }
    } else {
      const float level = remap_min_bri(v.get_state() * v.get_brightness(), min_bri_white_);
      const float mireds = v.get_color_temperature();
      const float kelvin = mireds > 1.0f ? 1000000.0f / mireds : 4000.0f;
      float warm = 0, cold = 0;
      cct_to_duties(kelvin, &warm, &cold);
      const float lin = std::pow(level, gamma_);
      white[0] = lin * warm;
      white[1] = lin * cold;
      apply_floor(white, 2, level > 0.0f ? min_white_ : 0.0f);
    }
    red_->set_level(rgb[0]);
    green_->set_level(rgb[1]);
    blue_->set_level(rgb[2]);
    warm_->set_level(white[0]);
    cold_->set_level(white[1]);
  }

 protected:
  output::FloatOutput *red_{nullptr}, *green_{nullptr}, *blue_{nullptr}, *warm_{nullptr}, *cold_{nullptr};
  float gamma_{2.2f};
  float min_rgb_{0.01f};
  float min_white_{0.0005f};
  bool match_luminance_{false};
  bool raw_blue_{false};
  float min_bri_white_{0.07f};  // stock dl trans_manager daylight_min_bri 7 %
  float min_bri_rgb_{0.05f};    // stock rgb trans_manager daylight_min_bri 5 %
};

}  // namespace w4l_light
}  // namespace esphome
