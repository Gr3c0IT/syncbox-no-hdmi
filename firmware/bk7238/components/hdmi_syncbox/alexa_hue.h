#pragma once

// Subset of the Philips Hue bridge (v1) protocol that Amazon Echo devices speak on the local network.
// Message texts follow Espalexa by Christian Schwinne (MIT), used by WLED.
// No ESPHome dependency: also built on the PC for testing.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace esphome::hdmi_syncbox {

enum class HueMode : uint8_t { HS, XY, CT };

struct HueLight {
  std::string name;  // Empty = free slot, not shown to Alexa.
  bool color{false};
  bool on{false};
  uint8_t bri{254};  // 1..254
  HueMode mode{HueMode::HS};
  uint16_t hue{0};
  uint8_t sat{0};
  uint16_t x{3127}, y{3290};  // 1/10000
  uint16_t ct{250};           // mired
};

struct HueCommand {
  bool has_on{false}, on{false}, has_bri{false}, has_color{false};
  uint8_t bri{0};
  HueMode mode{HueMode::HS};
  uint16_t hue{0};
  uint8_t sat{0};
  uint16_t x{0}, y{0}, ct{0};
};

// Value that follows "key": in a flat JSON object, or nullptr.
inline const char *hue_find(const char *json, const char *key) {
  const size_t length = strlen(key);
  for (const char *p = json; (p = strchr(p, '"')) != nullptr; p++) {
    if (strncmp(p + 1, key, length) != 0 || p[1 + length] != '"')
      continue;
    p += length + 2;
    while (*p == ' ')
      p++;
    if (*p != ':')
      return nullptr;
    p++;
    while (*p == ' ')
      p++;
    return p;
  }
  return nullptr;
}

inline long hue_number(const char *text, long low, long high) {
  return std::clamp(strtol(text, nullptr, 10), low, high);
}

inline bool hue_parse(const char *json, HueCommand &cmd) {
  cmd = {};
  if (const char *v = hue_find(json, "on")) {
    cmd.has_on = true;
    cmd.on = strncmp(v, "true", 4) == 0;
  }
  if (const char *v = hue_find(json, "bri")) {
    cmd.has_bri = true;
    cmd.bri = hue_number(v, 1, 254);
  }
  if (const char *v = hue_find(json, "ct")) {
    cmd.has_color = true;
    cmd.mode = HueMode::CT;
    cmd.ct = hue_number(v, 153, 500);
  }
  if (const char *v = hue_find(json, "xy"); v != nullptr && *v == '[') {
    char *end;
    const float x = strtof(v + 1, &end);
    while (*end == ' ' || *end == ',')
      end++;
    const float y = strtof(end, nullptr);
    if (x >= 0.0f && x <= 1.0f && y > 0.0f && y <= 1.0f) {
      cmd.has_color = true;
      cmd.mode = HueMode::XY;
      cmd.x = std::lround(x * 10000.0f);
      cmd.y = std::lround(y * 10000.0f);
    }
  }
  const char *hue = hue_find(json, "hue"), *sat = hue_find(json, "sat");
  if (hue != nullptr && sat != nullptr) {
    cmd.has_color = true;
    cmd.mode = HueMode::HS;
    cmd.hue = hue_number(hue, 0, 65535);
    cmd.sat = hue_number(sat, 0, 254);
  }
  return cmd.has_on || cmd.has_bri || cmd.has_color;
}

// Percentage asked by voice, whichever way the Echo rounded it.
inline int hue_percent(uint8_t bri) { return (bri * 100 + 127) / 254; }

// The echoed state must match the request, or Alexa answers that the device is not responding.
inline void hue_apply(HueLight &light, const HueCommand &cmd) {
  if (cmd.has_on)
    light.on = cmd.on;
  if (cmd.has_bri)
    light.bri = cmd.bri;
  if (cmd.has_color && light.color) {
    light.mode = cmd.mode;
    if (cmd.mode == HueMode::HS) {
      light.hue = cmd.hue;
      light.sat = cmd.sat;
    } else if (cmd.mode == HueMode::XY) {
      light.x = cmd.x;
      light.y = cmd.y;
    } else {
      light.ct = cmd.ct;
    }
  }
}

