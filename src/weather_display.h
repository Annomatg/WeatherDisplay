#pragma once

#include <Adafruit_GFX.h>

namespace weather {

constexpr int ANIMATION_FRAMES = 8;
constexpr uint16_t FRAME_DELAY_CS = 15;

struct Reading {
  float temperature;
  int code;
};

bool fetch(Reading& reading);
void render(GFXcanvas16& canvas, const Reading& reading, int phase);
bool update(uint8_t slot = 0);

}