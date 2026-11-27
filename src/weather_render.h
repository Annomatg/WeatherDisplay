#pragma once

#include <Adafruit_GFX.h>

namespace weather {

constexpr int ANIMATION_FRAMES = 8;
constexpr uint16_t FRAME_DELAY_CS = 15;
constexpr int FORECAST_HOURS = 4;

struct Reading {
  float temperature;
  int code;
  int hour;                 // measurement time, -1 if unknown
  int minute;
  float forecastTemperature;
  bool hasForecast;
};

void render(GFXcanvas16& canvas, const Reading& reading, int phase);

}