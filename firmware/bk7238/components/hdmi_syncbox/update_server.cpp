#include "update_server.h"

#if defined(USE_BK72XX) && defined(HDMI_SYNCBOX_WEB_UPDATE)

#include <algorithm>
#include <cinttypes>
#include <cstring>

#include "esphome/components/md5/md5.h"
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "hdmi_syncbox.h"
#include "update_page.h"

extern "C" int BkRandomNumberRead(void *buffer, int length);  // Hardware generator, from the Beken SDK.

namespace esphome::hdmi_syncbox {

static const char *const TAG = "hdmi_syncbox.update";
static const uint32_t MAX_BK_IMAGE = 4 * 1024 * 1024;
static const uint32_t MAX_ESP_IMAGE = 2 * 1024 * 1024;

static uint32_t word_at(const uint8_t *data, size_t index) {
  uint32_t value;
  memcpy(&value, data + index * 4, sizeof(value));
  return value;
}

// First UF2 block: right chip, right module, whole file.
static bool valid_uf2_head(const uint8_t *head, size_t total) {
  static const char BOARD[] = "generic-bk7238-tuya";
  return word_at(head, 0) == 0x0A324655 && word_at(head, 1) == 0x9E5D5157 && word_at(head, 127) == 0x0AB16F30 &&
         word_at(head, 6) * 512U == total && word_at(head, 7) == 0x159AC324 &&
         std::search(head, head + 512, BOARD, BOARD + sizeof(BOARD) - 1) != head + 512;
}

// First bytes of an ESP32 application image named syncbox_esp32.
static bool valid_esp32_head(const uint8_t *head, size_t length) {
  static const char NAME[] = "syncbox_esp32";
  return length >= 112 && head[0] == 0xE9 && head[12] == 0 && head[13] == 0 && word_at(head, 8) == 0xABCD5432 &&
         memcmp(head + 80, NAME, sizeof(NAME)) == 0;
}

template<size_t N> static void random_hex(char (&out)[N]) {
  // Not random_bytes(): on this chip it is rand() with a fixed seed, so every start would repeat the same codes.
  uint8_t bytes[(N - 1) / 2];
  BkRandomNumberRead(bytes, sizeof(bytes));
  format_hex_to(out, bytes, sizeof(bytes));
}

UpdateServer::UpdateServer(SyncBox *box) : box_(box) {
  random_hex(this->boot_);
  this->new_code_();
}

void UpdateServer::new_code_() { random_hex(this->code_); }

bool UpdateServer::canHandle(AsyncWebServerRequest *request) const {
  const auto &url = request->url();
  if (request->method() == HTTP_GET)
    return url == "/aggiorna" || url == "/update/info";
  if (request->method() == HTTP_POST)
    return url == "/update/bk7238" || url == "/update/esp32" || url == "/update/esp32/data" ||
           url == "/update/password";
  return false;
}

// Each code is good for one attempt, one attempt per second.
bool UpdateServer::authorize_(const char *what, const char *auth) {
  const uint32_t now = millis();
  if (this->rejected_ms_ != 0 && now - this->rejected_ms_ < 1000)
    return false;
  AccessPassword::Text password;
  if (!AccessPassword::copy(password))
    return false;
  char expected[33];
  md5::MD5Digest md5{};
  md5.init();
  for (const char *part : {(const char *) this->code_, ":", (const char *) password, ":", what})
    md5.add((const uint8_t *) part, strlen(part));
  md5.calculate();
  md5.get_hex(expected);
  this->new_code_();
  uint8_t diff = strlen(auth) != 32;
  for (size_t i = 0; diff == 0 && i < 32; i++)
    diff |= expected[i] ^ auth[i];
  if (diff == 0)
    return true;
  this->rejected_ms_ = now | 1U;
  ESP_LOGW(TAG, "Update refused: wrong password");
  return false;
}

void UpdateServer::send_info_(AsyncWebServerRequest *request) {
  const EspUpdate &esp = this->box_->esp_update_;
  char text[420];
  AccessPassword::Text password;
  const unsigned version = this->box_->esp_version();
  snprintf(text, sizeof(text),
           "{\"boot\":\"%s\",\"code\":\"%s\",\"bk7238\":\"%s\",\"esp32\":\"%u.%u\",\"busy\":%s,\"password\":%s,"
           "\"state\":\"%s\",\"next\":%" PRIu32 ",\"error\":\"%s\"}",
           this->boot_, this->code_, ESPHOME_PROJECT_VERSION, version / 10, version % 10,
           this->backend_ || esp.active() ? "true" : "false",
           AccessPassword::copy(password) ? "true" : "false", esp.state_name(), esp.next_offset(),
           esp.state() == EspUpdate::FAILED ? esp.error() : "");
  AsyncWebServerResponse *response = request->beginResponse(200, "application/json", text);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void UpdateServer::handleRequest(AsyncWebServerRequest *request) {
  const auto &url = request->url();
  if (url == "/aggiorna") {
    AsyncWebServerResponse *response = request->beginResponse(200, "text/html", UPDATE_PAGE_GZ, sizeof(UPDATE_PAGE_GZ));
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "no-cache");
    request->send(response);
  } else if (url == "/update/info") {
    this->send_info_(request);
  } else if (url == "/update/password") {
    this->set_password_(request);
  } else if (url == "/update/esp32") {
    this->start_esp_(request);
  } else if (url == "/update/esp32/data") {
    const bool taken = request == this->esp_request_;
    this->esp_request_ = nullptr;
    char next[12];
    snprintf(next, sizeof(next), "%" PRIu32, this->box_->esp_update_.next_offset());
    request->send(taken ? 200 : 409, "text/plain", next);
  } else {
    const bool done = request == this->bk_request_ && this->bk_done_;
    const char *error = this->bk_error_ != nullptr ? this->bk_error_ : "Invio non valido";
    AsyncWebServerResponse *response = request->beginResponse(done ? 200 : 400, "text/plain", done ? "ok" : error);
    response->addHeader("Connection", "close");
    request->send(response);
    if (done)
      this->box_->restart_after_update();
  }
}

void UpdateServer::handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
  if (request->url() == "/update/bk7238") {
    this->bk_body_(request, data, len, index, total);
  } else if (request->url() == "/update/esp32/data") {
    this->esp_body_(request, data, len, index, total);
  }
}

