#include "dwd_render.h"

#include <string.h>

#include "dwd_icons.h"

namespace dwd {

namespace {

constexpr int PANEL_HEIGHT = 16;
constexpr int BADGE_SIZE = 16;
constexpr int ICON_OFFSET = 4;
constexpr int CONTENT_X = 17;
constexpr int CONTENT_WIDTH = 47;  // 64 - 17
constexpr int LINE1_Y = 0;
constexpr int LINE2_Y = 8;
constexpr int CHAR_ADVANCE = 6;  // built-in 5x7 font
constexpr int SCROLL_STEP = 2;   // pixels per frame
constexpr int PAUSE_FRAMES = 4;  // hold at start and end of a scroll
constexpr int STATIC_FRAMES = 2;
constexpr int BLINK_FRAMES = 4;  // badge toggles every 4 frames (0.6 s)
constexpr int TEXT_BUFFER = 80;
constexpr int MAX_FRAMES = 32;  // keeps the GIF small, same limit as the calendar

int maxInt(int a, int b) { return a > b ? a : b; }
int minInt(int a, int b) { return a < b ? a : b; }

// Converts UTF-8 German umlauts to CP437 (the encoding of the built-in GFX font).
void toCp437(const char* utf8, char* out, int outSize) {
  int n = 0;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(utf8);
  while (*p && n + 1 < outSize) {
    if (*p < 0x80) {
      out[n++] = static_cast<char>(*p++);
      continue;
    }
    if (p[0] == 0xC3 && p[1] != 0) {
      unsigned char mapped = 0;
      switch (p[1]) {
        case 0xA4: mapped = 0x84; break;  // ae
        case 0xB6: mapped = 0x94; break;  // oe
        case 0xBC: mapped = 0x81; break;  // ue
        case 0x84: mapped = 0x8E; break;  // AE
        case 0x96: mapped = 0x99; break;  // OE
        case 0x9C: mapped = 0x9A; break;  // UE
        case 0x9F: mapped = 0xE1; break;  // sz
        default: break;
      }
      out[n++] = mapped ? static_cast<char>(mapped) : '?';
      p += 2;
      continue;
    }
    p++;  // skip any other multi-byte sequence
    while ((*p & 0xC0) == 0x80) p++;
    out[n++] = '?';
  }
  out[n] = 0;
}

int textWidth(const char* text) {
  const int length = static_cast<int>(strlen(text));
  return length == 0 ? 0 : length * CHAR_ADVANCE - 1;
}

int overflowOf(const char* text) {
  const int width = textWidth(text);
  return width > CONTENT_WIDTH ? width - CONTENT_WIDTH : 0;
}

// Pixels per frame: SCROLL_STEP, or faster if the text would need too many frames.
int stepFor(int overflow) {
  const int scrollFrames = MAX_FRAMES - 2 * PAUSE_FRAMES;
  const int needed = (overflow + SCROLL_STEP - 1) / SCROLL_STEP;
  if (needed <= scrollFrames) return SCROLL_STEP;
  return (overflow + scrollFrames - 1) / scrollFrames;
}

int scrollSteps(int overflow) {
  const int step = stepFor(overflow);
  return (overflow + step - 1) / step;
}

bool blinks(const Item& item) { return item.level >= 3; }

uint16_t colorOf(uint8_t level) {
  if (level >= 4) return COLOR_EXTREME;
  if (level == 3) return COLOR_SEVERE;
  if (level == 2) return COLOR_MODERATE;
  return COLOR_MINOR;
}

const uint8_t* iconOf(Icon icon) {
  switch (icon) {
    case Icon::Thunder: return ICON_THUNDER;
    case Icon::Wind: return ICON_WIND;
    case Icon::Rain: return ICON_RAIN;
    case Icon::Snow: return ICON_SNOW;
    case Icon::Fog: return ICON_FOG;
    case Icon::Heat: return ICON_HEAT;
    case Icon::Generic: break;
  }
  return ICON_GENERIC;
}

void drawBadge(GFXcanvas16& c, const Item& item, int phase) {
  const uint16_t color = colorOf(item.level);
  const bool inverted = blinks(item) && (phase / BLINK_FRAMES) % 2 == 1;
  if (inverted) {
    c.drawRoundRect(0, 0, BADGE_SIZE, BADGE_SIZE, 3, color);
    c.drawBitmap(ICON_OFFSET, ICON_OFFSET, iconOf(item.icon), ICON_SIZE, ICON_SIZE, color);
  } else {
    c.fillRoundRect(0, 0, BADGE_SIZE, BADGE_SIZE, 3, color);
    c.drawBitmap(ICON_OFFSET, ICON_OFFSET, iconOf(item.icon), ICON_SIZE, ICON_SIZE, 0);
  }
}

void drawText(GFXcanvas16& c, int x, int y, const char* text, uint16_t color) {
  c.setTextWrap(false);
  c.setTextSize(1);
  c.cp437(true);
  c.setTextColor(color);
  c.setCursor(x, y);
  c.print(text);
}

}  // namespace

int frameCount(const Item& item) {
  char line1[TEXT_BUFFER];
  char line2[TEXT_BUFFER];
  toCp437(item.event, line1, sizeof(line1));
  toCp437(item.window, line2, sizeof(line2));

  const int overflow = maxInt(overflowOf(line1), overflowOf(line2));
  int frames = overflow == 0 ? STATIC_FRAMES : PAUSE_FRAMES + scrollSteps(overflow) + PAUSE_FRAMES;
  if (blinks(item)) {
    // Whole blink cycles so the loop does not stutter.
    const int cycle = 2 * BLINK_FRAMES;
    frames = maxInt(cycle, (frames + cycle - 1) / cycle * cycle);
  }
  return frames;
}

void render(GFXcanvas16& canvas, const Item& item, int phase) {
  char line1[TEXT_BUFFER];
  char line2[TEXT_BUFFER];
  toCp437(item.event, line1, sizeof(line1));
  toCp437(item.window, line2, sizeof(line2));

  const int overflow1 = overflowOf(line1);
  const int overflow2 = overflowOf(line2);
  const int maxOverflow = maxInt(overflow1, overflow2);

  int scrolled = (phase - PAUSE_FRAMES) * stepFor(maxInt(maxOverflow, 1));
  if (scrolled < 0) scrolled = 0;
  scrolled = minInt(scrolled, maxOverflow);

  canvas.fillScreen(0);
  drawText(canvas, CONTENT_X - minInt(scrolled, overflow1), LINE1_Y, line1, colorOf(item.level));
  drawText(canvas, CONTENT_X - minInt(scrolled, overflow2), LINE2_Y, line2, COLOR_WINDOW);

  // Mask the left edge so scrolled text never bleeds into the badge area.
  canvas.fillRect(0, 0, CONTENT_X, PANEL_HEIGHT, 0);
  drawBadge(canvas, item, phase);
}

}  // namespace dwd
