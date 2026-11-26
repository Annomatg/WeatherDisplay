#include "school_display.h"

#include <Arduino.h>
#include <vector>

#include "device_setup.h"
#include "gif_upload.h"

namespace school {

namespace {

constexpr int FRAMES = 4;
constexpr uint16_t FRAME_DELAY_CS = 50;  // 4 x 0,5 s: Doppelpunkt blinkt im Sekundentakt
constexpr int MAX_SLOTS = 4;

untis::SchoolStart lastSent[MAX_SLOTS];
bool haveLast[MAX_SLOTS] = {false, false, false, false};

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

bool sameAsLast(int slot, const untis::SchoolStart& s) {
  if (slot < 0 || slot >= MAX_SLOTS || !haveLast[slot]) return false;
  const untis::SchoolStart& l = lastSent[slot];
  return l.valid == s.valid && l.isToday == s.isToday && strcmp(l.date, s.date) == 0 &&
         strcmp(l.start, s.start) == 0;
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
    canvas.drawFastHLine(18, 15, 46, color);  // Linie = naechster Schultag, nicht heute
  }
}

bool update(untis::Account& account, char initial, uint16_t color, uint8_t slot) {
  if (!untis::timeValid()) {
    Serial.println("[school] Uhrzeit noch nicht synchron");
    return false;
  }

  untis::SchoolStart info;
  if (!untis::nextSchoolStart(account, info)) return false;

  if (sameAsLast(slot, info)) {
    Serial.printf("[school] %s unveraendert (%s %s)\n", account.name, info.date, info.start);
    return true;
  }

  std::vector<gif_upload::Frame> frames;
  GFXcanvas16& canvas = device::canvas();
  for (int phase = 0; phase < FRAMES; phase++) {
    render(canvas, info, initial, color, phase);
    const uint16_t* pixels = canvas.getBuffer();
    frames.emplace_back(pixels, pixels + device::PANEL_WIDTH * device::PANEL_HEIGHT);
  }

  std::vector<uint8_t> gif =
      gif_upload::encode(frames, device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS);
  if (gif.empty()) return false;

  if (!device::connectPanel()) return false;
  bool ok = gif_upload::upload(gif, slot);
  Serial.printf("[school] %s -> Slot %u: %s %s %s\n", account.name, slot, info.date,
                info.valid ? info.start : "frei", ok ? "ok" : "FEHLER");
  if (ok && slot < MAX_SLOTS) {
    lastSent[slot] = info;
    haveLast[slot] = true;
  }
  return ok;
}

}
