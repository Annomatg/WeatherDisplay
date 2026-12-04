#include "gif_upload.h"

#include "device_setup.h"
#include "log.h"

// Set to 0 if a job ever needs WiFi after its upload
#define WIFI_OFF_BEFORE_UPLOAD 1

namespace gif_upload {

namespace {

constexpr size_t WINDOW_SIZE = 12 * 1024;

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

}  // namespace

bool upload(const std::vector<uint8_t>& gif, uint8_t slot) {
#if WIFI_OFF_BEFORE_UPLOAD
  device::wifiOff();  // fetch is done, keep WiFi and BLE from transmitting together
#endif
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
      LOG_PRINTLN("GIF write failed");
      return false;
    }
    const bool lastWindow = pos + n >= total;
    int ack = device::waitAck(5000);
#ifdef NO_PANEL
    // Simulate the real panel: partial windows ack 1, final window ack 3
    ack = lastWindow ? 3 : 1;
#endif
    LOG_PRINTF("Window %d: %u bytes, ack %d, type %02X\n", window, (unsigned)n, ack, device::lastAckType());

    if (ack < 0) return false;
    if (!lastWindow && ack != 1) {
      LOG_PRINTLN("[gif] unexpected ack for partial chunk");
      return false;
    }
    
    pos += n;
    window++;
  }
  return true;
}

}  // namespace gif_upload