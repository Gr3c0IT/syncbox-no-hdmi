#pragma once

#include "esphome/core/defines.h"

#ifdef USE_BK72XX

#include <cstddef>

#include "esphome/components/esphome/ota/ota_esphome.h"

namespace esphome::syncbox_password {

// One password for updates (browser, esphome upload, ESP32 console) and for the fallback Wi-Fi network of the box.
// The firmware contains none: the owner chooses it on /aggiorna and it stays in flash. Until then every kind of
// update is refused and the fallback network is open. Holding the button on the box deletes it.
class AccessPassword {
 public:
  static constexpr size_t MIN_LENGTH = 8, MAX_LENGTH = 63;  // As for WPA2.
  using Text = char[MAX_LENGTH + 1];

  // Called before the safe mode check, so that safe mode is protected too.
  static void begin(ESPHomeOTAComponent *ota);
  static bool valid(const char *text);  // Printable ASCII only.
  static bool copy(Text &out);          // False if there is none yet. Safe from any task.
  // Main loop only.
  static void change(const char *text);
  static void clear();
};

}  // namespace esphome::syncbox_password

#endif