void UpdateServer::bk_fail_(const char *why) {
  ESP_LOGE(TAG, "BK7238 update: %s", why);
  this->bk_error_ = why;
  if (this->backend_) {
    // Also erases the header of a partial download: the bootloader finds nothing to install.
    this->backend_->abort();
    this->backend_.reset();
    this->box_->pause_for_update(false);
  }
}

void UpdateServer::bk_body_(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
  if (index == 0) {
    if (this->backend_ || this->bk_done_)
      return;  // The other upload goes on; this request ends with an error.
    this->bk_request_ = request;
    this->bk_error_ = nullptr;
    const std::string md5 = request->header("X-MD5").c_str();
    if (total < sizeof(this->head_) || total > MAX_BK_IMAGE || md5.size() != 32) {
      this->bk_error_ = "File non valido";
    } else if (this->box_->esp_update_.active()) {
      this->bk_error_ = "Aggiornamento dell'ESP32 in corso";
    } else if (!this->authorize_(("bk7238:" + md5).c_str(), request->header("X-Auth").c_str())) {
      this->bk_error_ = "Password errata";
    }
    memcpy(this->md5_, md5.c_str(), std::min(md5.size() + 1, sizeof(this->md5_)));
  }
  if (request != this->bk_request_ || this->bk_error_ != nullptr || this->bk_done_)
    return;

  // The first block is checked before anything is erased.
  if (index < sizeof(this->head_)) {
    const size_t n = std::min(len, sizeof(this->head_) - index);
    memcpy(this->head_ + index, data, n);
    if (index + n < sizeof(this->head_))
      return;
    if (!valid_uf2_head(this->head_, total)) {
      this->bk_fail_("Il file non e' per il modulo BK7238 di questa box");
      return;
    }
    this->backend_ = ota::make_ota_backend();
    if (!this->backend_ || this->backend_->begin(total) != ota::OTA_RESPONSE_OK) {
      this->backend_.reset();
      this->bk_fail_("La box non puo' iniziare l'aggiornamento: riavviala e riprova");
      return;
    }
    ESP_LOGI(TAG, "BK7238 update: %zu bytes", total);
    this->backend_->set_update_md5(this->md5_);
    this->box_->pause_for_update(true);
    request->onDisconnect([this, request]() {
      if (request == this->bk_request_ && this->backend_)
        this->bk_fail_("Invio interrotto");
    });
    if (this->backend_->write(this->head_, sizeof(this->head_)) != ota::OTA_RESPONSE_OK) {
      this->bk_fail_("Errore di scrittura nella flash");
      return;
    }
    data += n;
    len -= n;
    index += n;
  }
  if (len != 0 && this->backend_->write(data, len) != ota::OTA_RESPONSE_OK) {
    this->bk_fail_("Errore di scrittura nella flash");
    return;
  }
  if (index + len < total)
    return;
  if (this->backend_->end() != ota::OTA_RESPONSE_OK) {
    this->bk_fail_("Controllo finale non superato: la versione attuale resta al suo posto");
    return;
  }
  ESP_LOGI(TAG, "BK7238 update received");
  this->backend_.reset();
  this->bk_done_ = true;
}

