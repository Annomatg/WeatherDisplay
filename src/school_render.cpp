#include "school_display.h"

#include <Arduino.h>

namespace school {

namespace {

void drawBadge(GFXcanvas16& c, char letter, uint16_t color) {
  c.fillRoundRect(0, 0, 16, 16, 3, color);
  c.setTextColor(0);
  c.setTextSize(2);
  c.setCursor(3, 1);
  c.print(letter);
}

void drawTime(GFXcanvas16& c, const char* hhmm, bool colonOn, uint16_t color) {
  char text[6];
  int n = 0;
  const char* h = hhmm;
  if (h[0] == '0') h++;  // 07:55 -> 7:55
  while (*h && *h != ':') text[n++] = *h++;
  text[n++] = ':';
  text[n++] = hhmm[3];
  text[n++] = hhmm[4];
  text[n] = 0;

  int digits = n - 1;
  int adv = (digits * 12 + 4 <= 46) ? 12 : 10;

  c.setTextColor(color);
  c.setTextWrap(false);
  c.setTextSize(2);
  int x = 18;
  for (int i = 0; i < n; i++) {
    if (text[i] == ':') {
      if (colonOn) {
        c.fillRect(x + 1, 4, 2, 2, color);
        c.fillRect(x + 1, 10, 2, 2, color);
      }
      x += 4;
    } else {
      c.setCursor(x, 1);
      c.print(text[i]);
      x += adv;
    }
  }
}

void drawFree(GFXcanvas16& c, uint16_t color) {
  c.setTextColor(color);
  c.setTextWrap(false);
  c.setTextSize(2);
  int x = 18;
  for (const char* p = "frei"; *p; p++) {
    c.setCursor(x, 1);
    c.print(*p);
    x += 11;
  }
}

}  // namespace

void render(GFXcanvas16& canvas, const untis::SchoolStart& info, char initial, uint16_t color,
            int phase) {
  canvas.fillScreen(0);
  drawBadge(canvas, initial, color);
  if (!info.valid) {
    drawFree(canvas, color);
    return;
  }
  drawTime(canvas, info.start, (phase % FRAMES) < FRAMES / 2, color);
  if (!info.isToday) {
    canvas.drawFastHLine(18, 15, 46, color);  // line = next school day, not today
  }
}

}  // namespace school