#include "gif_encoder.h"

#include <algorithm>
#include <stddef.h>
#include <string.h>
#include <utility>
#include "log.h"

#ifdef PREVIEW_BUILD
#include <stdio.h>
#define GIF_LOG(msg) fprintf(stderr, "%s\n", msg)
#else
#include <Arduino.h>
#define GIF_LOG(msg) LOG_PRINTLN(msg)
#endif

namespace gif_upload {

namespace {

void put16(std::vector<uint8_t>& out, uint16_t value) {
  out.push_back(value & 0xFF);
  out.push_back(value >> 8);
}

class BitWriter {
 public:
  std::vector<uint8_t> bytes;

  void write(uint16_t code, int bits) {
    buffer |= (uint32_t)code << count;
    count += bits;
    while (count >= 8) {
      bytes.push_back(buffer & 0xFF);
      buffer >>= 8;
      count -= 8;
    }
  }

  void flush() {
    if (count > 0) {
      bytes.push_back(buffer & 0xFF);
      buffer = 0;
      count = 0;
    }
  }

 private:
  uint32_t buffer = 0;
  int count = 0;
};

void appendSubBlocks(std::vector<uint8_t>& out, const std::vector<uint8_t>& data) {
  size_t pos = 0;
  while (pos < data.size()) {
    size_t n = std::min<size_t>(255, data.size() - pos);
    out.push_back((uint8_t)n);
    out.insert(out.end(), data.begin() + pos, data.begin() + pos + n);
    pos += n;
  }
  out.push_back(0);
}

std::vector<uint8_t> encodeFrame(const std::vector<uint8_t>& indices, int minCodeSize) {
  const int clearCode = 1 << minCodeSize;
  const int endCode = clearCode + 1;
  const int codeBits = minCodeSize + 1;
  const int maxCodes = (1 << codeBits) - (endCode + 1);

  BitWriter writer;
  size_t i = 0;
  while (i < indices.size()) {
    writer.write(clearCode, codeBits);
    for (int k = 0; k < maxCodes && i < indices.size(); k++) {
      writer.write(indices[i++], codeBits);
    }
  }
  writer.write(endCode, codeBits);
  writer.flush();
  return writer.bytes;
}

}  // namespace

std::vector<uint8_t> encode(const std::vector<Frame>& frames, int width, int height, uint16_t delayCs) {
  std::vector<uint16_t> palette;
  std::vector<std::vector<uint8_t>> indexed;

  for (const Frame& frame : frames) {
    std::vector<uint8_t> indices(frame.size());
    for (size_t i = 0; i < frame.size(); i++) {
      size_t k = 0;
      while (k < palette.size() && palette[k] != frame[i]) k++;
      if (k == palette.size()) palette.push_back(frame[i]);
      if (k >= 16) {
        GIF_LOG("Too many colors for GIF palette");
        return {};
      }
      indices[i] = k;
    }
    indexed.push_back(std::move(indices));
  }

  int minCodeSize = 2;
  while ((1 << minCodeSize) < (int)palette.size()) minCodeSize++;

  std::vector<uint8_t> gif;
  const char header[] = "GIF89a";
  gif.insert(gif.end(), header, header + 6);
  put16(gif, width);
  put16(gif, height);
  gif.push_back(0x80 | ((minCodeSize - 1) << 4) | (minCodeSize - 1));
  gif.push_back(0);
  gif.push_back(0);

  for (int i = 0; i < (1 << minCodeSize); i++) {
    if (i < (int)palette.size()) {
      uint16_t c = palette[i];
      gif.push_back(((c >> 11) & 0x1F) * 255 / 31);
      gif.push_back(((c >> 5) & 0x3F) * 255 / 63);
      gif.push_back((c & 0x1F) * 255 / 31);
    } else {
      gif.push_back(0);
      gif.push_back(0);
      gif.push_back(0);
    }
  }

  const uint8_t loopExtension[] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E',
                                   '2', '.', '0', 0x03, 0x01, 0x00, 0x00, 0x00};
  gif.insert(gif.end(), loopExtension, loopExtension + sizeof(loopExtension));

