#include "gif_upload.h"

#include "device_setup.h"

namespace gif_upload {

namespace {

constexpr size_t WINDOW_SIZE = 12 * 1024;
constexpr int FRAME_COUNT = 16;
constexpr uint16_t FRAME_DELAY_CS = 10;

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
    }
  }
  return ~crc;
}

void put16(std::vector<uint8_t>& out, uint16_t value) {
  out.push_back(value & 0xFF);
  out.push_back(value >> 8);
}

void put32(std::vector<uint8_t>& out, uint32_t value) {
  for (int i = 0; i < 4; i++) out.push_back((value >> (8 * i)) & 0xFF);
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
    size_t n = min((size_t)255, data.size() - pos);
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

}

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
        Serial.println("Too many colors for GIF palette");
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

bool upload(const std::vector<uint8_t>& gif, uint8_t slot) {
  uint32_t total = gif.size();
  uint32_t crc = crc32(gif.data(), total);
  size_t pos = 0;
  int window = 0;

  while (pos < total) {
    size_t n = min(WINDOW_SIZE, (size_t)total - pos);

    std::vector<uint8_t> frame;
    frame.push_back(0x03);
    frame.push_back(0x00);
    frame.push_back(window == 0 ? 0x00 : 0x02);
    put32(frame, total);
    put32(frame, crc);
    frame.push_back(0x02);
    frame.push_back(slot);
    frame.insert(frame.end(), gif.begin() + pos, gif.begin() + pos + n);

    std::vector<uint8_t> message;
    put16(message, frame.size() + 2);
    message.insert(message.end(), frame.begin(), frame.end());

    device::resetAck();
    if (!device::writeRaw(message.data(), message.size())) {
      Serial.println("GIF write failed");
      return false;
    }
    int ack = device::waitAck(5000);
    Serial.printf("Window %d: %u bytes, ack %d, type %02X\n", window, (unsigned)n, ack, device::lastAckType());
    if (ack < 0) return false;

    pos += n;
    window++;
  }
  return true;
}

}