void UpdateServer::set_password_(AsyncWebServerRequest *request) {
  const std::string text = request->arg("new").c_str(), auth = request->arg("auth").c_str();
  AccessPassword::Text old;
  if (!request->hasHeader("X-Syncbox")) {
    // Pages of other sites cannot send this header, so they cannot choose the first password.
    request->send(400, "text/plain", "Invio non valido");
  } else if (!AccessPassword::valid(text.c_str())) {
    request->send(400, "text/plain", "La password deve avere da 8 a 63 caratteri, senza lettere accentate");
  } else if (this->backend_ || this->bk_done_ || this->box_->esp_update_.active()) {
    request->send(400, "text/plain", "Un altro aggiornamento e' in corso");
  } else if (AccessPassword::copy(old) && !this->authorize_(("password:" + text).c_str(), auth.c_str())) {
    request->send(403, "text/plain", "Password errata");
  } else {
    this->box_->defer([text]() { AccessPassword::change(text.c_str()); });
    request->send(200, "text/plain", "ok");
  }
}

void UpdateServer::start_esp_(AsyncWebServerRequest *request) {
  const std::string size = request->arg("size").c_str(), crc = request->arg("crc").c_str(),
                    auth = request->arg("auth").c_str();
  const uint32_t length = strtoul(size.c_str(), nullptr, 10);
  if (length < 1024 || length > MAX_ESP_IMAGE || crc.size() != 8) {
    request->send(400, "text/plain", "File non valido");
  } else if (this->backend_ || this->bk_done_ || this->box_->esp_update_.active()) {
    request->send(400, "text/plain", "Un altro aggiornamento e' in corso");
  } else if (!this->authorize_(("esp32:" + size + ":" + crc).c_str(), auth.c_str())) {
    request->send(403, "text/plain", "Password errata");
  } else if (const char *error = this->box_->request_esp_update(length, strtoul(crc.c_str(), nullptr, 16))) {
    request->send(400, "text/plain", error);
  } else {
    random_hex(this->session_);
    request->send(200, "text/plain", this->session_);
  }
}

void UpdateServer::esp_body_(AsyncWebServerRequest *request, const uint8_t *data, size_t len, size_t index,
                             size_t total) {
  EspUpdate &esp = this->box_->esp_update_;
  if (index == 0) {
    this->esp_request_ = nullptr;
    const uint32_t offset = strtoul(request->header("X-Offset").c_str(), nullptr, 10);
    if (this->session_[0] == '\0' || request->header("X-Session") != this->session_ || !esp.accept(offset, total))
      return;
    this->esp_request_ = request;
  }
  if (request != this->esp_request_ || !esp.active())
    return;
  memcpy(esp.block() + index, data, len);
  if (index + len < total)
    return;
  if (esp.next_offset() == 0 && !valid_esp32_head(esp.block(), total)) {
    this->esp_request_ = nullptr;
    this->box_->cancel_esp_update("Il file non e' per l'ESP32 di questa box");
    return;
  }
  esp.commit(total);
}

}  // namespace esphome::hdmi_syncbox

#endif
