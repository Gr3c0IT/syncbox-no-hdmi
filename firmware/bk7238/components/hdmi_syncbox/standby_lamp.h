#pragma once

#include "esphome/core/defines.h"

#ifdef USE_BK72XX

#include <cstdint>

#include "esphome/components/light/light_state.h"
#include "esphome/core/preferences.h"

namespace esphome::hdmi_syncbox {

// With the TV off, Ambilight stays selected and the strip is dark, so that it follows the TV when it comes back.
// People see that as "off": this class says so, and turns an "on" given meanwhile into a plain light, which gives way
// to Ambilight as soon as the TV shows a picture. Main loop only, except is_idle().
class StandbyLamp {
 public:
  void setup(light::LightState *light);
  void loop(uint32_t now);
  // Every frame of the source in use, or received while the strip does something else.
  void source_frame(uint32_t now, bool lit);

  // Ambilight without a picture for long enough not to be a pause or a dark scene: shown as off.
  bool is_idle() const { return this->idle_; }
  bool appears_on() const { return this->light_->remote_values.is_on() && !this->idle_; }
  // The strip is dark now: used when a command arrives, since nobody asks for light while it is lit.
  bool is_dark(uint32_t now) const { return this->without_picture_(now, 2000, 5000); }

  void turn_on(uint32_t now);  // Ambilight, or the plain light if there is no picture.
  void resume(uint32_t now);   // What was on before, with the same exception.
  void toggle(uint32_t now);
  void light_up(float brightness = 0.0f);  // The last plain light. 0 keeps its brightness.
  bool lights_instead(uint32_t now) const;  // Whether a command to an off or idle strip needs the plain light.
  void set_color(light::LightCall &call);  // Performs a call that must end in a plain color.

 private:
  struct Saved {
    float red, green, blue, brightness;
    bool operator==(const Saved &o) const {
      return this->red == o.red && this->green == o.green && this->blue == o.blue && this->brightness == o.brightness;
    }
  };
  bool without_picture_(uint32_t now, uint32_t silent_ms, uint32_t black_ms) const {
    return now - this->last_frame_ms_ >= silent_ms || now - this->last_lit_ms_ >= black_ms;
  }
  bool is_ambilight_() const { return this->light_->get_effect_name() == "Ambilight"; }
  void remember_color_(uint32_t now);

  light::LightState *light_{nullptr};
  ESPPreferenceObject pref_;
  Saved saved_{1.0f, 0.706f, 0.42f, 1.0f};  // Warm white until a plain color is chosen.
  Saved seen_{};
  uint32_t seen_ms_{0};
  uint32_t last_frame_ms_{0}, last_lit_ms_{0}, lit_since_ms_{0};
  uint32_t last_effect_{0};
  bool idle_{false}, lit_{false};
  bool started_{false}, was_plain_{false};
  bool gives_way_{false};  // The plain light was switched on without a picture.
};

}  // namespace esphome::hdmi_syncbox

#endif
