#include <Arduino.h>
#include <NimBLEDevice.h>
#include "secrets.h"

static const char* UUID_WRITE  = "0000fa02-0000-1000-8000-00805f9b34fb";
static const char* UUID_NOTIFY = "0000fa03-0000-1000-8000-00805f9b34fb";

static const int WIDTH = 64;
static const int HEIGHT = 16;
static const size_t FRAME_BYTES = WIDTH * HEIGHT * 3;

NimBLEClient* client = nullptr;
NimBLERemoteCharacteristic* writeChar = nullptr;
volatile int lastAck = -1;
uint8_t framebuffer[FRAME_BYTES];

void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  if (len == 5 && data[0] == 0x05) lastAck = data[4];
  Serial.print("Notify: ");
  for (size_t i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
  Serial.println();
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

bool sendFrame() {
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
  memcpy(packet.data() + 9, framebuffer, FRAME_BYTES);
  lastAck = -1;
  bool ok = writeChunked(packet.data(), packet.size());
  return ok && waitForAck(2000) && lastAck == 1;
}

void setPixel(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
  size_t i = (y * WIDTH + x) * 3;
  framebuffer[i] = r;
  framebuffer[i + 1] = g;
  framebuffer[i + 2] = b;
}

void drawTestPattern() {
  memset(framebuffer, 0, FRAME_BYTES);
  for (int x = 0; x < WIDTH; x++) {
    setPixel(x, 0, 255, 255, 255);
    setPixel(x, HEIGHT - 1, 255, 255, 255);
  }
  for (int y = 0; y < HEIGHT; y++) {
    setPixel(0, y, 255, 255, 255);
    setPixel(WIDTH - 1, y, 255, 255, 255);
  }
  for (int i = 0; i < HEIGHT; i++) setPixel(i, i, 255, 0, 0);
  for (int x = 20; x < 60; x++) setPixel(x, 8, (x - 20) * 6, 255 - (x - 20) * 6, 128);
}

bool connectToPanel() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  NimBLEScanResults results = scan->getResults(5000, false);

  const NimBLEAdvertisedDevice* target = nullptr;
  for (int i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* device = results.getDevice(i);
    if (device->getName().rfind("LED_BLE_", 0) == 0) {
      target = device;
      break;
    }
  }
  if (!target) {
    Serial.println("Panel not found");
    return false;
  }

  client = NimBLEDevice::createClient();
  if (!client->connect(target)) {
    Serial.println("Connection failed");
    return false;
  }
  Serial.printf("Connected, MTU %u\n", client->getMTU());

  NimBLERemoteCharacteristic* notifyChar = nullptr;
  for (auto* service : client->getServices(true)) {
    for (auto* characteristic : service->getCharacteristics(true)) {
      if (characteristic->getUUID() == NimBLEUUID(UUID_WRITE))  writeChar = characteristic;
      if (characteristic->getUUID() == NimBLEUUID(UUID_NOTIFY)) notifyChar = characteristic;
    }
  }
  if (!writeChar || !notifyChar) {
    Serial.println("Characteristics not found");
    return false;
  }
  notifyChar->subscribe(true, onNotify);
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  NimBLEDevice::init("");
  NimBLEDevice::setMTU(512);
  if (!connectToPanel()) return;

  sendSimple({0x08, 0x00, 0x01, 0x80, 12, 0, 0, 0x00});
  sendSimple({0x05, 0x00, 0x04, 0x80, 50});
  sendSimple({0x05, 0x00, 0x04, 0x01, 0x01});

  drawTestPattern();
  uint32_t start = millis();
  bool ok = sendFrame();
  Serial.printf("Frame %s in %lu ms\n", ok ? "ok" : "FAILED", millis() - start);
}

void loop() {
  delay(1000);
}