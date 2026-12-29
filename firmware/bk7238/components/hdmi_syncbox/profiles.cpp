#include "profiles.h"

#if defined(USE_BK72XX) && defined(HDMI_SYNCBOX_PROFILES)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <strings.h>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::hdmi_syncbox {

static const char *const TAG = "hdmi_syncbox.profiles";

static constexpr uint32_t PROFILE_PREF = 0x50524F30;
static constexpr uint32_t PROFILES_READY_PREF = 0x50524F52;

static uint32_t hash_of(const char *text) { return fnv1a_hash(text); }

// Names go into JSON as they are, so quotes, backslashes and control characters are refused.
static bool valid_name(const char *name) {
  const size_t length = strlen(name);
  if (length == 0 || length >= sizeof(Profile::name) || name[0] == ' ' || name[length - 1] == ' ')
    return false;
  for (const char *c = name; *c != '\0'; c++) {
    if (static_cast<uint8_t>(*c) < 0x20 || *c == '"' || *c == '\\' || *c == 0x7F)
      return false;
  }
  return true;
}

static uint8_t to_byte(float level) { return static_cast<uint8_t>(std::lround(clamp(level, 0.0f, 1.0f) * 255.0f)); }

void Profiles::add_setting(const char *key, number::Number *number) {
  this->settings_.push_back({key, hash_of(key), number});
}

void Profiles::add_default_setting(const char *key, float value) {
  this->defaults_.back().settings.push_back({hash_of(key), value});
}

void Profiles::setup() {
  for (unsigned i = 0; i < MAX_PROFILES; i++) {
    this->prefs_[i] = global_preferences->make_preference<Profile>(PROFILE_PREF + i, true);
    Profile stored{};
    if (!this->prefs_[i].load(&stored))
      continue;
    stored.name[sizeof(stored.name) - 1] = '\0';
    if (valid_name(stored.name))
      this->profiles_[i] = stored;
  }

  auto ready_pref = global_preferences->make_preference<uint8_t>(PROFILES_READY_PREF, true);
  uint8_t ready = 0;
  if (!ready_pref.load(&ready) || ready != 1) {
    Profile current{};
    this->capture_(current);
    if (!this->defaults_.empty())  // The strip may be off now: do not turn its idle color into a profile.
      current.effect = hash_of(this->defaults_.front().effect);
    unsigned slot = 0;
    strncpy(current.name, this->initial_name_, sizeof(current.name) - 1);
    this->store_(slot++, current);
    for (const auto &item : this->defaults_) {
      if (slot >= MAX_PROFILES)
        break;
      Profile profile = current;
      memset(profile.name, 0, sizeof(profile.name));
      strncpy(profile.name, item.name, sizeof(profile.name) - 1);
      profile.effect = hash_of(item.effect);
      for (const auto &wanted : item.settings) {
        for (auto &setting : profile.settings) {
          if (setting.key == wanted.key)
            setting.value = wanted.value;
        }
      }
      this->store_(slot++, profile);
    }
    ready = 1;
    ready_pref.save(&ready);
    global_preferences->sync();
  } else {
    this->add_missing_settings_();
  }
  web_server_base::global_web_server_base->add_handler(this);
}

// Profiles saved by an older version get the present value of the settings that it did not have. Without this,
// applying them would leave those settings as the previous profile set them.
void Profiles::add_missing_settings_() {
  for (unsigned i = 0; i < MAX_PROFILES; i++) {
    Profile profile = this->profiles_[i];
    if (profile.name[0] == '\0')
      continue;
    bool changed = false;
    for (const auto &entry : this->settings_) {
      Profile::Setting *free = nullptr;
      bool found = false;
      for (auto &setting : profile.settings) {
        found |= setting.key == entry.hash;
        if (setting.key == 0 && free == nullptr)
          free = &setting;
      }
      if (found || free == nullptr || !entry.number->has_state())
        continue;
      *free = {entry.hash, entry.number->state};
      changed = true;
    }
    if (changed)
      this->store_(i, profile);
  }
}

void Profiles::dump_config() {
  ESP_LOGCONFIG(TAG, "Profiles:");
  for (const auto &profile : this->profiles_) {
    if (profile.name[0] != '\0')
      ESP_LOGCONFIG(TAG, "  %s", profile.name);
  }
}

Profile Profiles::read_(unsigned slot) const {
  const InterruptLock lock;
  return this->profiles_[slot];
}

int Profiles::find_(const char *name) const {
  for (unsigned i = 0; i < MAX_PROFILES; i++) {
    const Profile profile = this->read_(i);
    if (profile.name[0] != '\0' && strcasecmp(profile.name, name) == 0)
      return i;
  }
  return -1;
}

int Profiles::free_slot_() const {
  for (unsigned i = 0; i < MAX_PROFILES; i++) {
    if (this->read_(i).name[0] == '\0')
      return i;
  }
  return -1;
}

void Profiles::store_(unsigned slot, const Profile &profile) {
  {
    const InterruptLock lock;
    this->profiles_[slot] = profile;
  }
  this->prefs_[slot].save(&profile);
}

