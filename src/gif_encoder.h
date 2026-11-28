#pragma once

#include <stdint.h>
#include <vector>

namespace gif_upload {

using Frame = std::vector<uint16_t>;

// Encodes RGB565 frames into a GIF89a. Returns an empty vector on error.
std::vector<uint8_t> encode(const std::vector<Frame>& frames, int width, int height, uint16_t delayCs);

// Incremental encoder, keeps only one frame in memory.
// Uses a fixed 16 color palette (min code size 4).
class StreamEncoder {
 public:
  StreamEncoder(int width, int height, uint16_t delayCs, size_t expectedFrames);
  bool addFrame(const uint16_t* pixels);  // false if more than 16 colors
  std::vector<uint8_t> finish();          // empty on error
  static constexpr size_t BYTES_PER_FRAME = 720;  // worst case estimate

 private:
  int width_;
  int height_;
  uint16_t delayCs_;
  std::vector<uint16_t> palette_;
  std::vector<uint8_t> data_;  // 80 byte header placeholder + frames
  bool failed_ = false;
};

}