// Full-brightness RGB, 0..1, for the color in a command.
inline void hue_to_rgb(const HueCommand &cmd, float &r, float &g, float &b) {
  if (cmd.mode == HueMode::HS) {
    const float h = cmd.hue * 6.0f / 65536.0f, s = cmd.sat / 254.0f;
    const auto channel = [h, s](float offset) {
      const float k = fmodf(offset + h, 6.0f);
      return 1.0f - s * std::clamp(std::min(k, 4.0f - k), 0.0f, 1.0f);
    };
    r = channel(5.0f);
    g = channel(3.0f);
    b = channel(1.0f);
    return;
  }
  if (cmd.mode == HueMode::XY) {
    const float x = cmd.x / 10000.0f, y = std::max<uint16_t>(cmd.y, 1) / 10000.0f;
    const float X = x / y, Z = (1.0f - x - y) / y;
    r = 3.2406f * X - 1.5372f - 0.4986f * Z;
    g = -0.9689f * X + 1.8758f + 0.0415f * Z;
    b = 0.0557f * X - 0.2040f + 1.0570f * Z;
  } else {
    // Black body approximation by Tanner Helland. Mired 153-500 is 6500-2000 K, where red is always full.
    const float t = 10000.0f / cmd.ct;
    r = 1.0f;
    g = (99.4708f * logf(t) - 161.1196f) / 255.0f;
    b = t <= 19.0f ? 0.0f : (138.5177f * logf(t - 10.0f) - 305.0448f) / 255.0f;
  }
  r = std::max(r, 0.0f);
  g = std::max(g, 0.0f);
  b = std::max(b, 0.0f);
  const float top = std::max({r, g, b, 0.001f});
  r /= top;
  g /= top;
  b /= top;
  if (cmd.mode == HueMode::XY) {  // Linear light to sRGB
    for (float *c : {&r, &g, &b})
      *c = *c <= 0.0031308f ? 12.92f * *c : 1.055f * powf(*c, 1.0f / 2.4f) - 0.055f;
  }
}

// Light numbers must differ between bridges on the same network: 24 bits of the MAC, then the slot.
struct HueIdentity {
  uint8_t mac[6]{};
  char ip[16]{};

  uint32_t key(unsigned slot) const {
    return ((uint32_t(mac[3]) << 16 | uint32_t(mac[4]) << 8 | mac[5]) << 7) | (slot & 127U);
  }
  // Slot of a light number, or -1.
  int slot(uint32_t number) const { return key(number & 127U) == number ? int(number & 127U) : -1; }
};

enum class HueRoute : uint8_t { NONE, DESCRIPTION, REGISTER, LIGHTS, LIGHT, STATE, OTHER };

// Paths: /description.xml, /api, /api/<user>/lights[/<number>[/state]]
inline HueRoute hue_route(const char *url, uint32_t &number) {
  if (strcmp(url, "/description.xml") == 0)
    return HueRoute::DESCRIPTION;
  if (strncmp(url, "/api", 4) != 0 || (url[4] != '\0' && url[4] != '/'))
    return HueRoute::NONE;
  if (url[4] == '\0' || url[5] == '\0')
    return HueRoute::REGISTER;
  const char *p = strchr(url + 5, '/');
  if (p == nullptr || strncmp(p, "/lights", 7) != 0 || (p[7] != '\0' && p[7] != '/'))
    return HueRoute::OTHER;
  p += 7;
  if (*p == '\0' || p[1] == '\0')
    return HueRoute::LIGHTS;
  char *end;
  number = strtoul(p + 1, &end, 10);
  if (end == p + 1)
    return HueRoute::OTHER;
  if (strcmp(end, "/state") == 0)
    return HueRoute::STATE;
  return *end == '\0' ? HueRoute::LIGHT : HueRoute::OTHER;
}

// S needs printf().
template<typename S> void hue_write_light(S &out, const HueIdentity &id, const HueLight &light, unsigned slot) {
  std::string name;
  for (const char c : light.name) {
    if (c == '"' || c == '\\')
      name += '\\';
    if (static_cast<uint8_t>(c) >= 0x20)
      name += c;
  }
  out.printf("{\"state\":{\"on\":%s,\"bri\":%u", light.on ? "true" : "false", light.bri);
  if (light.color) {
    out.printf(",\"hue\":%u,\"sat\":%u,\"effect\":\"none\",\"xy\":[0.%04u,0.%04u],\"ct\":%u", light.hue, light.sat,
               std::min<unsigned>(light.x, 9999), std::min<unsigned>(light.y, 9999), light.ct);
  }
  out.printf(",\"alert\":\"none\"");
  if (light.color) {
    out.printf(",\"colormode\":\"%s\"",
               light.mode == HueMode::HS ? "hs" : (light.mode == HueMode::XY ? "xy" : "ct"));
  }
  out.printf(",\"mode\":\"homeautomation\",\"reachable\":true},\"type\":\"%s\",\"name\":\"%s\",\"modelid\":\"%s\"",
             light.color ? "Extended color light" : "Dimmable light", name.c_str(), light.color ? "LCT015" : "LWB010");
  out.printf(",\"manufacturername\":\"Philips\",\"productname\":\"E%u\","
             "\"uniqueid\":\"%02X:%02X:%02X:%02X:%02X:%02X:%02X:AB-%02X\",\"swversion\":\"syncbox-1\"}",
             light.color ? 4 : 1, slot + 1, id.mac[0], id.mac[1], id.mac[2], id.mac[3], id.mac[4], id.mac[5], slot + 1);
}

