#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <Adafruit_GFX.h>
#include "secrets.h"

static const char* LATITUDE = "51.43";
static const char* LONGITUDE = "6.88";
static const uint32_t UPDATE_INTERVAL_MS = 10UL * 60UL * 1000UL;

static const char* UUID_WRITE  = "0000fa02-0000-1000-8000-00805f9b34fb";
static const char* UUID_NOTIFY = "0000fa03-0000-1000-8000-00805f9b34fb";

static const int WIDTH = 64;
static const int HEIGHT = 16;
static const size_t FRAME_BYTES = WIDTH * HEIGHT * 3;

NimBLEClient* client = nullptr;
NimBLERemoteCharacteristic* writeChar = nullptr;
volatile int lastAck = -1;
GFXcanvas16 canvas(WIDTH, HEIGHT);
uint32_t lastUpdate = 0;
bool firstRun = true;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

const uint16_t COLOR_SUN = rgb565(255, 200, 0);
const uint16_t COLOR_CLOUD = rgb565(170, 180, 190);
const uint16_t COLOR_RAIN = rgb565(40, 120, 255);
const uint16_t COLOR_SNOW = rgb565(255, 255, 255);
const uint16_t COLOR_TEXT = rgb565(255, 255, 255);
const uint16_t COLOR_FOG = rgb565(120, 130, 140);

void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  if (len == 5 && data[0] == 0x05) lastAck = data[4];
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

bool sendCanvas() {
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

  const uint16_t* pixels = canvas.getBuffer();
  for (int i = 0; i < WIDTH * HEIGHT; i++) {
    uint16_t c = pixels[i];
    packet[9 + i * 3]     = ((c >> 11) & 0x1F) * 255 / 31;
    packet[9 + i * 3 + 1] = ((c >> 5) & 0x3F) * 255 / 63;
    packet[9 + i * 3 + 2] = (c & 0x1F) * 255 / 31;
  }

  lastAck = -1;
  bool ok = writeChunked(packet.data(), packet.size());
  return ok && waitForAck(2000) && lastAck == 1;
}

bool connectToPanel() {
  if (client && client->isConnected()) return true;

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

  if (!client) client = NimBLEDevice::createClient();
  if (!client->connect(target)) {
    Serial.println("Connection failed");
    return false;
  }

  NimBLERemoteCharacteristic* notifyChar = nullptr;
  writeChar = nullptr;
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

  sendSimple({0x08, 0x00, 0x01, 0x80, 12, 0, 0, 0x00});
  sendSimple({0x05, 0x00, 0x04, 0x80, 50});
  sendSimple({0x05, 0x00, 0x04, 0x01, 0x01});
  Serial.println("Panel connected");
  return true;
}

void drawCloud(int x, int y) {
  canvas.fillCircle(x + 5, y + 7, 4, COLOR_CLOUD);
  canvas.fillCircle(x + 10, y + 5, 5, COLOR_CLOUD);
  canvas.fillCircle(x + 13, y + 8, 3, COLOR_CLOUD);
  canvas.fillRect(x + 4, y + 8, 10, 3, COLOR_CLOUD);
}

void drawSun(int x, int y) {
  canvas.fillCircle(x + 8, y + 8, 4, COLOR_SUN);
  canvas.drawLine(x + 8, y, x + 8, y + 1, COLOR_SUN);
  canvas.drawLine(x + 8, y + 14, x + 8, y + 15, COLOR_SUN);
  canvas.drawLine(x, y + 8, x + 1, y + 8, COLOR_SUN);
  canvas.drawLine(x + 14, y + 8, x + 15, y + 8, COLOR_SUN);
  canvas.drawPixel(x + 2, y + 2, COLOR_SUN);
  canvas.drawPixel(x + 13, y + 2, COLOR_SUN);
  canvas.drawPixel(x + 2, y + 13, COLOR_SUN);
  canvas.drawPixel(x + 13, y + 13, COLOR_SUN);
}

