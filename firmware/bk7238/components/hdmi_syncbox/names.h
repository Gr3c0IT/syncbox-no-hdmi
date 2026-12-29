#pragma once

#include <cstdint>
#include <cstring>

namespace esphome::hdmi_syncbox {

static constexpr size_t NAME_SIZE = 32;  // UTF-8, terminator included.

// Names go into JSON as they are, so quotes, backslashes and control characters are refused.
inline bool valid_name(const char *name) {
  const size_t length = strlen(name);
  if (length == 0 || length >= NAME_SIZE || name[0] == ' ' || name[length - 1] == ' ')
    return false;
  for (const char *c = name; *c != '\0'; c++) {
    if (static_cast<uint8_t>(*c) < 0x20 || *c == '"' || *c == '\\' || *c == 0x7F)
      return false;
  }
  return true;
}

}  // namespace esphome::hdmi_syncbox