template<typename S> void hue_write_lights(S &out, const HueIdentity &id, const HueLight *lights, unsigned count) {
  bool first = true;
  out.printf("{");
  for (unsigned i = 0; i < count; i++) {
    if (lights[i].name.empty())
      continue;
    out.printf("%s\"%u\":", first ? "" : ",", (unsigned) id.key(i));
    hue_write_light(out, id, lights[i], i);
    first = false;
  }
  out.printf("}");
}

template<typename S> void hue_write_result(S &out, uint32_t number, const HueCommand &cmd) {
  const char *sep = "";
  const unsigned n = number;
  out.printf("[");
  const auto item = [&](const char *key) {
    out.printf("%s{\"success\":{\"/lights/%u/state/%s\":", sep, n, key);
    sep = ",";
  };
  if (cmd.has_on) {
    item("on");
    out.printf("%s}}", cmd.on ? "true" : "false");
  }
  if (cmd.has_bri) {
    item("bri");
    out.printf("%u}}", cmd.bri);
  }
  if (cmd.has_color && cmd.mode == HueMode::HS) {
    item("hue");
    out.printf("%u}}", cmd.hue);
    item("sat");
    out.printf("%u}}", cmd.sat);
  } else if (cmd.has_color && cmd.mode == HueMode::XY) {
    item("xy");
    out.printf("[0.%04u,0.%04u]}}", std::min<unsigned>(cmd.x, 9999), std::min<unsigned>(cmd.y, 9999));
  } else if (cmd.has_color) {
    item("ct");
    out.printf("%u}}", cmd.ct);
  }
  out.printf("]");
}

static constexpr const char *HUE_REGISTERED =
    "[{\"success\":{\"username\":\"2BLEDHardQrI3WHYTHoMcXHgEspsM8ZZRpSKtBGr\"}}]";

template<typename S> void hue_write_description(S &out, const HueIdentity &id) {
  const uint8_t *m = id.mac;
  out.printf("<?xml version=\"1.0\" ?><root xmlns=\"urn:schemas-upnp-org:device-1-0\">"
             "<specVersion><major>1</major><minor>0</minor></specVersion><URLBase>http://%s:80/</URLBase>"
             "<device><deviceType>urn:schemas-upnp-org:device:Basic:1</deviceType>"
             "<friendlyName>Sync Box (%s:80)</friendlyName>",
             id.ip, id.ip);
  out.printf("<manufacturer>Royal Philips Electronics</manufacturer>"
             "<manufacturerURL>http://www.philips.com</manufacturerURL>"
             "<modelDescription>Philips hue Personal Wireless Lighting</modelDescription>"
             "<modelName>Philips hue bridge 2012</modelName><modelNumber>929000226503</modelNumber>"
             "<modelURL>http://www.meethue.com</modelURL>");
  out.printf("<serialNumber>%02x%02x%02x%02x%02x%02x</serialNumber>"
             "<UDN>uuid:2f402f80-da50-11e1-9b23-%02x%02x%02x%02x%02x%02x</UDN>"
             "<presentationURL>index.html</presentationURL></device></root>",
             m[0], m[1], m[2], m[3], m[4], m[5], m[0], m[1], m[2], m[3], m[4], m[5]);
}

// Reply to an SSDP search, or 0 if it is not for a Hue bridge.
inline size_t hue_ssdp_reply(const char *request, const HueIdentity &id, char *out, size_t size) {
  if (strncmp(request, "M-SEARCH", 8) != 0 || strstr(request, "ssdp:discover") == nullptr)
    return 0;
  const bool root = strstr(request, "upnp:rootdevice") != nullptr;
  if (!root && strstr(request, "ssdp:all") == nullptr && strstr(request, "device:basic:1") == nullptr &&
      strstr(request, "device:Basic:1") == nullptr)
    return 0;
  const char *target = root ? "upnp:rootdevice"
                            : (strstr(request, "device:basic:1") != nullptr ? "urn:schemas-upnp-org:device:basic:1"
                                                                            : "urn:schemas-upnp-org:device:Basic:1");
  const uint8_t *m = id.mac;
  const int length =
      snprintf(out, size,
               "HTTP/1.1 200 OK\r\nEXT:\r\nCACHE-CONTROL: max-age=86400\r\n"
               "LOCATION: http://%s:80/description.xml\r\n"
               "SERVER: FreeRTOS/6.0.5, UPnP/1.0, IpBridge/1.17.0\r\n"
               "hue-bridgeid: %02X%02X%02XFFFE%02X%02X%02X\r\nST: %s\r\n"
               "USN: uuid:2f402f80-da50-11e1-9b23-%02x%02x%02x%02x%02x%02x::%s\r\n\r\n",
               id.ip, m[0], m[1], m[2], m[3], m[4], m[5], target, m[0], m[1], m[2], m[3], m[4], m[5], target);
  return length > 0 && size_t(length) < size ? length : 0;
}

}  // namespace esphome::hdmi_syncbox
