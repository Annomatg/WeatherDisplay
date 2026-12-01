#include "pixel_font.h"

#include <string.h>

namespace pixel_font {

namespace {

struct SmallGlyph {
  char ch;
  uint8_t rows[SMALL_HEIGHT];  // 3 bits per row, MSB = left pixel
};

constexpr SmallGlyph SMALL_GLYPHS[] = {
    {'A', {0b010, 0b101, 0b111, 0b101, 0b101}},
    {'B', {0b110, 0b101, 0b110, 0b101, 0b110}},
    {'D', {0b110, 0b101, 0b101, 0b101, 0b110}},
    {'E', {0b111, 0b100, 0b110, 0b100, 0b111}},
    {'F', {0b111, 0b100, 0b110, 0b100, 0b100}},
    {'I', {0b111, 0b010, 0b010, 0b010, 0b111}},
    {'M', {0b101, 0b111, 0b111, 0b101, 0b101}},
    {'O', {0b111, 0b101, 0b101, 0b101, 0b111}},
    {'R', {0b110, 0b101, 0b110, 0b101, 0b101}},
    {'S', {0b011, 0b100, 0b010, 0b001, 0b110}},
    {'H', {0b101, 0b101, 0b111, 0b101, 0b101}},
    {'U', {0b101, 0b101, 0b101, 0b101, 0b111}},
    {'Z', {0b111, 0b001, 0b010, 0b100, 0b111}},
    {'0', {0b111, 0b101, 0b101, 0b101, 0b111}},
    {'1', {0b010, 0b110, 0b010, 0b010, 0b111}},
    {'2', {0b111, 0b001, 0b111, 0b100, 0b111}},
    {'3', {0b111, 0b001, 0b011, 0b001, 0b111}},
    {'4', {0b101, 0b101, 0b111, 0b001, 0b001}},
    {'5', {0b111, 0b100, 0b111, 0b001, 0b111}},
    {'6', {0b111, 0b100, 0b111, 0b101, 0b111}},
    {'7', {0b111, 0b001, 0b010, 0b010, 0b010}},
    {'8', {0b111, 0b101, 0b111, 0b101, 0b111}},
    {'9', {0b111, 0b101, 0b111, 0b001, 0b111}},
    {':', {0b000, 0b010, 0b000, 0b010, 0b000}},
    {'+', {0b000, 0b010, 0b111, 0b010, 0b000}},
    {'-', {0b000, 0b000, 0b111, 0b000, 0b000}},
    {'.', {0b000, 0b000, 0b000, 0b000, 0b010}},
};

const SmallGlyph* findGlyph(char ch) {
  for (const SmallGlyph& g : SMALL_GLYPHS) {
    if (g.ch == ch) return &g;
  }
  return nullptr;
}

// Segment bits: a=top, b=top right, c=bottom right, d=bottom, e=bottom left, f=top left, g=middle.
constexpr uint8_t SEG_A = 1, SEG_B = 2, SEG_C = 4, SEG_D = 8, SEG_E = 16, SEG_F = 32, SEG_G = 64;

constexpr uint8_t DIGIT_SEGMENTS[10] = {
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,          // 0
    SEG_B | SEG_C,                                          // 1
    SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,                  // 2
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_G,                  // 3
    SEG_B | SEG_C | SEG_F | SEG_G,                          // 4
    SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,                  // 5
    SEG_A | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,          // 6
    SEG_A | SEG_B | SEG_C,                                  // 7
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,  // 8
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G,          // 9
};

}  // namespace

int smallTextWidth(const char* text) {
  int n = (int)strlen(text);
  return n == 0 ? 0 : n * SMALL_ADVANCE - 1;
}

void drawSmallText(GFXcanvas16& c, int x, int y, const char* text, uint16_t color) {
  for (; *text; ++text, x += SMALL_ADVANCE) {
    const SmallGlyph* g = findGlyph(*text);
    if (!g) continue;
    for (int row = 0; row < SMALL_HEIGHT; row++) {
      for (int col = 0; col < 3; col++) {
        if (g->rows[row] & (0b100 >> col)) c.drawPixel(x + col, y + row, color);
      }
    }
  }
}

void drawDigit(GFXcanvas16& c, int x, int y, char digit, uint16_t color) {
  if (digit < '0' || digit > '9') return;
  const uint8_t s = DIGIT_SEGMENTS[digit - '0'];
  if (s & SEG_A) c.fillRect(x + 1, y, 4, 2, color);
  if (s & SEG_G) c.fillRect(x + 1, y + 4, 4, 2, color);
  if (s & SEG_D) c.fillRect(x + 1, y + 8, 4, 2, color);
  if (s & SEG_F) c.fillRect(x, y + 1, 2, 4, color);
  if (s & SEG_B) c.fillRect(x + 4, y + 1, 2, 4, color);
  if (s & SEG_E) c.fillRect(x, y + 5, 2, 4, color);
  if (s & SEG_C) c.fillRect(x + 4, y + 5, 2, 4, color);
}

void drawColon(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x + 1, y + 2, 2, 2, color);
  c.fillRect(x + 1, y + 6, 2, 2, color);
}

