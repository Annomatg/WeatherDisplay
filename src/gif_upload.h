#pragma once

#include <Arduino.h>
#include <vector>

namespace gif_upload {

std::vector<uint8_t> buildTestGif(int width, int height);
bool upload(const std::vector<uint8_t>& gif, uint8_t slot = 0);
bool runTest();

}