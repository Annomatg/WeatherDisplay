#pragma once

#include <Arduino.h>
#include <vector>

namespace gif_upload {

using Frame = std::vector<uint16_t>;

std::vector<uint8_t> encode(const std::vector<Frame>& frames, int width, int height, uint16_t delayCs);
bool upload(const std::vector<uint8_t>& gif, uint8_t slot = 0);

}