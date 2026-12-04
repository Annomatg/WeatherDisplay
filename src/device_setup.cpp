#include "device_setup.h"

#include <WiFi.h>
#include <NimBLEDevice.h>

#include "secrets.h"
#include "log.h"

namespace device {

namespace {

const char* UUID_WRITE = "0000fa02-0000-1000-8000-00805f9b34fb";
const char* UUID_NOTIFY = "0000fa03-0000-1000-8000-00805f9b34fb";
constexpr size_t FRAME_BYTES = PANEL_WIDTH * PANEL_HEIGHT * 3;

NimBLEClient* client = nullptr;
NimBLERemoteCharacteristic* writeChar = nullptr;
volatile int lastAck = -1;
volatile uint8_t lastType = 0;

GFXcanvas16 panelCanvas(PANEL_WIDTH, PANEL_HEIGHT);

void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  LOG_PRINT("Notify: ");
  for (size_t i = 0; i < len; i++) LOG_PRINTF("%02X ", data[i]);
  LOG_PRINTLN();
  if (len == 5 && data[0] == 0x05) {
    lastType = data[2];
    lastAck = data[4];
  }
}

bool waitForAck(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (lastAck < 0 && millis() - start < timeoutMs) delay(1);
  return lastAck >= 0;
}

bool writeChunked(const uint8_t* data, size_t len) {
  size_t chunk = client->getMTU() - 3;
  if (chunk > 509) chunk = 509;
  for (size_t offset = 0; offset < len; offset += chunk) {
    size_t n = min(chunk, len - offset);
    if (!writeChar->writeValue(data + offset, n, true)) return false;
  }
  return true;
}

bool sendSimple(std::initializer_list<uint8_t> bytes) {
  std::vector<uint8_t> packet(bytes);
  lastAck = -1;
  bool ok = writeChunked(packet.data(), packet.size());
  waitForAck(1000);
  return ok;
}

}

bool connectWifi(uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_PS_MIN_MODEM);  // radio sleeps between beacons
  WiFi.setAutoReconnect(true);

  for (int attempt = 1; attempt <= 3; attempt++) {
    WiFi.disconnect(true);
    delay(500);
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs / 3) {
      delay(500);
    }
    LOG_PRINTF("WiFi attempt %d, status %d\n", attempt, WiFi.status());
    if (WiFi.status() == WL_CONNECTED) {
      LOG_PRINTF("WiFi connected, IP %s, RSSI %d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
      return true;
    }
  }
  LOG_PRINTLN("WiFi failed");
  return false;
}

bool ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.disconnect();
  return connectWifi(15000);
}

void wifiOff() {
  if (WiFi.getMode() == WIFI_OFF) return;
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

void initBluetooth() {
#ifdef NO_PANEL
  LOG_PRINTLN("NO_PANEL: BLE disabled");
  return;
#endif
  NimBLEDevice::init("");
  NimBLEDevice::setMTU(512);
}

bool connectPanel() {
#ifdef NO_PANEL
  return true;
#endif
  if (client && client->isConnected() && writeChar) return true;

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  NimBLEScanResults results = scan->getResults(5000, false);

  const NimBLEAdvertisedDevice* target = nullptr;
  for (int i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* found = results.getDevice(i);
    if (found->getName().rfind("LED_BLE_", 0) == 0) {
      target = found;
      break;
    }
  }
  if (!target) {
    LOG_PRINTLN("Panel not found");
    return false;
  }

  if (!client) client = NimBLEDevice::createClient();
  if (!client->connect(target)) {
    LOG_PRINTLN("Panel connection failed");
    return false;
  }

  NimBLERemoteCharacteristic* notifyChar = nullptr;
  writeChar = nullptr;
  for (auto* service : client->getServices(true)) {
    for (auto* characteristic : service->getCharacteristics(true)) {
      if (characteristic->getUUID() == NimBLEUUID(UUID_WRITE)) writeChar = characteristic;
      if (characteristic->getUUID() == NimBLEUUID(UUID_NOTIFY)) notifyChar = characteristic;
    }
  }
  if (!writeChar || !notifyChar) {
    LOG_PRINTLN("Panel characteristics not found");
    return false;
  }
  notifyChar->subscribe(true, onNotify);

  sendSimple({0x08, 0x00, 0x01, 0x80, 12, 0, 0, 0x00});
  sendSimple({0x05, 0x00, 0x04, 0x80, 50});
  sendSimple({0x05, 0x00, 0x04, 0x01, 0x01});
  LOG_PRINTLN("Panel connected");
  return true;
}

void disconnectPanel() {
#ifdef NO_PANEL
  return;
#endif
  if (client && client->isConnected()) client->disconnect();
  writeChar = nullptr;
}

bool writeRaw(const uint8_t* data, size_t len) {
#ifdef NO_PANEL
  LOG_PRINTF("[NO_PANEL] would send %u bytes\n", (unsigned)len);
  lastAck = 3;
  lastType = 3;
  return true;
#endif
  if (!client || !client->isConnected() || !writeChar) return false;
  return writeChunked(data, len);
}

void resetAck() {
  lastAck = -1;
}

int waitAck(uint32_t timeoutMs) {
  waitForAck(timeoutMs);
  return lastAck;
}

uint8_t lastAckType() {
  return lastType;
}

GFXcanvas16& canvas() {
  return panelCanvas;
}

bool showCanvas() {
  if (!writeChar) return false;

  std::vector<uint8_t> packet(9 + FRAME_BYTES);
  uint16_t packetLen = packet.size();
  uint32_t payloadLen = FRAME_BYTES;
  packet[0] = packetLen & 0xFF;
  packet[1] = packetLen >> 8;
  packet[2] = 0x00;
  packet[3] = 0x00;
  packet[4] = 0x00;
  packet[5] = payloadLen & 0xFF;
  packet[6] = (payloadLen >> 8) & 0xFF;
  packet[7] = (payloadLen >> 16) & 0xFF;
  packet[8] = (payloadLen >> 24) & 0xFF;

  const uint16_t* pixels = panelCanvas.getBuffer();
  for (int i = 0; i < PANEL_WIDTH * PANEL_HEIGHT; i++) {
    uint16_t c = pixels[i];
    packet[9 + i * 3] = ((c >> 11) & 0x1F) * 255 / 31;
    packet[9 + i * 3 + 1] = ((c >> 5) & 0x3F) * 255 / 63;
    packet[9 + i * 3 + 2] = (c & 0x1F) * 255 / 31;
  }

  lastAck = -1;
  bool ok = writeChunked(packet.data(), packet.size());
  return ok && waitForAck(2000) && lastAck == 1;
}

}