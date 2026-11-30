#pragma once

#include <stdint.h>

namespace frost {

// Night window for the garden water pipes: 20:00 .. 07:00 (hourly values, both inclusive).
constexpr int NIGHT_START_HOUR = 20;
constexpr int NIGHT_END_HOUR = 7;
constexpr int NIGHT_HOURS = 12;       // a complete night has 12 hourly values
constexpr float FREEZE_LIMIT = 0.0f;  // every hour must be strictly below

constexpr int MAX_POINTS = 72;  // past day + 2 forecast days

struct HourPoint {
  int month = 0;  // 1..12
  int hour = 0;   // 0..23
  float temperature = 0.0f;
};

// One panel entry for a frost night.
struct Item {
  float minTemperature = 0.0f;
};

}  // namespace frost
