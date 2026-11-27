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