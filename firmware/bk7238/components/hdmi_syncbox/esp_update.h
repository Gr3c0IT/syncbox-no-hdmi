#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace esphome::hdmi_syncbox {

// Updates the ESP32 through its console tunnel, as esp32_upload.py does: "upload <size> <crc>", READY, the raw image,
// OK, restart on trial, confirmation. No ESPHome dependencies, so it can be tested on a PC.
//
// The web task fills one block at a time (accept/commit); run() is called from the main loop and does the rest.
class EspUpdate {
 public:
  static constexpr uint32_t BLOCK = 4096;
  enum State : uint8_t { IDLE, LINK, COMMAND, READY, DATA, VERIFY, CONFIRM, DONE, FAILED };

  bool active() const { return this->state_ > IDLE && this->state_ < DONE; }
  State state() const { return this->state_; }
  const char *error() const { return this->error_; }
  uint32_t next_offset() const { return this->received_; }
  const char *state_name() const {
    static const char *const NAMES[] = {"idle", "link", "link", "erase", "data", "verify", "restart", "done", "failed"};
    return NAMES[this->state_];
  }

  // The buffer holds BLOCK bytes and must stay valid. Call only when no update is active.
  void begin(uint32_t size, uint32_t crc, uint8_t *buffer, uint32_t now) {
    this->size_ = size;
    this->crc_ = crc;
    this->block_ = buffer;
    this->received_ = 0;
    this->block_len_ = this->block_sent_ = 0;
    this->line_len_ = 0;
    this->escape_ = false;
    this->target_ = 0;
    this->error_[0] = '\0';
    this->last_data_ms_ = now;
    this->enter_(LINK, now);
  }

  void fail(const char *why) {
    snprintf(this->error_, sizeof(this->error_), "%s", why);
    for (char *c = this->error_; *c != '\0'; c++) {
      if ((uint8_t) *c < 0x20 || *c == '"' || *c == '\\')
        *c = ' ';  // Shown to the browser as JSON.
    }
    this->state_ = FAILED;
  }

  // Web task: true when a block that starts at this offset can be copied to block().
  bool accept(uint32_t offset, uint32_t length) const {
    return this->active() && this->state_ < VERIFY && this->block_len_ == 0 && offset == this->received_ &&
           length != 0 && length <= BLOCK && length <= this->size_ - offset;
  }
  uint8_t *block() { return this->block_; }
  void commit(uint32_t length) {
    this->received_ = this->received_ + length;
    this->block_len_ = length;  // Last: hands the block to the main loop.
  }

  // up: ESP32 console output. dn: bytes for the ESP32. resetting: the tunnel is not aligned yet.
  template<typename Ring> void run(Ring &up, Ring &dn, bool resetting, uint32_t now) {
    if (!this->active())
      return;
    const uint32_t elapsed = now - this->entered_ms_;
    if (resetting) {
      if (this->state_ == LINK) {
        if (elapsed > 5000)
          this->fail("L'ESP32 non risponde");
      } else if (this->state_ != CONFIRM) {
        this->fail("L'ESP32 si e' riavviato durante l'invio");
      } else if (elapsed > CONFIRM_MS) {
        this->fail("L'ESP32 non e' tornato dopo il riavvio");
      }
      return;
    }
    uint8_t c;
    while (this->active() && up.read(&c, 1) == 1)
      this->read_(c, now);

    switch (this->state_) {
      case LINK:
        dn.write((const uint8_t *) "\r", 1);
        this->enter_(COMMAND, now);
        break;
      case COMMAND:
        if (elapsed >= 300) {
          char cmd[40];
          // CR only: an LF would end up in the image.
          const int n = snprintf(cmd, sizeof(cmd), "upload %u %08x\r", (unsigned) this->size_, (unsigned) this->crc_);
          dn.write((const uint8_t *) cmd, n);
          this->line_len_ = 0;
          this->enter_(READY, now);
        }
        break;
      case READY:
        if (elapsed > 15000)
          this->fail("L'ESP32 non accetta l'aggiornamento");
        break;
      case DATA: {
        const uint32_t length = this->block_len_;
        const uint32_t n = std::min(length - this->block_sent_, dn.space());
        if (n != 0) {
          dn.write(this->block_ + this->block_sent_, n);
          this->block_sent_ += n;
          this->last_data_ms_ = now;
          if (this->block_sent_ == length) {
            const bool last = this->received_ == this->size_;
            this->block_sent_ = 0;
            this->block_len_ = 0;
            if (last)
              this->enter_(VERIFY, now);
          }
        } else if (now - this->last_data_ms_ > 10000) {
          this->fail("Invio interrotto");
        }
        break;
      }
      case VERIFY:
        if (elapsed > 60000)
          this->fail("Nessuna conferma dall'ESP32 a fine invio");
        break;
      case CONFIRM:
        if (elapsed > CONFIRM_MS) {
          this->fail("Nuova versione non confermata: l'ESP32 torna da solo alla precedente");
        } else if (now - this->asked_ms_ >= 3000 && dn.space() >= 4) {
          this->asked_ms_ = now;
          dn.write((const uint8_t *) "ver\r", 4);
        }
        break;
      default:
        break;
    }
  }