const char *Profiles::effect_name_(uint32_t hash) const {
  const uint32_t index = this->effect_index_(hash);
  return index == 0 ? "None" : this->light_->get_effects()[index - 1]->get_name().c_str();
}

// Position in the light's effect list, from 1. 0 = fixed color or unknown effect.
uint32_t Profiles::effect_index_(uint32_t hash) const {
  uint32_t index = 0;
  for (auto *effect : this->light_->get_effects()) {
    index++;
    if (hash_of(effect->get_name().c_str()) == hash)
      return index;
  }
  return 0;
}

void Profiles::capture_(Profile &profile) const {
  const auto values = this->light_->remote_values;
  const uint32_t effect = this->light_->get_current_effect_index();
  profile.effect = effect == 0 ? 0 : hash_of(this->light_->get_effects()[effect - 1]->get_name().c_str());
  // The home page shows each channel times the color brightness.
  profile.color[0] = to_byte(values.get_red() * values.get_color_brightness());
  profile.color[1] = to_byte(values.get_green() * values.get_color_brightness());
  profile.color[2] = to_byte(values.get_blue() * values.get_color_brightness());
  profile.brightness = to_byte(values.get_brightness());
  unsigned count = 0;
  for (const auto &entry : this->settings_) {
    if (count < Profile::MAX_SETTINGS && entry.number->has_state())
      profile.settings[count++] = {entry.hash, entry.number->state};
  }
  while (count < Profile::MAX_SETTINGS)
    profile.settings[count++] = {0, 0.0f};
}

bool Profiles::matches_(const Profile &profile) const {
  if (!this->light_->remote_values.is_on())
    return false;
  Profile current{};
  this->capture_(current);
  if (this->effect_index_(profile.effect) != this->effect_index_(current.effect))
    return false;
  // Ambilight takes its colors and brightness from the source.
  if (profile.effect != hash_of("Ambilight")) {
    if (abs(profile.brightness - current.brightness) > 1)
      return false;
    for (unsigned i = 0; i < 3; i++) {
      if (abs(profile.color[i] - current.color[i]) > 1)
        return false;
    }
    return true;
  }
  for (const auto &wanted : profile.settings) {
    for (const auto &setting : current.settings) {
      if (wanted.key != 0 && setting.key == wanted.key && std::fabs(setting.value - wanted.value) > 0.004f)
        return false;
    }
  }
  return true;
}

// Among equal profiles, prefers the one that was applied last.
int Profiles::get_active() const {
  int active = -1;
  for (unsigned i = 0; i < MAX_PROFILES; i++) {
    if ((active < 0 || this->last_ == static_cast<int>(i)) && this->profiles_[i].name[0] != '\0' &&
        this->matches_(this->read_(i)))
      active = i;
  }
  return active;
}

void Profiles::apply_(unsigned slot, bool if_on) {
  const Profile profile = this->profiles_[slot];
  if (profile.name[0] == '\0' || (if_on && !this->light_->remote_values.is_on()))
    return;
  for (const auto &setting : profile.settings) {
    for (const auto &entry : this->settings_) {
      if (setting.key == entry.hash && entry.number->state != setting.value)
        entry.number->make_call().set_value(setting.value).perform();
    }
  }
  const bool ambilight = profile.effect == hash_of("Ambilight");
  const uint32_t effect = this->effect_index_(profile.effect);
  auto call = this->light_->turn_on();
  call.set_effect(effect);
  if (!ambilight) {
    call.set_rgb(profile.color[0] / 255.0f, profile.color[1] / 255.0f, profile.color[2] / 255.0f);
    // The light rescales the channels to full level: the level of the color is a separate value.
    call.set_color_brightness(std::max({profile.color[0], profile.color[1], profile.color[2]}) / 255.0f);
    call.set_brightness(std::max<uint8_t>(profile.brightness, 1) / 255.0f);
  }
  call.perform();
  this->last_ = slot;
  ESP_LOGI(TAG, "Profile '%s'", profile.name);
}

bool Profiles::canHandle(AsyncWebServerRequest *request) const {
  const auto &url = request->url();
  if (request->method() == HTTP_GET)
    return url == "/profiles.json" || (url == "/tv.json" && this->setting_("tv_gamma") != nullptr);
  return request->method() == HTTP_POST && (url == "/profiles/apply" || url == "/profiles/save" ||
                                            url == "/profiles/rename" || url == "/profiles/delete");
}

const number::Number *Profiles::setting_(const char *key) const {
  for (const auto &entry : this->settings_) {
    if (strcmp(entry.key, key) == 0)
      return entry.number;
  }
  return nullptr;
}

