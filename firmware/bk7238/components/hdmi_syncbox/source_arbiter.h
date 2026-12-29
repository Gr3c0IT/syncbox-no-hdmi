#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace esphome::hdmi_syncbox {

// The network normally wins over HDMI. But a player whose app may not see a protected video sends black, while the
// same video reaches the HDMI input. Decides when that black should give way to HDMI.
//
// Black alone is ambiguous: it may also be a dark scene of a console on another input of the TV, while the player on
// HDMI is showing its menu. So the two pictures are compared whenever both have colors:
//   SAME   they matched: the TV is showing our HDMI input. Black over a lit HDMI picture gives way soon.
//   OTHER  they differ: the TV is showing something else. Only very long black over a moving picture gives way.
//   UNKNOWN  not compared yet since the box started or the network source came back.
// Any real picture from the network takes over again at once.
class SourceArbiter {
 public:
  enum class Relation : uint8_t { UNKNOWN, SAME, OTHER };
  static constexpr uint32_t SAMPLE_MS = 200;  // How often the HDMI picture is looked at while the network plays.

  bool prefers_hdmi() const { return this->hdmi_; }
  Relation relation() const { return this->relation_; }

  // The network source stopped, or there is no HDMI signal.
  void network_lost() {
    this->leave_();
    if (this->relation_ == Relation::OTHER)
      this->forget_();
    this->restart_comparison_();
  }
  void hdmi_lost() {
    this->leave_();
    this->forget_();
    this->restart_comparison_();
  }

  // Each network frame, as received.
  void network_frame(uint32_t now, const uint8_t *rgb, size_t zones) {
    size_t lit = 0;
    for (size_t i = 0; i < zones; ++i, rgb += 3)
      lit += std::max({rgb[0], rgb[1], rgb[2]}) > BLACK;
    this->network_lit_ = lit;
    // A few lit zones are the player's controls or subtitles, drawn over a video that it cannot see.
    const bool dark = lit * 100 < zones * DARK_PERCENT;
    const bool black = lit == 0;
    if (!dark) {
      if (this->hdmi_ && ++this->bright_frames_ < 2)
        return;  // One stray packet is not a picture.
      this->leave_();
    } else {
      this->bright_frames_ = 0;
    }
    if (dark != this->dark_) {
      this->dark_ = dark;
      this->dark_since_ = now;
      this->restart_comparison_();
    }
    if (black != this->black_) {
      this->black_ = black;
      this->black_since_ = now;
      this->moving_ = 0;
    }
  }

  // A sample of the HDMI picture. Both arrays hold three 0-255 levels per zone, in strip order.
  void compare(uint32_t now, const float *network, const float *hdmi, size_t zones) {
    if (this->hdmi_ || zones == 0)
      return;
    Picture net, in;
    const size_t groups = std::min(zones, MAX_GROUPS);
    size_t hdmi_lit = 0;
    for (size_t i = 0; i < zones; ++i)
      hdmi_lit += std::max({hdmi[i * 3], hdmi[i * 3 + 1], hdmi[i * 3 + 2]}) > LIT;
    reduce(network, zones, groups, net);
    reduce(hdmi, zones, groups, in);
    if (this->dark_) {
      this->consider_hdmi_(now, in, groups, hdmi_lit * 100 >= zones * DARK_PERCENT && hdmi_lit > this->network_lit_);
      return;
    }

    // The TV's picture lags and is processed differently, so compare slow averages, by shape and not by level.
    const float k = this->samples_ == 0 ? 1.0f : 0.3f;
    for (size_t i = 0; i < groups * 3; ++i) {
      this->net_[i] += (net[i] - this->net_[i]) * k;
      this->in_[i] += (in[i] - this->in_[i]) * k;
    }
    if (this->samples_ < 255)
      ++this->samples_;
    // Colors seen for a while without a match, for example over a plain picture: no reason to trust HDMI.
    if (this->relation_ == Relation::UNKNOWN && ++this->unmatched_ >= 5000 / SAMPLE_MS)
      this->relation_ = Relation::OTHER;
    const float match = similarity(this->net_, this->in_, groups * 3);
    if (match == UNDECIDED || this->samples_ < 3)
      return;
    this->same_ = match > 0.85f ? this->same_ + 1 : 0;
    this->other_ = match < 0.5f ? this->other_ + 1 : 0;
    if (this->same_ >= 3000 / SAMPLE_MS) {
      this->relation_ = Relation::SAME;
      this->same_ = 0;
    } else if (this->other_ >= 800 / SAMPLE_MS) {
      this->relation_ = Relation::OTHER;
      this->other_ = 0;
    }
  }

