#include "weather_display.h"

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

#include "device_setup.h"
#include "gif_upload.h"
#include "secrets.h"

namespace weather {

bool fetch(Reading& reading) {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure secure;
  secure.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + WEATHER_LATITUDE +
               "&longitude=" + WEATHER_LONGITUDE +
               "&current=temperature_2m,weather_code&hourly=temperature_2m,weather_code"
               "&forecast_days=2&timezone=auto";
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

  Conditions& now = reading.current;
  now.temperature = doc["current"]["temperature_2m"].as<float>();
  now.code = doc["current"]["weather_code"].as<int>();

  const char* nowText = doc["current"]["time"] | "";  // e.g. "2026-11-27T18:45"
  now.hour = -1;
  now.minute = -1;
  if (strlen(nowText) >= 16) {
    now.hour = atoi(nowText + 11);
    now.minute = atoi(nowText + 14);
  }

  reading.hasForecast = false;
  reading.forecast = {0.0f, 0, -1, 0};
  JsonArray times = doc["hourly"]["time"];
  JsonArray temps = doc["hourly"]["temperature_2m"];
  JsonArray codes = doc["hourly"]["weather_code"];
  for (size_t i = 0; i < times.size(); i++) {
    const char* t = times[i] | "";
    if (strncmp(t, nowText, 13) != 0) continue;  // match date and hour of "now"

    size_t target = i + FORECAST_HOURS;
    const char* targetTime = target < times.size() ? (times[target] | "") : "";
    if (target < temps.size() && target < codes.size() && strlen(targetTime) >= 13 &&
        !temps[target].isNull() && !codes[target].isNull()) {
      reading.forecast.temperature = temps[target].as<float>();
      reading.forecast.code = codes[target].as<int>();
      reading.forecast.hour = atoi(targetTime + 11);
      reading.forecast.minute = 0;
      reading.hasForecast = true;
    }
    break;
  }
  Serial.printf("Now %.1f code %d at %02d:%02d, forecast %s\n", now.temperature, now.code,
                now.hour, now.minute, reading.hasForecast ? "ok" : "missing");
  if (reading.hasForecast)
    Serial.printf("Forecast: %.1f, code %d, time %02d:%02d\n",
                reading.forecast.temperature, reading.forecast.code, reading.forecast.hour, reading.forecast.minute);

  return true;
}

namespace {

std::vector<uint8_t> buildGif(const Conditions& conditions, Page page) {
  std::vector<gif_upload::Frame> frames;
  GFXcanvas16& canvas = device::canvas();
  for (int phase = 0; phase < ANIMATION_FRAMES; phase++) {
    render(canvas, conditions, phase, page);
    const uint16_t* pixels = canvas.getBuffer();
    frames.emplace_back(pixels, pixels + device::PANEL_WIDTH * device::PANEL_HEIGHT);
  }
  return gif_upload::encode(frames, device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS);
}

}  // namespace

bool update(uint8_t slot, uint8_t forecastSlot) {
  Reading reading;
  if (!fetch(reading)) return false;

  std::vector<uint8_t> currentGif = buildGif(reading.current, Page::Current);
  std::vector<uint8_t> forecastGif;
  if (reading.hasForecast) forecastGif = buildGif(reading.forecast, Page::Forecast);
  if (currentGif.empty() || (reading.hasForecast && forecastGif.empty())) return false;
  Serial.printf("GIF sizes: current %u, forecast %u bytes\n",
                (unsigned)currentGif.size(), (unsigned)forecastGif.size());

  if (!device::connectPanel()) return false;
  if (!gif_upload::upload(currentGif, slot)) {
    Serial.println("Current GIF failed");
    return false;
  }
  if (forecastGif.empty()) {
    Serial.println("No forecast available");
    return false;
  }
  bool ok = gif_upload::upload(forecastGif, forecastSlot);
  Serial.println(ok ? "Animation ok" : "Forecast GIF failed");
  return ok;
}

}  // namespace weather