void Profiles::send_tv_(AsyncWebServerRequest *request) {
  const auto value = [this](const char *key, float fallback) {
    const auto *number = this->setting_(key);
    return number != nullptr && number->has_state() ? number->state : fallback;
  };
  const unsigned gamma = std::lround(value("tv_gamma", 0.5f) * 100.0f);
  char body[80], text[104];
  snprintf(body, sizeof(body), "\"gamma\":%u.%02u,\"lampi\":%s,\"polizia\":%s,\"intensita\":%u}", gamma / 100U,
           gamma % 100U, value("tv_flashes", 0.0f) > 0.5f ? "true" : "false",
           value("tv_police", 0.0f) > 0.5f ? "true" : "false",
           static_cast<unsigned>(std::lround(value("tv_intensity", 70.0f))));
  snprintf(text, sizeof(text), "{\"rev\":\"%08x\",%s", static_cast<unsigned>(hash_of(body)), body);
  request->send(200, "application/json", text);
}

void Profiles::send_list_(AsyncWebServerRequest *request) {
  AsyncResponseStream *stream = request->beginResponseStream("application/json");
  stream->addHeader("Cache-Control", "no-store");
  std::vector<Profile> list(MAX_PROFILES);  // Not on the small stack of the web server task.
  for (unsigned i = 0; i < MAX_PROFILES; i++)
    list[i] = this->read_(i);
  const int active_slot = this->get_active(), last_slot = this->last_;
  const char *active = active_slot < 0 ? "" : list[active_slot].name;
  const char *last = last_slot < 0 ? "" : list[last_slot].name;
  stream->printf("{\"max\":%u,\"active\":\"%s\",\"last\":\"%s\",\"profiles\":[", MAX_PROFILES, active, last);
  const char *separator = "";
  for (unsigned slot = 0; slot < MAX_PROFILES; slot++) {
    const Profile &profile = list[slot];
    if (profile.name[0] == '\0')
      continue;
    stream->printf("%s{\"slot\":%u,\"name\":\"%s\",\"effect\":\"%s\",\"color\":\"#%02x%02x%02x\",\"brightness\":%u,\"settings\":{",
                   separator, slot, profile.name, this->effect_name_(profile.effect), profile.color[0], profile.color[1],
                   profile.color[2], profile.brightness);
    separator = "";
    for (const auto &entry : this->settings_) {
      for (const auto &setting : profile.settings) {
        if (setting.key != entry.hash)
          continue;
        const unsigned hundredths = std::lround(std::max(setting.value, 0.0f) * 100.0f);
        stream->printf("%s\"%s\":%u.%02u", separator, entry.key, hundredths / 100U, hundredths % 100U);
        separator = ",";
      }
    }
    stream->print("}}");
    separator = ",";
  }
  stream->print("]}");
  request->send(stream);
}

void Profiles::handleRequest(AsyncWebServerRequest *request) {
  const auto &url = request->url();
  if (request->method() == HTTP_GET) {
    if (url == "/tv.json") {
      this->send_tv_(request);
    } else {
      this->send_list_(request);
    }
    return;
  }
  const auto name_arg = request->arg("n");
  const int slot = this->find_(name_arg.c_str());

  if (url == "/profiles/save") {
    if (!valid_name(name_arg.c_str())) {
      request->send(400, "text/plain", "Nome non valido");
      return;
    }
    if (!this->light_->remote_values.is_on()) {
      request->send(409, "text/plain", "Accendi la striscia prima di salvare");
      return;
    }
    if (slot < 0 && this->free_slot_() < 0) {
      request->send(409, "text/plain", "Massimo 8 profili: eliminane uno");
      return;
    }
    Profile named{};
    strncpy(named.name, name_arg.c_str(), sizeof(named.name) - 1);
    this->defer([this, named]() {
      Profile profile = named;
      int target = this->find_(profile.name);
      if (target >= 0) {
        memcpy(profile.name, this->profiles_[target].name, sizeof(profile.name));
      } else {
        target = this->free_slot_();
      }
      if (target < 0)
        return;
      this->capture_(profile);
      this->store_(target, profile);
      this->last_ = target;
      global_preferences->sync();
    });
  } else if (slot < 0) {
    request->send(404, "text/plain", "Profilo non trovato");
    return;
  } else if (url == "/profiles/apply") {
    const bool if_on = request->arg("if_on") == "1";
    this->defer([this, slot, if_on]() { this->apply_(slot, if_on); });
  } else if (url == "/profiles/rename") {
    const auto to = request->arg("to");
    if (!valid_name(to.c_str())) {
      request->send(400, "text/plain", "Nome non valido");
      return;
    }
    const int other = this->find_(to.c_str());
    if (other >= 0 && other != slot) {
      request->send(409, "text/plain", "Esiste già un profilo con questo nome");
      return;
    }
    Profile named{};
    strncpy(named.name, to.c_str(), sizeof(named.name) - 1);
    this->defer([this, slot, named]() {
      Profile profile = this->profiles_[slot];
      memcpy(profile.name, named.name, sizeof(profile.name));
      this->store_(slot, profile);
      global_preferences->sync();
    });
  } else {
    this->defer([this, slot]() {
      this->store_(slot, Profile{});
      if (this->last_ == slot)
        this->last_ = -1;
      global_preferences->sync();
    });
  }
  request->send(200, "text/plain", "ok");
}

}  // namespace esphome::hdmi_syncbox

#endif
