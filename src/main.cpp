#include <Arduino.h>
#include <time.h>

#include "device_setup.h"
#include "school_display.h"
#include "secrets.h"
#include "untis_client.h"
#include "weather_display.h"

constexpr uint32_t WEATHER_INTERVAL_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t SCHOOL_INTERVAL_MS = 20UL * 60UL * 1000UL;
constexpr uint32_t RETRY_INTERVAL_MS = 30UL * 1000UL;

constexpr uint8_t SLOT_WEATHER = 0;
constexpr uint8_t SLOT_RONJA = 1;
constexpr uint8_t SLOT_MADITA = 2;

untis::Account ronja("ronja", RONJA_HOST, RONJA_SCHOOL, RONJA_USER, RONJA_SECRET);
#ifdef MADITA_USER
untis::Account madita("madita", MADITA_HOST, MADITA_SCHOOL, MADITA_USER, MADITA_SECRET);
#endif

bool runWeather() {
  return weather::update();
}

bool runRonja() {
  return school::update(ronja, 'R', school::COLOR_RONJA, SLOT_RONJA);
}

#ifdef MADITA_USER
bool runMadita() {
  return school::update(madita, 'M', school::COLOR_MADITA, SLOT_MADITA);
}
#endif

struct Job {
  const char* name;
  uint32_t interval;
  uint32_t nextRun;
  bool (*run)();
};

Job jobs[] = {
    //{"weather", WEATHER_INTERVAL_MS, 0, runWeather},
    {"ronja", SCHOOL_INTERVAL_MS, 0, runRonja},
#ifdef MADITA_USER
    {"madita", SCHOOL_INTERVAL_MS, 0, runMadita},
#endif
};

void syncTime() {
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
  uint32_t start = millis();
  while (!untis::timeValid() && millis() - start < 15000) delay(250);
  Serial.println(untis::timeValid() ? "NTP ok" : "NTP Timeout");
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  device::connectWifi();
  syncTime();
  device::initBluetooth();
}

void loop() {
  uint32_t now = millis();
  for (Job& job : jobs) {
    if ((int32_t)(now - job.nextRun) >= 0) {
      bool ok = device::ensureWifi() && job.run();
      Serial.printf("[job] %s %s\n", job.name, ok ? "ok" : "fehlgeschlagen");
      job.nextRun = millis() + (ok ? job.interval : RETRY_INTERVAL_MS);
      break;  // pro Durchlauf nur ein Job (Heap schonen)
    }
  }
  delay(1000);
}
