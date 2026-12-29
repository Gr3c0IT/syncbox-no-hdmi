#include "alexa_server.h"

#if defined(USE_BK72XX) && defined(HDMI_SYNCBOX_ALEXA)

#include <cmath>

#include "esphome/components/network/util.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::hdmi_syncbox {

static const char *const TAG = "hdmi_syncbox.alexa";
static constexpr size_t MAX_BODY = 512;
static constexpr uint32_t NAME_PREF = 0x5342414E;  // "SBAN"
static constexpr uint32_t HOLD_MS = 3000;  // Keep the commanded state while the strip catches up.

struct StoredName {
  char text[NAME_SIZE];
};

void AlexaServer::setup() {
  this->name_pref_ = global_preferences->make_preference<StoredName>(NAME_PREF, true);
  StoredName stored{};
  if (this->name_pref_.load(&stored)) {
    stored.text[NAME_SIZE - 1] = '\0';
    if (valid_name(stored.text))
      this->state_.name = stored.text;
  }
  this->state_.color = true;
  get_mac_address_raw(this->id_.mac);
  this->refresh_();
  web_server_base::global_web_server_base->add_handler(this);
}

void AlexaServer::dump_config() {
  ESP_LOGCONFIG(TAG, "Alexa: \"%s\"", this->state_.name.c_str());
}

// ---- Discovery (main loop) ----

void AlexaServer::open_socket_() {
  auto sock = socket::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (!sock)
    return;
  int enable = 1;
  sock->setsockopt(SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
  struct sockaddr_storage address {};
  auto *addr = reinterpret_cast<struct sockaddr *>(&address);
  const auto len = socket::set_sockaddr(addr, sizeof(address), "0.0.0.0", 1900);
  struct ip_mreq group {};
  group.imr_multiaddr.s_addr = inet_addr("239.255.255.250");
  group.imr_interface.s_addr = inet_addr(this->id_.ip);
  if (len == 0 || sock->setblocking(false) < 0 || sock->bind(addr, len) < 0 ||
      sock->setsockopt(IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof(group)) < 0) {
    ESP_LOGW(TAG, "Cannot listen for Alexa discovery; will retry");
    return;
  }
  this->socket_ = std::move(sock);
  ESP_LOGI(TAG, "Ready for Alexa discovery at %s", this->id_.ip);
}

void AlexaServer::poll_socket_() {
  char request[513], reply[512];
  // Few packets per pass: other UPnP devices also talk here, and the strip must not wait.
  for (unsigned i = 0; i < 3; i++) {
    struct sockaddr_storage from {};
    socklen_t from_len = sizeof(from);
    const auto size =
        this->socket_->recvfrom(request, sizeof(request) - 1, reinterpret_cast<struct sockaddr *>(&from), &from_len);
    if (size <= 0)
      return;
    request[size] = '\0';
    const size_t length = hue_ssdp_reply(request, this->id_, reply, sizeof(reply));
    if (length != 0) {
      this->socket_->sendto(reply, length, 0, reinterpret_cast<struct sockaddr *>(&from), from_len);
      ESP_LOGD(TAG, "Answered a discovery request");
    }
  }
}

void AlexaServer::loop() {
  const uint32_t now = millis();
  if (now - this->last_network_ms_ >= 2000) {
    this->last_network_ms_ = now;
    char ip[sizeof(this->id_.ip)] = "";
    if (network::is_connected()) {
      for (const auto &address : network::get_ip_addresses()) {
        if (address.is_set() && address.is_ip4()) {
          char text[network::IP_ADDRESS_BUFFER_SIZE];
          address.str_to(text);
          strncpy(ip, text, sizeof(ip) - 1);
          break;
        }
      }
    }
    // The group membership ends with the connection, so join again after every change.
    if (strcmp(ip, this->id_.ip) != 0) {
      this->socket_.reset();
      LockGuard lock(this->mutex_);
      memcpy(this->id_.ip, ip, sizeof(ip));
    }
    if (ip[0] != '\0' && !this->socket_)
      this->open_socket_();
  }
  if (this->socket_ && now - this->last_poll_ms_ >= 20) {
    this->last_poll_ms_ = now;
    this->poll_socket_();
  }
  if (now - this->last_refresh_ms_ >= 500) {
    this->last_refresh_ms_ = now;
    this->refresh_();
  }
}

// Copies the real state for the web server task.
void AlexaServer::refresh_() {
  const auto &values = this->light_->remote_values;
  const bool on = this->lamp_->appears_on(), ambilight = this->is_ambilight_();
  const float level = ambilight && this->ambilight_brightness_ != nullptr && this->ambilight_brightness_->has_state()
                          ? this->ambilight_brightness_->state / 100.0f
                          : values.get_brightness();
  const int bri = std::clamp<int>(std::lround(level * 254.0f), 1, 254);

  LockGuard lock(this->mutex_);
  if (this->commanded_ms_ != 0) {
    if (millis() - this->commanded_ms_ < HOLD_MS)
      return;
    this->commanded_ms_ = 0;
  }
  this->state_.on = on;
  // The Ambilight brightness moves by 1%: keep the requested value if it is the closest match.
  if (std::abs(int(this->state_.bri) - bri) > 2)
    this->state_.bri = bri;
}

// ---- Commands ----

void AlexaServer::set_brightness_(uint8_t bri) {
  const float level = bri / 254.0f;
  if (this->is_ambilight_() && this->ambilight_brightness_ != nullptr) {
    const auto &traits = this->ambilight_brightness_->traits;
    const float step = std::max(traits.get_step(), 1.0f);
    const float percent = std::round(level * 100.0f / step) * step;
    this->ambilight_brightness_->make_call()
        .set_value(clamp(percent, traits.get_min_value(), traits.get_max_value()))
        .perform();
  } else {
    this->light_->make_call().set_brightness(level).perform();
  }
}

// Main loop only.
void AlexaServer::execute_(const HueCommand &cmd) {
  const bool was_on = this->light_->remote_values.is_on();
  const uint32_t now = millis();
  if (cmd.has_on && !cmd.on) {
    if (was_on)
      this->light_->turn_off().perform();
    return;
  }
  if (cmd.has_color) {
    float r, g, b;
    hue_to_rgb(cmd, r, g, b);
    auto call = this->light_->turn_on();
    call.set_rgb(r, g, b).set_color_brightness(1.0f);
    if (cmd.has_bri)
      call.set_brightness(cmd.bri / 254.0f);
    this->lamp_->set_color(call);
    return;
  }
  if (cmd.has_on && !cmd.has_bri) {
    this->lamp_->turn_on(now);
    return;
  }
  if (cmd.has_bri && this->lamp_->lights_instead(now)) {
    this->lamp_->light_up(cmd.bri / 254.0f);
    return;
  }
  if (!was_on)
    this->lamp_->resume(now);
  if (cmd.has_bri) {
    // After switching on, the previous effect resumes a moment later; it decides which brightness to change.
    const uint8_t bri = cmd.bri;
    this->set_timeout("bri", was_on ? 0 : 100, [this, bri]() { this->set_brightness_(bri); });
  }
}

// ---- Web server task ----

bool AlexaServer::canHandle(AsyncWebServerRequest *request) const {
  uint32_t number;
  if (request->url() == (request->method() == HTTP_GET ? "/alexa.json" : "/alexa/name"))
    return true;
  return hue_route(request->url().c_str(), number) != HueRoute::NONE;
}

// Only for bodies labeled as JSON. The server frees _tempObject.
void AlexaServer::handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
  if (total > MAX_BODY || index + len > total)
    return;
  if (index == 0 && request->_tempObject == nullptr)
    request->_tempObject = calloc(total + 1, 1);
  if (request->_tempObject != nullptr)
    memcpy(static_cast<char *>(request->_tempObject) + index, data, len);
}

