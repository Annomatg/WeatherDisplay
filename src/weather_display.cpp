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
               "&current=temperature_2m,weather_code&hourly=temperature_2m"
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

  reading.temperature = doc["current"]["temperature_2m"].as<float>();
  reading.code = doc["current"]["weather_code"].as<int>();

  const char* nowText = doc["current"]["time"] | "";  // e.g. "2026-11-27T18:45"
  reading.hour = -1;
  reading.minute = -1;
  if (strlen(nowText) >= 16) {
    reading.hour = atoi(nowText + 11);
    reading.minute = atoi(nowText + 14);
  }

  reading.hasForecast = false;
  reading.forecastTemperature = 0.0f;
  JsonArray times = doc["hourly"]["time"];
  JsonArray temps = doc["hourly"]["temperature_2m"];
  for (size_t i = 0; i < times.size(); i++) {
    const char* t = times[i] | "";
    if (strncmp(t, nowText, 13) == 0) {  // same date and hour as "now"
      size_t target = i + FORECAST_HOURS;
      if (target < temps.size() && !temps[target].isNull()) {
        reading.forecastTemperature = temps[target].as<float>();
        reading.hasForecast = true;
      }
      break;
    }
  }
  Serial.printf("Temperature %.1f, code %d, time %02d:%02d, forecast %s %.1f\n",
                reading.temperature, reading.code, reading.hour, reading.minute,
                reading.hasForecast ? "ok" : "missing", reading.forecastTemperature);

  return true;
}

bool update(uint8_t slot) {
  Reading reading;
  if (!fetch(reading)) return false;

  std::vector<gif_upload::Frame> frames;
  GFXcanvas16& canvas = device::canvas();
  for (int phase = 0; phase < ANIMATION_FRAMES; phase++) {
    render(canvas, reading, phase);
    const uint16_t* pixels = canvas.getBuffer();
    frames.emplace_back(pixels, pixels + device::PANEL_WIDTH * device::PANEL_HEIGHT);
  }

  std::vector<uint8_t> gif = gif_upload::encode(frames, device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS);
  if (gif.empty()) return false;
  Serial.printf("Animation GIF: %u bytes\n", (unsigned)gif.size());

  if (!device::connectPanel()) return false;
  bool ok = gif_upload::upload(gif, slot);
  Serial.println(ok ? "Animation ok" : "Animation failed");
  return ok;
}

}  // namespace weather