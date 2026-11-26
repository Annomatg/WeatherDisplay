#include <Arduino.h>

#include "device_setup.h"
#include "weather_display.h"

constexpr uint32_t UPDATE_INTERVAL_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t RETRY_INTERVAL_MS = 30UL * 1000UL;

uint32_t nextUpdate = 0;

void setup() {
  Serial.begin(115200);
  delay(3000);
  device::connectWifi();
  device::initBluetooth();
}

void loop() {
  if (millis() >= nextUpdate) {
    bool ok = device::ensureWifi() && weather::update();
    nextUpdate = millis() + (ok ? UPDATE_INTERVAL_MS : RETRY_INTERVAL_MS);
  }
  delay(1000);
}