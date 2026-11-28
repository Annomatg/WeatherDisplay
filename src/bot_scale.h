// bot_scale.h (hardware-free, shared with the PC preview)
#pragma once

#include <stdint.h>
#include <vector>

namespace bot {

constexpr int SRC_SIZE = 32;
constexpr int TILE_SIZE = 16;
constexpr int PANEL_W = 64;
constexpr int PANEL_H = 16;
constexpr uint16_t BACKGROUND = 0x0000;

constexpr int DETAIL_THRESHOLD = 80;    // RGB distance (0..441)
constexpr int DETAIL_MIN_REF_SHARE = 8; // of 16 window pixels

// Downscales a 32x32 RGB565 image to 16x16, keeping thin details.
void downscaleDetail(const uint16_t* src32, uint16_t* dst16,
                     int threshold = DETAIL_THRESHOLD,
                     int minRefShare = DETAIL_MIN_REF_SHARE);

// Left: tile, right: mirrored tile, middle 32 columns: background.
void composePanel(const uint16_t* tile16, uint16_t* panel64x16);

// Merges colors until at most maxColors remain. Protected colors are never dropped.
void reducePalette(std::vector<std::vector<uint16_t>>& frames, int maxColors,
                   const std::vector<uint16_t>& protectedColors = {});

}  // namespace bot