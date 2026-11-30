// bot_display.h (firmware only)
#pragma once

#include <stdint.h>

namespace bot {

// Optional hook to draw into the middle of every 64x16 RGB565 frame (e.g. clock, weekday, date).
using OverlayFn = void (*)(uint16_t* panel, int frameIndex);
void setOverlay(OverlayFn fn);

// Uploads the bot of the day to the slot. Returns true if already uploaded today.
bool update(uint8_t slot);

// Forces a new upload on the next update (e.g. after panel clear). Keeps today's bot id.
void invalidate();

}  // namespace bot