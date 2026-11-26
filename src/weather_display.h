#pragma once

#include <Adafruit_GFX.h>

namespace weather {

struct Reading {
  float temperature;
  int code;
};

bool fetch(Reading& reading);
void render(GFXcanvas16& canvas, const Reading& reading);
bool update();

}