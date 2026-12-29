#pragma once

// Position of every strip zone on the screen edge. No ESPHome dependency: also built on the PC for testing.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace esphome::hdmi_syncbox {

// Positions run clockwise along the edge of a 16:9 screen seen from the front, starting at the top left corner.
// 1.0 is a full turn. Anchors are unwrapped (they can go below 0 or above 1), so their order gives the direction.
struct ZoneAnchor {
  uint8_t zone;
  float pos;
};

// Part of one screen side covered by a zone. Fractions run left to right or top to bottom.
struct ZoneCell {
  uint8_t side;  // 0 left, 1 top, 2 right, 3 bottom (enum Side)
  float from, to;
};

struct ZoneMap {
  static constexpr unsigned MAX_ANCHORS = 32;
  static constexpr float TOP_RIGHT = 16.0f / 50.0f, BOTTOM_RIGHT = 25.0f / 50.0f, BOTTOM_LEFT = 41.0f / 50.0f;

  uint16_t zones{0};
  uint8_t count{0};
  ZoneAnchor anchors[MAX_ANCHORS]{};

  // Text form: "0:0.5710,7:0.3650,27:-0.2000". The first and the last zone are mandatory.
  static bool parse(const char *text, uint16_t zones, ZoneMap &out) {
    ZoneMap map;
    map.zones = zones;
    const char *p = text;
    while (true) {
      char *end;
      const long zone = strtol(p, &end, 10);
      if (end == p || *end != ':' || zone < 0 || zone > 255 || map.count == MAX_ANCHORS)
        return false;
      p = end + 1;
      const float pos = strtof(p, &end);
      if (end == p)
        return false;
      map.anchors[map.count++] = ZoneAnchor{static_cast<uint8_t>(zone), pos};
      p = end;
      if (*p == '\0')
        break;
      if (*p++ != ',')
        return false;
    }
    if (!map.valid())
      return false;
    out = map;
    return true;
  }

  bool valid() const {
    if (this->zones < 2 || this->zones > 256 || this->count < 2 || this->count > MAX_ANCHORS)
      return false;
    if (this->anchors[0].zone != 0 || this->anchors[this->count - 1].zone != this->zones - 1)
      return false;
    const bool up = this->anchors[1].pos > this->anchors[0].pos;
    for (unsigned i = 0; i < this->count; i++) {
      if (!std::isfinite(this->anchors[i].pos) || std::fabs(this->anchors[i].pos) > 3.0f)
        return false;
      if (i == 0)
        continue;
      const float step = this->anchors[i].pos - this->anchors[i - 1].pos;
      if (this->anchors[i].zone <= this->anchors[i - 1].zone || step == 0.0f || (step > 0.0f) != up)
        return false;
    }
    return std::fabs(this->anchors[this->count - 1].pos - this->anchors[0].pos) <= 1.0f;
  }

  float position(unsigned zone) const {
    unsigned i = 1;
    while (i + 1U < this->count && this->anchors[i].zone < zone)
      i++;
    const ZoneAnchor &a = this->anchors[i - 1], &b = this->anchors[i];
    return a.pos + (b.pos - a.pos) * (static_cast<float>(zone) - a.zone) / static_cast<float>(b.zone - a.zone);
  }

  static float wrap(float pos) {
    pos -= std::floor(pos);
    return pos >= 1.0f ? 0.0f : pos;
  }

  // Screen coordinates, 0..1, origin at the top left.
  void point(unsigned zone, float &x, float &y) const {
    const float p = wrap(this->position(zone));
    if (p < TOP_RIGHT) {
      x = p / TOP_RIGHT;
      y = 0.0f;
    } else if (p < BOTTOM_RIGHT) {
      x = 1.0f;
      y = (p - TOP_RIGHT) / (BOTTOM_RIGHT - TOP_RIGHT);
    } else if (p < BOTTOM_LEFT) {
      x = 1.0f - (p - BOTTOM_RIGHT) / (BOTTOM_LEFT - BOTTOM_RIGHT);
      y = 1.0f;
    } else {
      x = 0.0f;
      y = 1.0f - (p - BOTTOM_LEFT) / (1.0f - BOTTOM_LEFT);
    }
  }

  // A zone reaches halfway to its neighbors and stays on the side of its center.
  ZoneCell cell(unsigned zone) const {
    const float center = this->position(zone);
    const float before = zone > 0 ? std::fabs(center - this->position(zone - 1)) : 0.0f;
    const float after = zone + 1U < this->zones ? std::fabs(this->position(zone + 1) - center) : before;
    const float half_before = (zone > 0 ? before : after) * 0.5f, half_after = after * 0.5f;
    const bool up = this->anchors[1].pos > this->anchors[0].pos;
    const float p = wrap(center);
    const float low = p - (up ? half_before : half_after), high = p + (up ? half_after : half_before);
    const auto part = [low, high](uint8_t side, float start, float end, bool reversed) {
      float a = std::clamp((low - start) / (end - start), 0.0f, 1.0f);
      float b = std::clamp((high - start) / (end - start), 0.0f, 1.0f);
      return reversed ? ZoneCell{side, 1.0f - b, 1.0f - a} : ZoneCell{side, a, b};
    };
    if (p < TOP_RIGHT)
      return part(1, 0.0f, TOP_RIGHT, false);
    if (p < BOTTOM_RIGHT)
      return part(2, TOP_RIGHT, BOTTOM_RIGHT, false);
    if (p < BOTTOM_LEFT)
      return part(3, BOTTOM_RIGHT, BOTTOM_LEFT, true);
    return part(0, BOTTOM_LEFT, 1.0f, true);
  }

  // Changes whenever the map changes, also across restarts.
  uint32_t revision() const {
    uint32_t hash = 2166136261U;
    const auto add = [&hash](uint32_t v) {
      for (int i = 0; i < 4; i++, v >>= 8)
        hash = (hash ^ (v & 0xFF)) * 16777619U;
    };
    add(this->zones);
    for (unsigned i = 0; i < this->count; i++) {
      add(this->anchors[i].zone);
      add(static_cast<uint32_t>(static_cast<int32_t>(std::lround(this->anchors[i].pos * 10000.0f))));
    }
    return hash;
  }
};

}  // namespace esphome::hdmi_syncbox
