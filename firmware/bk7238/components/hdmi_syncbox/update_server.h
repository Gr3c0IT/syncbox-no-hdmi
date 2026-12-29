#pragma once

#include "esphome/core/defines.h"

#if defined(USE_BK72XX) && defined(HDMI_SYNCBOX_WEB_UPDATE)

#include <atomic>
#include <memory>
#include <string>

#include "esphome/components/ota/ota_backend_factory.h"
#include "esphome/components/web_server_base/web_server_base.h"

namespace esphome::hdmi_syncbox {

class SyncBox;

// Browser updates for both chips. Runs in the web server task.
//   GET  /aggiorna              page; it opens the zip and checks the images
//   GET  /update/info           versions, one-time code, state of the ESP32 update
//   POST /update/password       new=, auth= md5("code:password:password:new"), not needed the first time; X-Syncbox: 1
//   POST /update/bk7238         raw UF2; X-MD5, X-Auth = md5("code:password:bk7238:md5")
//   POST /update/esp32          size=, crc=, auth= md5("code:password:esp32:size:crc"); returns the session
//   POST /update/esp32/data     raw block of up to 4096 bytes; X-Session, X-Offset. 409 = send again later
// Updates are refused until a password is chosen; it travels only when it is set. The page itself is served without a password, like the rest of the interface.
class UpdateServer : public AsyncWebHandler {
 public:
  explicit UpdateServer(SyncBox *box);
  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override;
  bool isRequestHandlerTrivial() const override { return false; }

 protected:
  void send_info_(AsyncWebServerRequest *request);
  bool authorize_(const char *what, const char *auth);
  void new_code_();
  void set_password_(AsyncWebServerRequest *request);
  void start_esp_(AsyncWebServerRequest *request);
  void bk_body_(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
  void bk_fail_(const char *why);
  void esp_body_(AsyncWebServerRequest *request, const uint8_t *data, size_t len, size_t index, size_t total);

  SyncBox *box_;
  char code_[33]{}, boot_[9]{}, session_[33]{};
  uint32_t rejected_ms_{0};

  // Only compared, never dereferenced after the request ends.
  const AsyncWebServerRequest *bk_request_{nullptr}, *esp_request_{nullptr};
  std::unique_ptr<ota::ArduinoLibreTinyOTABackend> backend_;
  uint8_t head_[512];
  char md5_[33]{};
  const char *bk_error_{nullptr};
  bool bk_done_{false};
};

}  // namespace esphome::hdmi_syncbox

#endif
