#include "access_password.h"

#ifdef USE_BK72XX

#include <cstring>
#include <string>

#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"

extern "C" int BkRandomNumberRead(void *buffer, int length);  // Hardware generator, from the Beken SDK.

namespace esphome::syncbox_password {

static const char *const TAG = "syncbox_password";
static const uint32_t PASSWORD_PREF = 0x53425057;  // "SBPW"

struct StoredPassword {
  AccessPassword::Text text;
};

static Mutex *mutex{nullptr};  // Guards current. Created in begin(), once the system is running.
static StoredPassword current{};
static ESPHomeOTAComponent *ota_component{nullptr};
static ESPPreferenceObject pref;

static void apply() {
  // Without a password the other components would let anyone in: use one that nobody knows.
  char secret[sizeof(AccessPassword::Text)];
  const bool chosen = AccessPassword::copy(secret);
  if (!chosen) {
    uint8_t bytes[16];
    BkRandomNumberRead(bytes, sizeof(bytes));
    format_hex_to(secret, bytes, sizeof(bytes));
  }
  ota_component->set_auth_password(secret);
  auto ap = wifi::global_wifi_component->get_ap();
  ap.set_password(chosen ? static_cast<const char *>(secret) : "");
  wifi::global_wifi_component->set_ap(ap);
}

void AccessPassword::begin(ESPHomeOTAComponent *ota) {
  mutex = new Mutex();  // NOLINT(cppcoreguidelines-owning-memory)
  ota_component = ota;
  pref = global_preferences->make_preference<StoredPassword>(PASSWORD_PREF, true);
  StoredPassword stored{};
  if (pref.load(&stored)) {
    stored.text[MAX_LENGTH] = '\0';
    if (valid(stored.text))
      current = stored;
  }
  apply();
}

bool AccessPassword::valid(const char *text) {
  const size_t length = strlen(text);
  if (length < MIN_LENGTH || length > MAX_LENGTH)
    return false;
  for (const char *c = text; *c != '\0'; c++) {
    if (*c < 0x20 || *c > 0x7E)
      return false;
  }
  return true;
}

bool AccessPassword::copy(Text &out) {
  LockGuard lock(*mutex);
  memcpy(out, current.text, sizeof(out));
  return out[0] != '\0';
}

void AccessPassword::change(const char *text) {
  StoredPassword stored{};
  strncpy(stored.text, text, MAX_LENGTH);
  {
    LockGuard lock(*mutex);
    current = stored;
  }
  if (!pref.save(&stored) || !global_preferences->sync())
    ESP_LOGE(TAG, "Password not saved");
  apply();
  ESP_LOGI(TAG, "Password %s", stored.text[0] != '\0' ? "changed" : "deleted");
}

void AccessPassword::clear() { change(""); }

}  // namespace esphome::syncbox_password

#endif
