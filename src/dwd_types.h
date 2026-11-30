#pragma once

#include <stdint.h>

namespace dwd {

// DWD severity: 1 minor (yellow), 2 moderate (orange), 3 severe (red), 4 extreme (violet).
constexpr uint8_t MIN_LEVEL = 2;  // lower alerts are ignored

constexpr int EVENT_MAX = 48;
constexpr int WINDOW_MAX = 20;
constexpr int TIME_MAX = 17;  // "YYYY-MM-DDTHH:MM" + 0

enum class Icon : uint8_t { Generic, Thunder, Wind, Rain, Snow, Fog, Heat };

// One panel entry for the most important alert.
struct Item {
  uint8_t level = 0;
  Icon icon = Icon::Generic;
  char event[EVENT_MAX] = "";    // e.g. "STURMBÖEN" (UTF-8, from event_de)
  char window[WINDOW_MAX] = "";  // e.g. "bis Di 11:00" or "ab 19:00"
};

}  // namespace dwd
