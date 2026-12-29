#pragma once

#include "esphome/core/defines.h"

#if defined(USE_BK72XX) && defined(HDMI_SYNCBOX_PROFILES)

#include <cstdint>
#include <vector>

#include "esphome/components/light/light_state.h"
#include "esphome/components/number/number.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

namespace esphome::hdmi_syncbox {

// Stored in flash, one entry per profile. Settings and effects are stored by name hash, so that adding or
// reordering them in a later version keeps the saved profiles.
struct Profile {
  static constexpr unsigned MAX_SETTINGS = 12;  // Changing it discards the saved profiles.
  struct Setting {
    uint32_t key;  // 0 = unused
    float value;
  };
  char name[32];     // UTF-8. Empty = free slot
  uint32_t effect;   // 0 = fixed color
  uint8_t color[3];  // Not used by Ambilight
  uint8_t brightness;
  Setting settings[MAX_SETTINGS];
};

// Named sets of light and picture settings, for the home page and for other programs on the network.
//   GET  /profiles.json      {"max","active","last","profiles":[{"slot","name","effect","color","brightness","settings":{}}]}
//                            active = profile equal to the present settings; last = last one applied since boot
//   GET  /tv.json            settings for the TV program: {"rev","gamma","lampi","polizia","intensita"}; present when
//                            tv_gamma, tv_flashes, tv_police and tv_intensity are among the settings
//   POST /profiles/apply     n=name; if_on=1 does nothing while the strip is off (for automatic callers)
//   POST /profiles/save      n=name; stores the present settings, replacing a profile with the same name
//   POST /profiles/rename    n=name, to=new name
//   POST /profiles/delete    n=name
// Names ignore the case of ASCII letters. Requests run in the web server task, changes in the main loop.
class Profiles : public Component, public AsyncWebHandler {
 public:
  static constexpr unsigned MAX_PROFILES = 8;

  void set_light(light::LightState *light) { this->light_ = light; }
  void add_setting(const char *key, number::Number *number);
  // The first start creates "name" from the present settings, then the defaults.
  void set_initial_name(const char *name) { this->initial_name_ = name; }
  void add_default(const char *name, const char *effect) { this->defaults_.push_back({name, effect, {}}); }
  void add_default_setting(const char *key, float value);

  // For other parts of the firmware, main loop only. A slot keeps its number when profiles are renamed or deleted;
  // a new profile takes the first free slot.
  const char *get_name(unsigned slot) const { return slot < MAX_PROFILES ? this->profiles_[slot].name : ""; }
  void apply(unsigned slot) {
    if (slot < MAX_PROFILES)
      this->apply_(slot, false);
  }
  int get_active() const;  // -1 = none

  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  bool isRequestHandlerTrivial() const override { return false; }

 protected:
  struct Entry {
    const char *key;
    uint32_t hash;
    number::Number *number;
  };
  struct Default {
    const char *name, *effect;
    std::vector<Profile::Setting> settings;
  };

  Profile read_(unsigned slot) const;  // Safe from any task.
  int find_(const char *name) const;
  int free_slot_() const;
  void store_(unsigned slot, const Profile &profile);
  void capture_(Profile &profile) const;
  bool matches_(const Profile &profile) const;
  void apply_(unsigned slot, bool if_on);
  const char *effect_name_(uint32_t hash) const;
  uint32_t effect_index_(uint32_t hash) const;
  void add_missing_settings_();
  const number::Number *setting_(const char *key) const;
  void send_tv_(AsyncWebServerRequest *request);
  void send_list_(AsyncWebServerRequest *request);

  light::LightState *light_{nullptr};
  std::vector<Entry> settings_;
  const char *initial_name_{""};
  std::vector<Default> defaults_;
  Profile profiles_[MAX_PROFILES]{};  // Written by the main loop under InterruptLock.
  ESPPreferenceObject prefs_[MAX_PROFILES];
  int8_t last_{-1};
};

}  // namespace esphome::hdmi_syncbox

#endif
