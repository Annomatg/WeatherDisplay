#include "weather_render.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include "pixel_font.h"

namespace weather {

namespace {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_SUN = rgb565(255, 200, 0);
constexpr uint16_t COLOR_CLOUD = rgb565(170, 180, 190);
constexpr uint16_t COLOR_RAIN = rgb565(40, 120, 255);
constexpr uint16_t COLOR_SNOW = rgb565(255, 255, 255);
constexpr uint16_t COLOR_TEXT = rgb565(255, 255, 255);
constexpr uint16_t COLOR_FOG = rgb565(120, 130, 140);
constexpr uint16_t COLOR_FORECAST = rgb565(130, 200, 255);

int triangle(int phase) {
  return phase <= 4 ? phase : 8 - phase;
}

void drawCloud(GFXcanvas16& c, int x, int y) {
  c.fillCircle(x + 5, y + 7, 4, COLOR_CLOUD);
  c.fillCircle(x + 10, y + 5, 5, COLOR_CLOUD);
  c.fillCircle(x + 13, y + 8, 3, COLOR_CLOUD);
  c.fillRect(x + 4, y + 8, 10, 3, COLOR_CLOUD);
}

void drawSun(GFXcanvas16& c, int x, int y, int phase) {
  c.fillCircle(x + 8, y + 8, 4, COLOR_SUN);
  if (phase % 2 == 0) {
    c.drawLine(x + 8, y, x + 8, y + 1, COLOR_SUN);
    c.drawLine(x + 8, y + 14, x + 8, y + 15, COLOR_SUN);
    c.drawLine(x, y + 8, x + 1, y + 8, COLOR_SUN);
    c.drawLine(x + 14, y + 8, x + 15, y + 8, COLOR_SUN);
  } else {
    c.drawLine(x + 2, y + 2, x + 3, y + 3, COLOR_SUN);
    c.drawLine(x + 13, y + 2, x + 12, y + 3, COLOR_SUN);
    c.drawLine(x + 2, y + 13, x + 3, y + 12, COLOR_SUN);
    c.drawLine(x + 13, y + 13, x + 12, y + 12, COLOR_SUN);
  }
}

void drawIcon(GFXcanvas16& c, int code, int x, int y, int phase) {
  const int subPhase = phase % 4;
  int direction = phase <= 3 ? subPhase : (3 - subPhase);
  int drift = (-2 + direction) / 2;

  if (code == 0) {
    drawSun(c, x, y, phase);
  } else if (code <= 3) {
    c.fillCircle(x + 5, y + 5, 3, COLOR_SUN);
    drawCloud(c, x + drift, y + 3);
  } else if (code == 45 || code == 48) {
    for (int row = 0; row < 4; row++) {
      int shift = (row % 2 == 0) ? triangle(phase) / 2 : 2 - triangle(phase) / 2;
      c.drawFastHLine(x + 1 + shift, y + 3 + row * 3, 12, COLOR_FOG);
    }
  } else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
    drawCloud(c, x, y);
    for (int i = 0; i < 3; i++) {
      int dropY = y + 11 + ((phase * 2 + i * 3) % 6);
      c.drawLine(x + 4 + i * 4, dropY, x + 4 + i * 4, dropY + 1, COLOR_RAIN);
    }
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    drawCloud(c, x, y);
    for (int i = 0; i < 4; i++) {
      int flakeY = y + 11 + ((phase + i * 2) % 5);
      int flakeX = x + 3 + i * 4 + ((phase / 2 + i) % 2);
      c.drawPixel(flakeX, flakeY, COLOR_SNOW);
    }
  } else if (code >= 95) {
    drawCloud(c, x, y);
    if (phase % 4 < 2) {
      c.drawLine(x + 9, y + 11, x + 6, y + 14, COLOR_SUN);
      c.drawLine(x + 6, y + 14, x + 10, y + 14, COLOR_SUN);
      c.drawLine(x + 10, y + 14, x + 7, y + 15, COLOR_SUN);
    }
  } else {
    drawCloud(c, x + drift, y + 2);
  }
}

// Draws a temperature with unit, right-aligned so that it ends at rightEdge (exclusive).
void drawTemperature(GFXcanvas16& c, int rightEdge, int y, float temperature, uint16_t color) {
  float rounded = roundf(temperature * 10.0f) / 10.0f + 0.0f;
  char text[12];
  if (fabsf(rounded) < 10.0f) {
    snprintf(text, sizeof(text), "%.1f", rounded);
  } else {
    snprintf(text, sizeof(text), "%d", (int)lroundf(rounded));
  }

  int advance = 0;
  for (const char* p = text; *p; p++) {
    advance += (*p == '-') ? 5 : (*p == '.') ? 3 : pixel_font::DIGIT_ADVANCE;
  }

  int cursor = rightEdge - (advance + 11);
  for (const char* p = text; *p; p++) {
    if (*p == '-') {
      c.fillRect(cursor, y + 4, 4, 2, color);
      cursor += 5;
    } else if (*p == '.') {
      c.fillRect(cursor, y + 8, 2, 2, color);
      cursor += 3;
    } else {
      pixel_font::drawDigit(c, cursor, y, *p, color);
      cursor += pixel_font::DIGIT_ADVANCE;
    }
  }

  int unitX = cursor + 1;
  pixel_font::drawDegree(c, unitX, y, color);
  pixel_font::drawLetterC(c, unitX + 4, y, color);
}

void drawInfo(GFXcanvas16& c, const Conditions& conditions, Page page) {
  const bool forecast = (page == Page::Forecast);
  const int right = c.width();

  drawTemperature(c, right, 0, conditions.temperature, forecast ? COLOR_FORECAST : COLOR_TEXT);

  char timeText[8];
  if (conditions.hour >= 0 && conditions.minute >= 0) {
    snprintf(timeText, sizeof(timeText), "%02d:%02d", conditions.hour % 24, conditions.minute % 60);
  } else {
    snprintf(timeText, sizeof(timeText), "--:--");
  }
  const int timeX = right - pixel_font::smallTextWidth(timeText);

  if (forecast) {
    char label[8];
    snprintf(label, sizeof(label), "+%dH", FORECAST_HOURS);
    const int labelX = timeX - 4 - pixel_font::smallTextWidth(label);
    pixel_font::drawSmallText(c, labelX, 11, label, COLOR_FORECAST);
  }
  pixel_font::drawSmallText(c, timeX, 11, timeText, COLOR_FOG);
}

}  // namespace

void render(GFXcanvas16& canvas, const Conditions& conditions, int phase, Page page) {
  canvas.fillScreen(0);
  drawIcon(canvas, conditions.code, 0, 0, phase);
  drawInfo(canvas, conditions, page);
}

}  // namespace weather