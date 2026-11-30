#pragma once

#include <stdint.h>

namespace frost {

// 8x8 monochrome icon (water tap), MSB = leftmost pixel.
constexpr int ICON_SIZE = 8;
constexpr uint8_t ICON_TAP[8] = {0x3C, 0x18, 0xFE, 0xFF, 0x03, 0x03, 0x00, 0x02};

}  // namespace frost