 private:
  static constexpr size_t MAX_GROUPS = 32;
  static constexpr uint8_t BLACK = 3;
  static constexpr float LIT = 8.0f;
  static constexpr size_t DARK_PERCENT = 35;
  static constexpr float UNDECIDED = -2.0f;
  static constexpr uint32_t SAME_MS = 1500, UNKNOWN_MS = 3000, OTHER_MS = 20000;
  using Picture = std::array<float, MAX_GROUPS * 3>;

  static void reduce(const float *from, size_t zones, size_t groups, Picture &to) {
    for (size_t g = 0; g < groups; ++g) {
      const size_t first = g * zones / groups, last = (g + 1) * zones / groups;
      for (size_t c = 0; c < 3; ++c) {
        float sum = 0;
        for (size_t z = first; z < last; ++z)
          sum += from[z * 3 + c];
        to[g * 3 + c] = sum / (last - first);
      }
    }
  }

  // Correlation, from -1 to 1. Undecided on an almost uniform picture.
  static float similarity(const Picture &a, const Picture &b, size_t n) {
    float ma = 0, mb = 0;
    for (size_t i = 0; i < n; ++i) {
      ma += a[i];
      mb += b[i];
    }
    ma /= n;
    mb /= n;
    float aa = 0, bb = 0, ab = 0;
    for (size_t i = 0; i < n; ++i) {
      const float x = a[i] - ma, y = b[i] - mb;
      aa += x * x;
      bb += y * y;
      ab += x * y;
    }
    constexpr float MIN_DEVIATION = 6.0f;
    if (aa < n * MIN_DEVIATION * MIN_DEVIATION || bb < n * MIN_DEVIATION * MIN_DEVIATION)
      return UNDECIDED;
    return ab / __builtin_sqrtf(aa * bb);
  }

  void consider_hdmi_(uint32_t now, const Picture &in, size_t groups, bool hdmi_lit) {
    // Movement tells a video from a menu left open.
    float change = 0;
    for (size_t i = 0; i < groups * 3; ++i)
      change += __builtin_fabsf(in[i] - this->in_[i]);
    this->in_ = in;
    if (this->samples_ != 0 && change > groups * 3 * 0.7f && this->moving_ < 255)
      ++this->moving_;
    this->samples_ = 1;
    if (!hdmi_lit)
      return;
    if (this->relation_ == Relation::SAME) {
      this->hdmi_ = now - this->dark_since_ >= SAME_MS;
    } else if (this->black_) {
      const uint32_t black = now - this->black_since_;
      this->hdmi_ = this->relation_ == Relation::UNKNOWN ? black >= UNKNOWN_MS
                                                         : black >= OTHER_MS && this->moving_ >= 25;
    }
  }

  void leave_() {
    this->hdmi_ = false;
    this->bright_frames_ = 0;
    this->moving_ = 0;
  }
  void forget_() {
    this->relation_ = Relation::UNKNOWN;
    this->unmatched_ = 0;
  }
  void restart_comparison_() {
    this->samples_ = 0;
    this->same_ = this->other_ = 0;
  }

  Picture net_{}, in_{};
  uint32_t dark_since_{0}, black_since_{0};
  size_t network_lit_{0};
  Relation relation_{Relation::UNKNOWN};
  bool hdmi_{false}, dark_{false}, black_{false};
  uint8_t bright_frames_{0}, samples_{0}, same_{0}, other_{0}, unmatched_{0}, moving_{0};
};

}  // namespace esphome::hdmi_syncbox