  for (const auto& indices : indexed) {
    gif.push_back(0x21);
    gif.push_back(0xF9);
    gif.push_back(0x04);
    gif.push_back(0x08);
    put16(gif, delayCs);
    gif.push_back(0x00);
    gif.push_back(0x00);

    gif.push_back(0x2C);
    put16(gif, 0);
    put16(gif, 0);
    put16(gif, width);
    put16(gif, height);
    gif.push_back(0x00);

    gif.push_back(minCodeSize);
    appendSubBlocks(gif, encodeFrame(indices, minCodeSize));
  }
  gif.push_back(0x3B);
  return gif;
}

namespace {

constexpr int STREAM_MIN_CODE_SIZE = 4;
constexpr size_t STREAM_PALETTE_SIZE = 16;
constexpr size_t STREAM_HEADER_SIZE = 6 + 7 + STREAM_PALETTE_SIZE * 3 + 19;  // 80 bytes

}  // namespace

StreamEncoder::StreamEncoder(int width, int height, uint16_t delayCs, size_t expectedFrames)
    : width_(width), height_(height), delayCs_(delayCs) {
  data_.reserve(STREAM_HEADER_SIZE + expectedFrames * BYTES_PER_FRAME + 1);
  data_.assign(STREAM_HEADER_SIZE, 0);
}

bool StreamEncoder::addFrame(const uint16_t* pixels) {
  if (failed_) return false;

  const size_t count = (size_t)width_ * height_;
  std::vector<uint8_t> indices(count);
  for (size_t i = 0; i < count; i++) {
    size_t k = 0;
    while (k < palette_.size() && palette_[k] != pixels[i]) k++;
    if (k == palette_.size()) {
      if (k >= STREAM_PALETTE_SIZE) {
        GIF_LOG("Too many colors for GIF palette");
        failed_ = true;
        return false;
      }
      palette_.push_back(pixels[i]);
    }
    indices[i] = (uint8_t)k;
  }

  data_.push_back(0x21);
  data_.push_back(0xF9);
  data_.push_back(0x04);
  data_.push_back(0x08);
  put16(data_, delayCs_);
  data_.push_back(0x00);
  data_.push_back(0x00);

  data_.push_back(0x2C);
  put16(data_, 0);
  put16(data_, 0);
  put16(data_, width_);
  put16(data_, height_);
  data_.push_back(0x00);

  data_.push_back(STREAM_MIN_CODE_SIZE);
  appendSubBlocks(data_, encodeFrame(indices, STREAM_MIN_CODE_SIZE));
  return true;
}

std::vector<uint8_t> StreamEncoder::finish() {
  if (failed_) return {};
  data_.push_back(0x3B);

  uint8_t* p = data_.data();
  memcpy(p, "GIF89a", 6);
  p += 6;
  *p++ = width_ & 0xFF;
  *p++ = width_ >> 8;
  *p++ = height_ & 0xFF;
  *p++ = height_ >> 8;
  *p++ = 0x80 | ((STREAM_MIN_CODE_SIZE - 1) << 4) | (STREAM_MIN_CODE_SIZE - 1);
  *p++ = 0;
  *p++ = 0;

  for (size_t i = 0; i < STREAM_PALETTE_SIZE; i++) {
    uint16_t c = i < palette_.size() ? palette_[i] : 0;
    *p++ = ((c >> 11) & 0x1F) * 255 / 31;
    *p++ = ((c >> 5) & 0x3F) * 255 / 63;
    *p++ = (c & 0x1F) * 255 / 31;
  }

  const uint8_t loopExtension[] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E',
                                   '2', '.', '0', 0x03, 0x01, 0x00, 0x00, 0x00};
  memcpy(p, loopExtension, sizeof(loopExtension));
  return std::move(data_);
}

}  // namespace gif_upload