#pragma once

#include <Adafruit_GFX.h>

namespace weather {

constexpr int ANIMATION_FRAMES = 8;
constexpr uint16_t FRAME_DELAY_CS = 15;
constexpr int FORECAST_HOURS = 4;

enum class Page { Current, Forecast };

// Weather state valid at a given time of day (hour -1 = unknown).
struct Conditions {
  float temperature;
  int code;
  int hour;
  int minute;
};

struct Reading {
  Conditions current;
  Conditions forecast;
  bool hasForecast;
};

void render(GFXcanvas16& canvas, const Conditions& conditions, int phase, Page page);

}