 protected:
  // The ESP32 goes back to the previous image 120 s after a start without confirmation.
  static constexpr uint32_t CONFIRM_MS = 130000;

  void enter_(State state, uint32_t now) {
    this->entered_ms_ = now;
    this->asked_ms_ = this->last_data_ms_ = now;
    this->state_ = state;
  }

  void read_(uint8_t c, uint32_t now) {
    if (c == 0x1B) {  // Terminal colors
      this->escape_ = true;
    } else if (this->escape_) {
      this->escape_ = !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'));
    } else if (c == '\r' || c == '\n') {
      this->line_[this->line_len_] = '\0';
      if (this->line_len_ != 0)
        this->parse_(now);
      this->line_len_ = 0;
    } else if (this->line_len_ < sizeof(this->line_) - 1) {
      this->line_[this->line_len_++] = (char) c;
    }
  }

  void parse_(uint32_t now) {
    const State state = this->state_;
    if (state >= READY && state <= VERIFY && strncmp(this->line_, "ERR", 3) == 0) {
      char text[sizeof(this->error_)];
      snprintf(text, sizeof(text), "ESP32: %.70s", this->line_);
      this->fail(text);
    } else if (state == READY && strncmp(this->line_, "READY", 5) == 0) {
      this->enter_(DATA, now);
    } else if (state == VERIFY && strncmp(this->line_, "OK ota_", 7) == 0) {
      this->target_ = this->line_[7];
      this->enter_(CONFIRM, now);
    } else if (state == CONFIRM) {
      // "syncbox ESP32 v14.7, partycja ota_1, proba 0; ..."
      const char *part = strstr(this->line_, "partycja ota_"), *trial = strstr(this->line_, "proba ");
      // The old image still answers for a moment before the restart.
      if (part == nullptr || trial == nullptr || now - this->entered_ms_ < 2500)
        return;
      if (part[13] != this->target_) {
        this->fail("La nuova versione non parte: l'ESP32 usa ancora la precedente");
      } else if (trial[6] == '0') {
        this->state_ = DONE;
      }
    }
  }

  std::atomic<State> state_{IDLE};
  std::atomic<uint32_t> received_{0}, block_len_{0};
  uint8_t *block_{nullptr};
  uint32_t size_{0}, crc_{0}, block_sent_{0};
  uint32_t entered_ms_{0}, asked_ms_{0}, last_data_ms_{0};
  char line_[160];
  size_t line_len_{0};
  bool escape_{false};
  char target_{0};
  char error_[80]{};
};

}  // namespace esphome::hdmi_syncbox
