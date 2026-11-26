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

std::vector<uint8_t> encodeFrame(const std::vector<uint8_t>& indices) {
  constexpr int CLEAR_CODE = 4;
  constexpr int END_CODE = 5;
  constexpr int CODE_BITS = 3;

  BitWriter writer;
  size_t i = 0;
  while (i < indices.size()) {
    writer.write(CLEAR_CODE, CODE_BITS);
    for (int k = 0; k < 2 && i < indices.size(); k++) {
      writer.write(indices[i++], CODE_BITS);
    }
  }
  writer.write(END_CODE, CODE_BITS);
  writer.flush();
  return writer.bytes;
}

}

std::vector<uint8_t> buildTestGif(int width, int height) {
  std::vector<uint8_t> gif;
  const char header[] = "GIF89a";
  gif.insert(gif.end(), header, header + 6);
  put16(gif, width);
  put16(gif, height);
  gif.push_back(0x91);
  gif.push_back(0);
  gif.push_back(0);

  const uint8_t palette[] = {0, 0, 0, 255, 0, 0, 0, 255, 0, 255, 255, 255};
  gif.insert(gif.end(), palette, palette + sizeof(palette));

  const uint8_t loopExtension[] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E',
                                   '2', '.', '0', 0x03, 0x01, 0x00, 0x00, 0x00};
  gif.insert(gif.end(), loopExtension, loopExtension + sizeof(loopExtension));

  for (int f = 0; f < FRAME_COUNT; f++) {
    std::vector<uint8_t> indices(width * height, 0);
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) {
        uint8_t color = 0;
        if (y == 0 || y == height - 1) color = 2;
        if (x >= f * 4 && x < f * 4 + 8 && y >= 3 && y < height - 3) color = 1;
        if (x == 0 && y == 0) color = 3;
        indices[y * width + x] = color;
      }
    }

    gif.push_back(0x21);
    gif.push_back(0xF9);
    gif.push_back(0x04);
    gif.push_back(0x08);
    put16(gif, FRAME_DELAY_CS);
    gif.push_back(0x00);
    gif.push_back(0x00);

    gif.push_back(0x2C);
    put16(gif, 0);
    put16(gif, 0);
    put16(gif, width);
    put16(gif, height);
    gif.push_back(0x00);

    gif.push_back(2);
    appendSubBlocks(gif, encodeFrame(indices));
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

bool runTest() {
  if (!device::connectPanel()) return false;
  std::vector<uint8_t> gif = buildTestGif(device::PANEL_WIDTH, device::PANEL_HEIGHT);
  Serial.printf("Test GIF: %u bytes\n", (unsigned)gif.size());
  bool ok = upload(gif, 0);
  Serial.println(ok ? "GIF upload done" : "GIF upload failed");
  return ok;
}

}