#include "map_server.h"

#ifdef USE_BK72XX

#include <cmath>
#include <cstring>

#include "hdmi_syncbox.h"
#include "home_page.h"
#include "map_page.h"
#ifdef USE_CAPTIVE_PORTAL
#include "esphome/components/captive_portal/captive_portal.h"
#endif

namespace esphome::hdmi_syncbox {

// The home page replaces ESPHome's own, still at /?originale. The Wi-Fi setup network keeps its page at every address.
static bool is_home(AsyncWebServerRequest *request) {
  if (request->url() != "/" || request->hasParam("originale"))
    return false;
#ifdef USE_CAPTIVE_PORTAL
  if (captive_portal::global_captive_portal != nullptr && captive_portal::global_captive_portal->is_active())
    return false;
#endif
  return true;
}

static void send_page(AsyncWebServerRequest *request, const uint8_t *page, size_t length) {
  AsyncWebServerResponse *response = request->beginResponse(200, "text/html", page, length);
  response->addHeader("Content-Encoding", "gzip");
  response->addHeader("Cache-Control", "no-cache");
  request->send(response);
}

bool MapServer::canHandle(AsyncWebServerRequest *request) const {
  const auto &url = request->url();
  if (request->method() == HTTP_GET)
    return is_home(request) || url == "/mappa" || url == "/map.json" || url == "/map/rev";
  if (request->method() == HTTP_POST)
    return url == "/map" || url == "/map/default" || url == "/map/test";
  return false;
}

void MapServer::send_map_(AsyncWebServerRequest *request) {
  bool is_default;
  const ZoneMap map = this->box_->get_zone_map(is_default);
  AsyncResponseStream *stream = request->beginResponseStream("application/json");
  stream->addHeader("Cache-Control", "no-store");
  stream->printf("{\"rev\":\"%08x\",\"zones\":%u,\"default\":%s,\"points\":[", (unsigned) map.revision(), map.zones,
                 is_default ? "true" : "false");
  // Integers only: four decimals are enough and need no float formatting.
  for (unsigned i = 0; i < map.zones; i++) {
    float x, y;
    map.point(i, x, y);
    const unsigned xi = std::lround(x * 10000.0f), yi = std::lround(y * 10000.0f);
    stream->printf("%s[%u.%04u,%u.%04u]", i ? "," : "", xi / 10000U, xi % 10000U, yi / 10000U, yi % 10000U);
  }
  stream->print("],\"anchors\":[");
  for (unsigned i = 0; i < map.count; i++) {
    const long pos = std::lround(map.anchors[i].pos * 10000.0f);
    const unsigned mag = pos < 0 ? -pos : pos;
    stream->printf("%s[%u,%s%u.%04u]", i ? "," : "", map.anchors[i].zone, pos < 0 ? "-" : "", mag / 10000U,
                   mag % 10000U);
  }
  stream->print("]}");
  request->send(stream);
}

static int hex_digit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  c |= 0x20;
  return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

void MapServer::handleRequest(AsyncWebServerRequest *request) {
  const auto &url = request->url();
  if (request->method() == HTTP_GET) {
    if (url == "/mappa") {
      send_page(request, MAP_PAGE_GZ, sizeof(MAP_PAGE_GZ));
    } else if (url == "/") {
      send_page(request, HOME_PAGE_GZ, sizeof(HOME_PAGE_GZ));
    } else if (url == "/map/rev") {
      bool is_default;
      char rev[9];
      snprintf(rev, sizeof(rev), "%08x", (unsigned) this->box_->get_zone_map(is_default).revision());
      request->send(200, "text/plain", rev);
    } else {
      this->send_map_(request);
    }
    return;
  }

  SyncBox *box = this->box_;
  if (url == "/map") {
    ZoneMap map;
    if (!ZoneMap::parse(request->arg("a").c_str(), box->total_segments(), map)) {
      request->send(400, "text/plain", "Mappa non valida");
      return;
    }
    box->defer([box, map]() { box->save_zone_map(map); });
  } else if (url == "/map/default") {
    box->defer([box]() { box->reset_zone_map(); });
  } else {
    const auto &hex = request->arg("c");
    const size_t length = hex.length();
    if (length != 0 && length != box->total_segments() * 6U) {
      request->send(400, "text/plain", "Numero di zone errato");
      return;
    }
    std::vector<uint8_t> colors(length / 2U);
    for (size_t i = 0; i < colors.size(); i++) {
      const int high = hex_digit(hex[i * 2]), low = hex_digit(hex[i * 2 + 1]);
      if (high < 0 || low < 0) {
        request->send(400, "text/plain", "Colore non valido");
        return;
      }
      colors[i] = high * 16 + low;
    }
    box->defer([box, colors]() { box->set_test_colors(colors); });
  }
  request->send(200, "text/plain", "ok");
}

}  // namespace esphome::hdmi_syncbox

#endif  // USE_BK72XX
