#include "calendar_render.h"

#include <string.h>

#include "calendar_icons.h"

namespace calendar {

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
constexpr int TEXT_BUFFER = 80;
constexpr int MAX_FRAMES = 32;  // keeps the GIF below ~25 KB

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

uint16_t colorOf(Kind kind) {
  switch (kind) {
    case Kind::Birthday: return COLOR_BIRTHDAY;
    case Kind::Holiday: return COLOR_HOLIDAY;
    case Kind::Observance: return COLOR_OBSERVANCE;
    case Kind::Event: break;
  }
  return COLOR_EVENT;
}

const uint8_t* iconOf(Kind kind) {
  switch (kind) {
    case Kind::Birthday: return ICON_BIRTHDAY;
    case Kind::Holiday: return ICON_HOLIDAY;
    case Kind::Observance: return ICON_OBSERVANCE;
    case Kind::Event: break;
  }
  return ICON_EVENT;
}

void drawBadge(GFXcanvas16& c, Kind kind) {
  c.fillRoundRect(0, 0, BADGE_SIZE, BADGE_SIZE, 3, colorOf(kind));
  c.drawBitmap(ICON_OFFSET, ICON_OFFSET, iconOf(kind), ICON_SIZE, ICON_SIZE, 0);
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
  char title[TEXT_BUFFER];
  toCp437(item.line1, line1, sizeof(line1));
  toCp437(item.title, title, sizeof(title));

  const int overflow = maxInt(overflowOf(line1), overflowOf(title));
  if (overflow == 0) return STATIC_FRAMES;
  return PAUSE_FRAMES + scrollSteps(overflow) + PAUSE_FRAMES;
}

void render(GFXcanvas16& canvas, const Item& item, int phase) {
  char line1[TEXT_BUFFER];
  char title[TEXT_BUFFER];
  toCp437(item.line1, line1, sizeof(line1));
  toCp437(item.title, title, sizeof(title));

  const int overflow1 = overflowOf(line1);
  const int overflow2 = overflowOf(title);
  const int maxOverflow = maxInt(overflow1, overflow2);

  int scrolled = (phase - PAUSE_FRAMES) * stepFor(maxOverflow);
  if (scrolled < 0) scrolled = 0;
  scrolled = minInt(scrolled, maxOverflow);

  canvas.fillScreen(0);
  drawText(canvas, CONTENT_X - minInt(scrolled, overflow1), LINE1_Y, line1, colorOf(item.kind));
  drawText(canvas, CONTENT_X - minInt(scrolled, overflow2), LINE2_Y, title, COLOR_TITLE);

  // Mask the left edge so scrolled text never bleeds into the badge area.
  canvas.fillRect(0, 0, CONTENT_X, PANEL_HEIGHT, 0);
  drawBadge(canvas, item.kind);
}

}  // namespace calendar