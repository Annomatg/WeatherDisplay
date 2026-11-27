#pragma once

#include <stdint.h>
#include <vector>

namespace gif_upload {

using Frame = std::vector<uint16_t>;

// Encodes RGB565 frames into a GIF89a. Returns an empty vector on error.
std::vector<uint8_t> encode(const std::vector<Frame>& frames, int width, int height, uint16_t delayCs);

}