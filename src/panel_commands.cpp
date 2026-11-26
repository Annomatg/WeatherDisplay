#include "panel_commands.h"

#include <vector>

#include "device_setup.h"

namespace panel {

namespace {

constexpr uint32_t ACK_TIMEOUT_MS = 5000;

bool send(const uint8_t* data, size_t len) {
  if (!device::connectPanel()) return false;
  device::resetAck();
  if (!device::writeRaw(data, len)) return false;
  return device::waitAck(ACK_TIMEOUT_MS) >= 0;
}

}  // namespace

bool clearAll() {
  const uint8_t cmd[] = {0x04, 0x00, 0x03, 0x80};
  return send(cmd, sizeof(cmd));
}

bool deleteSlot(uint8_t slot) {
  const uint8_t cmd[] = {0x07, 0x00, 0x02, 0x01, 0x01, 0x00, slot};
  return send(cmd, sizeof(cmd));
}

bool setProgramList(const uint8_t* slots, uint16_t count) {
  std::vector<uint8_t> cmd;
  const uint16_t len = 6 + count;
  cmd.push_back(len & 0xFF);
  cmd.push_back(len >> 8);
  cmd.push_back(0x08);
  cmd.push_back(0x80);
  cmd.push_back(count & 0xFF);
  cmd.push_back(count >> 8);
  for (uint16_t i = 0; i < count; i++) cmd.push_back(slots[i]);
  return send(cmd.data(), cmd.size());
}

}