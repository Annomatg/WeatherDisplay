#include <Arduino.h>
#include <NimBLEDevice.h>

static const char* UUID_WRITE  = "0000fa02-0000-1000-8000-00805f9b34fb";
static const char* UUID_NOTIFY = "0000fa03-0000-1000-8000-00805f9b34fb";

NimBLEClient* client = nullptr;
NimBLERemoteCharacteristic* writeChar = nullptr;

void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  Serial.print("Notify: ");
  for (size_t i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
  Serial.println();
}

void sendPacket(std::initializer_list<uint8_t> bytes) {
  std::vector<uint8_t> packet(bytes);
  bool ok = writeChar->writeValue(packet.data(), packet.size(), false);
  Serial.printf("Sent %u bytes -> %s\n", (unsigned)packet.size(), ok ? "ok" : "ERROR");
  delay(150);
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
  Serial.println("Connected");

  NimBLERemoteCharacteristic* notifyChar = nullptr;
  for (auto* service : client->getServices(true)) {
    for (auto* characteristic : service->getCharacteristics(true)) {
      if (characteristic->getUUID() == NimBLEUUID(UUID_WRITE))  writeChar = characteristic;
      if (characteristic->getUUID() == NimBLEUUID(UUID_NOTIFY)) notifyChar = characteristic;
    }
  }
  if (!writeChar) {
    Serial.println("Write characteristic fa02 not found");
    return false;
  }
  if (notifyChar && notifyChar->canNotify()) notifyChar->subscribe(true, onNotify);
  return true;
}

void drawPixel(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b) {
  std::vector<uint8_t> packet = {0x0A, 0x00, 0x05, 0x01, 0x00, r, g, b, x, y};
  writeChar->writeValue(packet.data(), packet.size(), true);
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  NimBLEDevice::init("");
  if (!connectToPanel()) return;

  sendPacket({0x05, 0x00, 0x04, 0x01, 0x01});
  sendPacket({0x05, 0x00, 0x04, 0x80, 50});

  for (uint8_t x = 0; x < 64; x++) {
    drawPixel(x, 0, 255, 0, 0);
    drawPixel(x, 15, 0, 255, 0);
  }
  for (uint8_t y = 0; y < 16; y++) {
    drawPixel(0, y, 0, 0, 255);
    drawPixel(63, y, 255, 255, 0);
  }
  Serial.println("Done");
}

void loop() {
  delay(1000);
}