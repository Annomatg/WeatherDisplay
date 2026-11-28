#pragma once

#include <Adafruit_GFX.h>

// Small hardware-free pixel fonts for the 64x16 panel (shared by firmware and PC preview).
namespace pixel_font {

// 3x5 uppercase letters, digits and a few symbols.
constexpr int SMALL_HEIGHT = 5;
constexpr int SMALL_ADVANCE = 4;

// 6x10 seven-segment style digits with 2 px thick strokes.
constexpr int DIGIT_WIDTH = 6;
constexpr int DIGIT_HEIGHT = 10;
constexpr int DIGIT_ADVANCE = 7;
constexpr int COLON_WIDTH = 4;

int smallTextWidth(const char* text);
void drawSmallText(GFXcanvas16& c, int x, int y, const char* text, uint16_t color);

void drawDigit(GFXcanvas16& c, int x, int y, char digit, uint16_t color);
void drawColon(GFXcanvas16& c, int x, int y, uint16_t color);
void drawDegree(GFXcanvas16& c, int x, int y, uint16_t color);  // 3x3 ring
void drawLetterC(GFXcanvas16& c, int x, int y, uint16_t color);  // 6x10, same style as digits
void drawLetterK(GFXcanvas16& c, int x, int y, uint16_t color);       // 6x10
void drawLetterX(GFXcanvas16& c, int x, int y, uint16_t color);       // 6x10
void drawQuestionMark(GFXcanvas16& c, int x, int y, uint16_t color);  // 6x10
void drawPlus(GFXcanvas16& c, int x, int y, uint16_t color);          // 6x10
void drawDash(GFXcanvas16& c, int x, int y, uint16_t color);          // 6x10
void drawLetterF(GFXcanvas16& c, int x, int y, uint16_t color);       // 6x10
void drawLetterR(GFXcanvas16& c, int x, int y, uint16_t color);       // 6x10
void drawLetterE(GFXcanvas16& c, int x, int y, uint16_t color);       // 6x10
void drawLetterI(GFXcanvas16& c, int x, int y, uint16_t color);       // 2x10
constexpr int LETTER_I_WIDTH = 2;
}