void drawIcon(int code, int x, int y) {
  if (code == 0) {
    drawSun(x, y);
  } else if (code <= 3) {
    canvas.fillCircle(x + 5, y + 5, 3, COLOR_SUN);
    drawCloud(x, y + 3);
  } else if (code == 45 || code == 48) {
    for (int row = 3; row < 14; row += 3) canvas.drawFastHLine(x + 1, y + row, 14, COLOR_FOG);
  } else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
    drawCloud(x, y);
    for (int i = 0; i < 3; i++) canvas.drawLine(x + 4 + i * 4, y + 12, x + 3 + i * 4, y + 15, COLOR_RAIN);
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    drawCloud(x, y);
    for (int i = 0; i < 3; i++) canvas.drawPixel(x + 4 + i * 4, y + 13 + (i % 2), COLOR_SNOW);
  } else if (code >= 95) {
    drawCloud(x, y);
    canvas.drawLine(x + 9, y + 11, x + 6, y + 14, COLOR_SUN);
    canvas.drawLine(x + 6, y + 14, x + 10, y + 14, COLOR_SUN);
    canvas.drawLine(x + 10, y + 14, x + 7, y + 15, COLOR_SUN);
  } else {
    drawCloud(x, y + 2);
  }
}

void drawTemperature(float temperature) {
  float rounded = roundf(temperature * 10.0f) / 10.0f + 0.0f;
  char text[12];
  if (fabsf(rounded) < 10.0f) {
    snprintf(text, sizeof(text), "%.1f", rounded);
  } else {
    snprintf(text, sizeof(text), "%d", (int)lroundf(rounded));
  }

  canvas.setTextColor(COLOR_TEXT);
  canvas.setTextWrap(false);
  int x = 18;
  for (const char* p = text; *p; p++) {
    if (*p == '.') {
      canvas.fillRect(x, 12, 2, 2, COLOR_TEXT);
      x += 4;
    } else if (*p == '-') {
      canvas.fillRect(x, 7, 6, 2, COLOR_TEXT);
      x += 8;
    } else {
      canvas.setTextSize(2);
      canvas.setCursor(x, 1);
      canvas.print(*p);
      x += 12;
    }
  }
  canvas.setTextSize(1);
  canvas.setCursor(x + 1, 1);
  canvas.print("C");
}

void render(float temperature, int weatherCode) {
  canvas.fillScreen(0);
  drawIcon(weatherCode, 0, 0);
  drawTemperature(temperature);
}

bool fetchWeather(float& temperature, int& weatherCode) {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure secure;
  secure.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + LATITUDE +
               "&longitude=" + LONGITUDE +
               "&current=temperature_2m,weather_code&timezone=auto";
  if (!http.begin(secure, url)) return false;
  int status = http.GET();
  if (status != 200) {
    Serial.printf("HTTP status %d (%s)\n", status, HTTPClient::errorToString(status).c_str());
    Serial.printf("Free heap %lu, largest block %lu\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();
  Serial.println(payload);

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.printf("JSON error: %s\n", err.c_str());
    return false;
  }

  temperature = doc["current"]["temperature_2m"].as<float>();
  weatherCode = doc["current"]["weather_code"].as<int>();
  Serial.printf("Temperature %.1f, code %d\n", temperature, weatherCode);
  return true;
}

void updateDisplay() {
  float temperature = 0;
  int weatherCode = 0;
  if (!fetchWeather(temperature, weatherCode)) return;
  render(temperature, weatherCode);
  if (!connectToPanel()) return;
  Serial.println(sendCanvas() ? "Frame ok" : "Frame failed");
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) delay(250);
  Serial.println(WiFi.status() == WL_CONNECTED ? "WiFi connected" : "WiFi failed");
  NimBLEDevice::init("");
  NimBLEDevice::setMTU(512);
}

void loop() {
  if (firstRun || millis() - lastUpdate >= UPDATE_INTERVAL_MS) {
    firstRun = false;
    lastUpdate = millis();
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
    updateDisplay();
  }
  delay(1000);
}