//   GET  /alexa.json   {"name"}
//   POST /alexa/name   n=
void AlexaServer::rename_(AsyncWebServerRequest *request) {
  if (request->method() == HTTP_GET) {
    std::string name;
    {
      LockGuard lock(this->mutex_);
      name = this->state_.name;
    }
    request->send(200, "application/json", ("{\"name\":\"" + name + "\"}").c_str());
    return;
  }
  const std::string name = request->arg("n").c_str();
  if (!valid_name(name.c_str())) {
    request->send(400, "text/plain", "Nome non valido");
    return;
  }
  this->defer([this, name]() {
    StoredName stored{};
    strncpy(stored.text, name.c_str(), NAME_SIZE - 1);
    {
      LockGuard lock(this->mutex_);
      this->state_.name = name;
    }
    this->name_pref_.save(&stored);
    global_preferences->sync();
  });
  request->send(200, "text/plain", "ok");
}

void AlexaServer::handleRequest(AsyncWebServerRequest *request) {
  if (request->url() == "/alexa.json" || request->url() == "/alexa/name") {
    this->rename_(request);
    return;
  }
  uint32_t number = 0;
  const HueRoute route = hue_route(request->url().c_str(), number);
  if (route == HueRoute::REGISTER) {
    request->send(200, "application/json", HUE_REGISTERED);
    return;
  }
  // Work on a copy: sending can take longer than the main loop may wait.
  HueLight light;
  HueIdentity id;
  {
    LockGuard lock(this->mutex_);
    light = this->state_;
    id = this->id_;
  }
  AsyncResponseStream *stream =
      request->beginResponseStream(route == HueRoute::DESCRIPTION ? "text/xml" : "application/json");
  const bool known = id.slot(number) == 0;

  if (route == HueRoute::DESCRIPTION) {
    hue_write_description(*stream, id);
  } else if (route == HueRoute::LIGHTS) {
    hue_write_lights(*stream, id, &light, 1);
  } else if (route == HueRoute::LIGHT && known) {
    hue_write_light(*stream, id, light, 0);
  } else if (route == HueRoute::STATE && known) {
    std::string body;
    if (request->hasParam("body", true))
      body = request->getParam("body", true)->value().c_str();
    else if (request->_tempObject != nullptr)
      body = static_cast<const char *>(request->_tempObject);
    HueCommand cmd;
    if (request->method() == HTTP_PUT && hue_parse(body.c_str(), cmd)) {
      {
        LockGuard lock(this->mutex_);
        hue_apply(this->state_, cmd);
        this->commanded_ms_ = std::max<uint32_t>(millis(), 1);
      }
      this->defer([this, cmd]() { this->execute_(cmd); });
      hue_write_result(*stream, number, cmd);
    } else {
      stream->print("[]");
    }
  } else if (route == HueRoute::LIGHT || route == HueRoute::STATE) {
    stream->printf("[{\"error\":{\"type\":3,\"address\":\"/lights/%u\",\"description\":\"not available\"}}]",
                   (unsigned) number);
  } else {
    stream->print("{}");
  }
  request->send(stream);
}

}  // namespace esphome::hdmi_syncbox

#endif
