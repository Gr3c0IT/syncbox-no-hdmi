#include "standby_lamp.h"

#ifdef USE_BK72XX

#include <algorithm>

#include "esphome/core/log.h"

namespace esphome::hdmi_syncbox {

static const char *const TAG = "hdmi_syncbox.lamp";
static constexpr uint32_t LAMP_PREF = 0x53424C50;  // "SBLP"
static constexpr uint32_t IDLE_SILENT_MS = 15000;  // The TV program restarts within 12 s after a failure.
static constexpr uint32_t IDLE_BLACK_MS = 60000;
static constexpr uint32_t RETURN_MS = 300;  // Picture needed before Ambilight comes back.
static constexpr uint32_t AGE_LIMIT_MS = 600000;

void StandbyLamp::setup(light::LightState *light) {
  this->light_ = light;
  this->pref_ = global_preferences->make_preference<Saved>(LAMP_PREF, true);
  Saved stored{};
  if (this->pref_.load(&stored) && stored.brightness > 0.0f && stored.brightness <= 1.0f)
    this->saved_ = stored;
}

void StandbyLamp::source_frame(uint32_t now, bool lit) {
  if (!lit || now - this->last_frame_ms_ > 1000 || !this->lit_)
    this->lit_since_ms_ = now;
  this->last_frame_ms_ = now;
  this->lit_ = lit;
  if (lit)
    this->last_lit_ms_ = now;
}

void StandbyLamp::loop(uint32_t now) {
  if (this->light_ == nullptr)
    return;
  // Old times stay old when millis() wraps.
  if (now - this->last_frame_ms_ > AGE_LIMIT_MS)
    this->last_frame_ms_ = now - AGE_LIMIT_MS;
  if (now - this->last_lit_ms_ > AGE_LIMIT_MS)
    this->last_lit_ms_ = now - AGE_LIMIT_MS;

  const bool on = this->light_->remote_values.is_on();
  const bool ambilight = on && this->is_ambilight_();
  const bool plain = on && this->light_->get_current_effect_index() == 0;
  this->idle_ = ambilight && this->without_picture_(now, IDLE_SILENT_MS, IDLE_BLACK_MS);

  // A plain light chosen while the TV shows a picture stays; so does the one restored at power-up.
  if (plain && !this->was_plain_)
    this->gives_way_ = this->started_ && this->is_dark(now);
  else if (on && !plain)
    this->gives_way_ = false;
  this->was_plain_ = plain;
  this->started_ = true;
  if (on)
    this->last_effect_ = this->light_->get_current_effect_index();

  if (!plain)
    return;
  if (this->gives_way_ && this->lit_ && now - this->last_frame_ms_ < 500 && now - this->lit_since_ms_ >= RETURN_MS) {
    ESP_LOGI(TAG, "Picture is back: Ambilight");
    this->light_->make_call().set_effect("Ambilight").set_save(false).perform();
    return;
  }
  this->remember_color_(now);
}

// Saved only when somebody changes it, and once the choice has settled.
void StandbyLamp::remember_color_(uint32_t now) {
  const auto &v = this->light_->remote_values;
  const float level = v.get_color_brightness();
  const Saved shown{v.get_red() * level, v.get_green() * level, v.get_blue() * level, v.get_brightness()};
  if (!(shown == this->seen_)) {
    this->seen_ = shown;
    this->seen_ms_ = now;
  } else if (!(shown == this->saved_) && now - this->seen_ms_ >= 5000 && shown.brightness > 0.0f) {
    this->saved_ = shown;
    this->pref_.save(&this->saved_);
  }
}

bool StandbyLamp::lights_instead(uint32_t now) const {
  if (!this->is_dark(now))
    return false;
  return this->light_->remote_values.is_on() ? this->is_ambilight_() : true;
}

void StandbyLamp::set_color(light::LightCall &call) {
  call.set_effect("None");
  call.perform();
  // Switching on with the color it already had resumes the previous effect. The strip is on now: ask again.
  if (this->light_->get_current_effect_index() != 0)
    this->light_->make_call().set_effect("None").set_save(false).perform();
}

void StandbyLamp::light_up(float brightness) {
  auto call = this->light_->turn_on();
  const float level = std::max({this->saved_.red, this->saved_.green, this->saved_.blue, 0.01f});
  call.set_rgb(this->saved_.red / level, this->saved_.green / level, this->saved_.blue / level);
  call.set_color_brightness(level);
  call.set_brightness(brightness > 0.0f ? brightness : this->saved_.brightness);
  // After a power cut the strip must follow the TV again, not come back as a lamp.
  call.set_save(false);
  this->set_color(call);
}

void StandbyLamp::turn_on(uint32_t now) {
  if (this->lights_instead(now)) {
    this->light_up();
  } else if (!this->is_dark(now) && !(this->light_->remote_values.is_on() && this->is_ambilight_())) {
    this->light_->turn_on().set_effect("Ambilight").perform();
  }
}

void StandbyLamp::resume(uint32_t now) {
  if (this->appears_on())
    return;
  const auto &effects = this->light_->get_effects();
  const bool animation = this->last_effect_ != 0 && this->last_effect_ <= effects.size() &&
                         effects[this->last_effect_ - 1]->get_name() != "Ambilight";
  if (!this->light_->remote_values.is_on() && (animation || (!this->is_dark(now) && !this->gives_way_))) {
    this->light_->turn_on().perform();
  } else {
    this->turn_on(now);
  }
}

void StandbyLamp::toggle(uint32_t now) {
  if (this->appears_on()) {
    this->light_->turn_off().perform();
  } else {
    this->resume(now);
  }
}

}  // namespace esphome::hdmi_syncbox

#endif
