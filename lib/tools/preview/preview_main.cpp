#include <Arduino.h>
#include <Adafruit_GFX.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "gif_encoder.h"
#include "weather_render.h"

namespace {

constexpr int PANEL_WIDTH = 64;
constexpr int PANEL_HEIGHT = 16;
constexpr int SCALE = 4;
constexpr int GAP = 2;

struct TestCase {
  const char* name;
  weather::Reading reading;
};

const TestCase TEST_CASES[] = {
    {"clear_21_5", {21.5f, 0}},
    {"partly_9_4", {9.4f, 2}},
    {"fog_minus3", {-3.0f, 45}},
    {"rain_7", {7.0f, 61}},
    {"snow_minus12", {-12.3f, 73}},
    {"thunder_18", {18.0f, 95}},
};

struct Rgb {
  uint8_t r, g, b;
};

Rgb toRgb(uint16_t c) {
  return {static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31),
          static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63),
          static_cast<uint8_t>((c & 0x1F) * 255 / 31)};
}

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
  }
  return ~crc;
}

void putBe32(std::vector<uint8_t>& out, uint32_t v) {
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back((v >> shift) & 0xFF);
}

void appendChunk(std::vector<uint8_t>& png, const char* type, const std::vector<uint8_t>& data) {
  putBe32(png, static_cast<uint32_t>(data.size()));
  std::vector<uint8_t> body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  png.insert(png.end(), body.begin(), body.end());
  putBe32(png, crc32(body.data(), body.size()));
}

// Writes an uncompressed RGB PNG (stored deflate blocks), no external library needed.
bool writePng(const std::string& path, int width, int height, const std::vector<Rgb>& pixels) {
  std::vector<uint8_t> raw;
  for (int y = 0; y < height; y++) {
    raw.push_back(0);
    for (int x = 0; x < width; x++) {
      const Rgb& p = pixels[y * width + x];
      raw.push_back(p.r);
      raw.push_back(p.g);
      raw.push_back(p.b);
    }
  }

  std::vector<uint8_t> z = {0x78, 0x01};
  size_t pos = 0;
  while (pos < raw.size()) {
    size_t n = std::min<size_t>(65535, raw.size() - pos);
    bool last = pos + n >= raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(n & 0xFF);
    z.push_back(n >> 8);
    z.push_back(~n & 0xFF);
    z.push_back((~n >> 8) & 0xFF);
    z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
    pos += n;
  }
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) {
    a = (a + v) % 65521;
    b = (b + a) % 65521;
  }
  putBe32(z, (b << 16) | a);

  std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  std::vector<uint8_t> ihdr;
  putBe32(ihdr, width);
  putBe32(ihdr, height);
  ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
  appendChunk(png, "IHDR", ihdr);
  appendChunk(png, "IDAT", z);
  appendChunk(png, "IEND", {});

  std::ofstream file(path, std::ios::binary);
  if (!file) return false;
  file.write(reinterpret_cast<const char*>(png.data()), png.size());
  return file.good();
}

bool writeFile(const std::string& path, const std::vector<uint8_t>& data) {
  std::ofstream file(path, std::ios::binary);
  if (!file) return false;
  file.write(reinterpret_cast<const char*>(data.data()), data.size());
  return file.good();
}

}  // namespace

int main(int argc, char** argv) {
  const std::filesystem::path outDir = argc > 1 ? argv[1] : "preview_out";
  std::filesystem::create_directories(outDir);

  const int cases = sizeof(TEST_CASES) / sizeof(TEST_CASES[0]);
  const int cellW = PANEL_WIDTH * SCALE + GAP;
  const int cellH = PANEL_HEIGHT * SCALE + GAP;
  const int sheetW = cellW * weather::ANIMATION_FRAMES;
  const int sheetH = cellH * cases;
  std::vector<Rgb> sheet(sheetW * sheetH, Rgb{40, 40, 40});

  GFXcanvas16 canvas(PANEL_WIDTH, PANEL_HEIGHT);
  int failures = 0;

  for (int row = 0; row < cases; row++) {
    const TestCase& test = TEST_CASES[row];
    std::vector<gif_upload::Frame> frames;

    for (int phase = 0; phase < weather::ANIMATION_FRAMES; phase++) {
      weather::render(canvas, test.reading, phase);
      const uint16_t* pixels = canvas.getBuffer();
      frames.emplace_back(pixels, pixels + PANEL_WIDTH * PANEL_HEIGHT);

      for (int y = 0; y < PANEL_HEIGHT * SCALE; y++) {
        for (int x = 0; x < PANEL_WIDTH * SCALE; x++) {
          Rgb color = toRgb(pixels[(y / SCALE) * PANEL_WIDTH + (x / SCALE)]);
          sheet[(row * cellH + y) * sheetW + phase * cellW + x] = color;
        }
      }
    }

    std::vector<uint8_t> gif =
        gif_upload::encode(frames, PANEL_WIDTH, PANEL_HEIGHT, weather::FRAME_DELAY_CS);
    if (gif.empty()) {
      std::cout << "[FAIL] " << test.name << ": GIF encoding failed\n";
      failures++;
      continue;
    }
    writeFile((outDir / (std::string(test.name) + ".gif")).string(), gif);
    std::cout << "[ok]   " << test.name << ": " << gif.size() << " bytes\n";
  }

  const std::string sheetPath = (outDir / "contact_sheet.png").string();
  if (!writePng(sheetPath, sheetW, sheetH, sheet)) {
    std::cout << "[FAIL] could not write " << sheetPath << "\n";
    failures++;
  }

  std::cout << "Output: " << std::filesystem::absolute(outDir).string() << "\n";
  return failures == 0 ? 0 : 1;
}