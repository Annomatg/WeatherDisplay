#include "weather_display.h"

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

#include "device_setup.h"
#include "secrets.h"

namespace weather {

namespace {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COLOR_SUN = rgb565(255, 200, 0);
constexpr uint16_t COLOR_CLOUD = rgb565(170, 180, 190);
constexpr uint16_t COLOR_RAIN = rgb565(40, 120, 255);
constexpr uint16_t COLOR_SNOW = rgb565(255, 255, 255);
constexpr uint16_t COLOR_TEXT = rgb565(255, 255, 255);
constexpr uint16_t COLOR_FOG = rgb565(120, 130, 140);

void drawCloud(GFXcanvas16& c, int x, int y) {
  c.fillCircle(x + 5, y + 7, 4, COLOR_CLOUD);
  c.fillCircle(x + 10, y + 5, 5, COLOR_CLOUD);
  c.fillCircle(x + 13, y + 8, 3, COLOR_CLOUD);
  c.fillRect(x + 4, y + 8, 10, 3, COLOR_CLOUD);
}

void drawSun(GFXcanvas16& c, int x, int y) {
  c.fillCircle(x + 8, y + 8, 4, COLOR_SUN);
  c.drawLine(x + 8, y, x + 8, y + 1, COLOR_SUN);
  c.drawLine(x + 8, y + 14, x + 8, y + 15, COLOR_SUN);
  c.drawLine(x, y + 8, x + 1, y + 8, COLOR_SUN);
  c.drawLine(x + 14, y + 8, x + 15, y + 8, COLOR_SUN);
  c.drawPixel(x + 2, y + 2, COLOR_SUN);
  c.drawPixel(x + 13, y + 2, COLOR_SUN);
  c.drawPixel(x + 2, y + 13, COLOR_SUN);
  c.drawPixel(x + 13, y + 13, COLOR_SUN);
}

void drawIcon(GFXcanvas16& c, int code, int x, int y) {
  if (code == 0) {
    drawSun(c, x, y);
  } else if (code <= 3) {
    c.fillCircle(x + 5, y + 5, 3, COLOR_SUN);
    drawCloud(c, x, y + 3);
  } else if (code == 45 || code == 48) {
    for (int row = 3; row < 14; row += 3) c.drawFastHLine(x + 1, y + row, 14, COLOR_FOG);
  } else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
    drawCloud(c, x, y);
    for (int i = 0; i < 3; i++) c.drawLine(x + 4 + i * 4, y + 12, x + 3 + i * 4, y + 15, COLOR_RAIN);
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    drawCloud(c, x, y);
    for (int i = 0; i < 3; i++) c.drawPixel(x + 4 + i * 4, y + 13 + (i % 2), COLOR_SNOW);
  } else if (code >= 95) {
    drawCloud(c, x, y);
    c.drawLine(x + 9, y + 11, x + 6, y + 14, COLOR_SUN);
    c.drawLine(x + 6, y + 14, x + 10, y + 14, COLOR_SUN);
    c.drawLine(x + 10, y + 14, x + 7, y + 15, COLOR_SUN);
  } else {
    drawCloud(c, x, y + 2);
  }
}

void drawTemperature(GFXcanvas16& c, float temperature) {
  float rounded = roundf(temperature * 10.0f) / 10.0f + 0.0f;
  char text[12];
  if (fabsf(rounded) < 10.0f) {
    snprintf(text, sizeof(text), "%.1f", rounded);
  } else {
    snprintf(text, sizeof(text), "%d", (int)lroundf(rounded));
  }

  c.setTextColor(COLOR_TEXT);
  c.setTextWrap(false);
  int x = 18;
  for (const char* p = text; *p; p++) {
    if (*p == '.') {
      c.fillRect(x, 12, 2, 2, COLOR_TEXT);
      x += 4;
    } else if (*p == '-') {
      c.fillRect(x, 7, 6, 2, COLOR_TEXT);
      x += 8;
    } else {
      c.setTextSize(2);
      c.setCursor(x, 1);
      c.print(*p);
      x += 12;
    }
  }
  c.setTextSize(1);
  c.setCursor(x + 1, 1);
  c.print("C");
}

}

bool fetch(Reading& reading) {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure secure;
  secure.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + WEATHER_LATITUDE +
               "&longitude=" + WEATHER_LONGITUDE +
               "&current=temperature_2m,weather_code&timezone=auto";
  if (!http.begin(secure, url)) return false;
  http.setTimeout(10000);

  int status = http.GET();
  if (status != 200) {
    Serial.printf("HTTP status %d (%s)\n", status, HTTPClient::errorToString(status).c_str());
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.printf("JSON error: %s\n", err.c_str());
    return false;
  }

  reading.temperature = doc["current"]["temperature_2m"].as<float>();
  reading.code = doc["current"]["weather_code"].as<int>();
  Serial.printf("Temperature %.1f, code %d\n", reading.temperature, reading.code);
  return true;
}

void render(GFXcanvas16& canvas, const Reading& reading) {
  canvas.fillScreen(0);
  drawIcon(canvas, reading.code, 0, 0);
  drawTemperature(canvas, reading.temperature);
}

bool update() {
  Reading reading;
  if (!fetch(reading)) return false;
  render(device::canvas(), reading);
  if (!device::connectPanel()) return false;
  bool ok = device::showCanvas();
  Serial.println(ok ? "Frame ok" : "Frame failed");
  return ok;
}

}