void drawDegree(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.drawRect(x, y, 3, 3, color);
}

void drawLetterC(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x + 1, y, 4, 2, color);
  c.fillRect(x + 1, y + 8, 4, 2, color);
  c.fillRect(x, y + 1, 2, 8, color);
}

void drawLetterK(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y, 2, 10, color);
  c.fillRect(x + 4, y, 2, 2, color);
  c.fillRect(x + 3, y + 2, 2, 2, color);
  c.fillRect(x + 2, y + 4, 2, 2, color);
  c.fillRect(x + 3, y + 6, 2, 2, color);
  c.fillRect(x + 4, y + 8, 2, 2, color);
}

void drawLetterX(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y, 2, 2, color);
  c.fillRect(x + 4, y, 2, 2, color);
  c.fillRect(x + 1, y + 2, 2, 2, color);
  c.fillRect(x + 3, y + 2, 2, 2, color);
  c.fillRect(x + 2, y + 4, 2, 2, color);
  c.fillRect(x + 1, y + 6, 2, 2, color);
  c.fillRect(x + 3, y + 6, 2, 2, color);
  c.fillRect(x, y + 8, 2, 2, color);
  c.fillRect(x + 4, y + 8, 2, 2, color);
}

void drawQuestionMark(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x + 1, y, 4, 2, color);
  c.fillRect(x, y + 1, 2, 2, color);
  c.fillRect(x + 4, y + 1, 2, 3, color);
  c.fillRect(x + 2, y + 4, 3, 2, color);
  c.fillRect(x + 2, y + 6, 2, 2, color);
  c.fillRect(x + 2, y + 8, 2, 2, color);
}

void drawPlus(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y + 4, 6, 2, color);
  c.fillRect(x + 2, y + 2, 2, 6, color);
}

void drawDash(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y + 4, 6, 2, color);
}

void drawLetterF(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y, 2, 10, color);
  c.fillRect(x + 2, y, 4, 2, color);
  c.fillRect(x + 2, y + 4, 3, 2, color);
}

void drawLetterE(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y, 2, 10, color);
  c.fillRect(x + 2, y, 4, 2, color);
  c.fillRect(x + 2, y + 4, 3, 2, color);
  c.fillRect(x + 2, y + 8, 4, 2, color);
}

void drawLetterR(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y, 2, 10, color);
  c.fillRect(x + 2, y, 3, 2, color);
  c.fillRect(x + 4, y + 1, 2, 4, color);
  c.fillRect(x + 2, y + 4, 3, 2, color);
  c.fillRect(x + 3, y + 6, 2, 2, color);
  c.fillRect(x + 4, y + 8, 2, 2, color);
}

void drawLetterI(GFXcanvas16& c, int x, int y, uint16_t color) {
  c.fillRect(x, y, 2, 10, color);
}

}
