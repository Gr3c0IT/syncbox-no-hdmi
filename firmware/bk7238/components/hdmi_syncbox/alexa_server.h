#pragma once

#include "esphome/core/defines.h"

#if defined(USE_BK72XX) && defined(HDMI_SYNCBOX_ALEXA)

#include <memory>
#include <string>

#include "alexa_hue.h"
#include "profiles.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/number/number.h"
#include "esphome/components/socket/socket.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

namespace esphome::hdmi_syncbox {

// Lets Echo devices on the same network control the strip by voice, posing as a Philips Hue bridge.
// Shows one light: on, brightness, color. A plain "on" always goes back to Ambilight, since no other light does it.
// A Hue light has no list of modes, so brightness 2% to 9% recalls the profile in slots 0 to 7. Routines in the Alexa app
// give each one a phrase. 1% is left out because "dim" often ends there.
// Web requests run in the web server task and see a copy of the state; changes are deferred to the main loop.
class AlexaServer : public Component, public AsyncWebHandler {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  void set_light(light::LightState *light) { this->light_ = light; }
  // Brightness of the Ambilight effect, in percent.
  void set_ambilight_brightness(number::Number *number) { this->ambilight_brightness_ = number; }
  // As called by voice.
  void set_name(const char *name) { this->state_.name = name; }

#ifdef HDMI_SYNCBOX_PROFILES
  void set_profiles(Profiles *profiles) { this->profiles_ = profiles; }
#endif

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override;
  // Echo devices send JSON labeled as a form: the server must parse it.
  bool isRequestHandlerTrivial() const override { return false; }

 protected:
  void open_socket_();
  void poll_socket_();
  void refresh_();
  void execute_(const HueCommand &cmd);
  bool apply_profile_(uint8_t bri);
  void set_brightness_(uint8_t bri);
  bool is_ambilight_() { return this->light_->get_effect_name() == "Ambilight"; }

  light::LightState *light_{nullptr};
  number::Number *ambilight_brightness_{nullptr};
#ifdef HDMI_SYNCBOX_PROFILES
  Profiles *profiles_{nullptr};
#endif

  Mutex mutex_;  // Guards the next three members.
  HueLight state_;
  HueIdentity id_;
  uint32_t commanded_ms_{0};  // Last command, 0 = none recently.

  std::unique_ptr<socket::Socket> socket_;
  uint32_t last_poll_ms_{0}, last_refresh_ms_{0}, last_network_ms_{0};
};

}  // namespace esphome::hdmi_syncbox

#endif
