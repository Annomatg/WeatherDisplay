#include <Arduino.h>
#include <time.h>

#include "device_setup.h"
#include "school_display.h"
#include "secrets.h"
#include "untis_client.h"
#include "weather_display.h"
#include "panel_commands.h"
#include "transit_display.h"
#include "transit_render.h"

constexpr uint32_t WEATHER_INTERVAL_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t SCHOOL_INTERVAL_MS = 20UL * 60UL * 1000UL;
constexpr uint32_t RETRY_INTERVAL_MS = 30UL * 1000UL;
constexpr uint32_t TRANSIT_INTERVAL_MS = 2UL * 60UL * 1000UL;

constexpr uint8_t SLOT_WEATHER = 1;
constexpr uint8_t SLOT_RONJA = 2;
constexpr uint8_t SLOT_MADITA = 3;
constexpr uint8_t SLOT_FORECAST = 4;
constexpr uint8_t SLOT_TRAIN = 5;

untis::Account ronja("ronja", RONJA_HOST, RONJA_SCHOOL, RONJA_USER, RONJA_SECRET);
#ifdef MADITA_USER
untis::Account madita("madita", MADITA_HOST, MADITA_SCHOOL, MADITA_USER, MADITA_SECRET);
#endif

bool runWeather() {
  return weather::update(SLOT_WEATHER, SLOT_FORECAST);
}

bool runRonja() {
  return school::update(ronja, 'R', school::COLOR_RONJA, SLOT_RONJA);
}

#ifdef MADITA_USER
bool runMadita() {
  return school::update(madita, 'M', school::COLOR_MADITA, SLOT_MADITA);
}
#endif

const transit::Trip TRAIN_TRIP = {TRANSIT_STOP_MUELHEIM_HBF, "S1", "Solingen", 8, 45,
                                  "S1", transit::COLOR_TRAIN, 7 * 60 + 30, 8 * 60 + 50};

bool runTrain() { return transit::update(TRAIN_TRIP, SLOT_TRAIN); }

struct Job {
  const char* name;
  uint32_t interval;
  uint32_t nextRun;
  bool (*run)();
};

Job jobs[] = {
    {"weather", WEATHER_INTERVAL_MS, 0, runWeather},
    {"ronja", SCHOOL_INTERVAL_MS, 0, runRonja},
    {"train", TRANSIT_INTERVAL_MS, 0, runTrain},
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

#define CLEAR_PANEL_ON_BOOT 0   // nach einem Lauf wieder auf 0 setzen

void setup() {
  Serial.begin(115200);
  delay(3000);
  device::connectWifi();
  syncTime();
  device::initBluetooth();

  #if CLEAR_PANEL_ON_BOOT
  Serial.println(panel::clearAll() ? "Panel cleared" : "Panel clear failed");
  #endif

  const uint8_t program[] = {
    SLOT_WEATHER,
    SLOT_FORECAST,
    SLOT_RONJA,
#ifdef MADITA_USER
    SLOT_MADITA,
#endif
    SLOT_TRAIN,
  };
  Serial.println(panel::setProgramList(program, sizeof(program)) ? "programlist ok"
                                                              : "programlist failed");
}

void loop() {
  uint32_t now = millis();
  for (Job& job : jobs) {
    if ((int32_t)(now - job.nextRun) >= 0) {
      bool ok = device::ensureWifi() && job.run();
      if (!ok)
        Serial.printf("[job] %s %s\n", job.name, "fehlgeschlagen");
        
      job.nextRun = millis() + (ok ? job.interval : RETRY_INTERVAL_MS);
      break;  // pro Durchlauf nur ein Job (Heap schonen)
    }
  }
  delay(1000);
}
