#include <Arduino.h>
#include <time.h>

#include "device_setup.h"
#include "school_display.h"
#include "secrets.h"
#include "untis_client.h"
#include "weather_display.h"
#include "panel_commands.h"
#include "program.h"
#include "bot_display.h"
#include "calendar_display.h"
#include "frost_display.h"
#include "dwd_display.h"
#include "fuel_display.h"
#include "log.h"
#include "gif_upload.h"

#include <vector>

constexpr uint32_t WEATHER_INTERVAL_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t SCHOOL_INTERVAL_MS = 20UL * 60UL * 1000UL;
constexpr uint32_t RETRY_INTERVAL_MS = 30UL * 1000UL;
constexpr uint32_t BOT_INTERVAL_MS = 60UL * 60UL * 1000UL;
constexpr uint32_t CALENDAR_INTERVAL_MS = 60UL * 60UL * 1000UL;
constexpr uint32_t FROST_INTERVAL_MS = 60UL * 60UL * 1000UL;
constexpr uint32_t DWD_INTERVAL_MS = 15UL * 60UL * 1000UL;

constexpr uint8_t SLOT_WEATHER = 1;
constexpr uint8_t SLOT_RONJA = 2;
constexpr uint8_t SLOT_MADITA = 3;
constexpr uint8_t SLOT_FORECAST = 4;
constexpr uint8_t SLOT_LEGACY_TRAIN = 5;  // former transit slot, deleted on boot
constexpr uint8_t SLOT_BOT = 6;
constexpr uint8_t SLOT_CALENDAR = 7;  // uses 7..10
constexpr uint8_t SLOT_CALENDAR_LAST = 10;
constexpr uint8_t SLOT_FROST = 12;
constexpr uint8_t SLOT_DWD = 11;
constexpr uint8_t SLOT_FUEL = 13;
constexpr uint8_t SLOT_NIGHT = 14;  // black GIF shown at night

untis::Account ronja("ronja");
#ifdef UNTIS_MADITA
untis::Account madita("madita");
#endif

bool runWeather() {
  return weather::update(SLOT_WEATHER, SLOT_FORECAST);
}

bool runRonja() {
  return school::update(ronja, 'R', school::COLOR_RONJA, SLOT_RONJA);
}

#ifdef UNTIS_MADITA
bool runMadita() {
  return school::update(madita, 'M', school::COLOR_MADITA, SLOT_MADITA);
}
#endif

bool runBot() { return bot::update(SLOT_BOT); }

bool runCalendar() { return calendar::update(SLOT_CALENDAR); }

bool runFrost() { return frost::update(SLOT_FROST); }

bool runDwd() { return dwd::update(SLOT_DWD); }

#ifdef TANKERKOENIG_API_KEY
bool runFuel() { return fuel::update(SLOT_FUEL); }
#endif

struct Job {
  const char* name;
  uint32_t interval;
  uint32_t nextRun;
  bool (*run)();
  uint8_t slot;            // 0 = job has no own slot
  bool (*active)();        // nullptr = always active
  void (*onHide)();        // optional cleanup, e.g. reset the change cache
  uint32_t (*nextDelayMs)();  // optional (omitted = nullptr), replaces `interval` after success
};

Job jobs[] = {
    {"weather", WEATHER_INTERVAL_MS, 0, runWeather, SLOT_WEATHER, nullptr, nullptr},
    {"ronja", SCHOOL_INTERVAL_MS, 0, runRonja, SLOT_RONJA, nullptr, nullptr},
#ifdef UNTIS_MADITA
    {"madita", SCHOOL_INTERVAL_MS, 0, runMadita, SLOT_MADITA, nullptr, nullptr},
#endif
    {"bot", BOT_INTERVAL_MS, 0, runBot, SLOT_BOT, nullptr, nullptr},
    {"calendar", CALENDAR_INTERVAL_MS, 0, runCalendar, 0, nullptr, nullptr},
    {"frost", FROST_INTERVAL_MS, 0, runFrost, 0, nullptr, nullptr},  // shows/hides its slot itself
    {"dwd", DWD_INTERVAL_MS, 0, runDwd, 0, nullptr, nullptr},  // shows/hides its slot itself
#ifdef TANKERKOENIG_API_KEY
    // hourly at a random odd minute (Tankerkoenig asks to avoid round times)
    {"fuel", 0, 0, runFuel, 0, nullptr, nullptr, fuel::msUntilNextRun},
#endif
};

void syncTime() {
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
  uint32_t start = millis();
  while (!untis::timeValid() && millis() - start < 15000) delay(250);
  LOG_PRINTLN(untis::timeValid() ? "NTP ok" : "NTP Timeout");
}

constexpr int NIGHT_START_HOUR = 23;  // panel off from this hour (inclusive)
constexpr int NIGHT_END_HOUR = 6;     // panel on again from this hour (inclusive)
constexpr int RESTART_HOUR = 5;       // daily restart while the panel is dark
constexpr uint32_t MIN_UPTIME_BEFORE_RESTART_MS = 2UL * 60UL * 60UL * 1000UL;

// True once per night: in RESTART_HOUR and only after enough uptime,
// so the restart cannot repeat within the same hour.
bool isRestartTime() {
  if (!untis::timeValid()) return false;
  time_t t = time(nullptr);
  struct tm local;
  localtime_r(&t, &local);
  return local.tm_hour == RESTART_HOUR && millis() > MIN_UPTIME_BEFORE_RESTART_MS;
}
constexpr uint32_t NIGHT_POLL_MS = 30UL * 1000UL;

bool nightActive = false;
uint32_t nightRetryAt = 0;

bool isNightTime() {
  if (!untis::timeValid()) return false;  // assume day until the clock is synced
  time_t t = time(nullptr);
  struct tm local;
  localtime_r(&t, &local);
  return local.tm_hour >= NIGHT_START_HOUR || local.tm_hour < NIGHT_END_HOUR;
}

bool nightSlotReady = false;

// Uploads a single black frame so the panel shows nothing instead of its idle text.
bool uploadBlackSlot(uint8_t slot) {
  const size_t pixels = device::PANEL_WIDTH * device::PANEL_HEIGHT;
  std::vector<gif_upload::Frame> frames(1, gif_upload::Frame(pixels, 0));
  std::vector<uint8_t> gif =
      gif_upload::encode(frames, device::PANEL_WIDTH, device::PANEL_HEIGHT, 100);
  if (gif.empty() || !device::connectPanel()) return false;
  return gif_upload::upload(gif, slot);
}

void enterNight() {
  if (nightActive) return;
  if ((int32_t)(millis() - nightRetryAt) < 0) return;
  if (!nightSlotReady) nightSlotReady = uploadBlackSlot(SLOT_NIGHT);
  const uint8_t list[] = {SLOT_NIGHT};
  if (nightSlotReady && panel::setProgramList(list, 1)) {
    nightActive = true;
  } else {
    nightRetryAt = millis() + RETRY_INTERVAL_MS;
    LOG_PRINTLN("[night] going dark failed, retrying");
  }
}

bool leaveNight() {
  if (!nightActive) return true;
  if (!program::apply()) {  // slots are still on the panel, only the list changes
    LOG_PRINTLN("[night] restoring program list failed, retrying");
    return false;
  }
  nightActive = false;
  uint32_t now = millis();
  for (Job& job : jobs) job.nextRun = now;  // refresh content right away
  return true;
}

#define CLEAR_PANEL_ON_BOOT 0   // nach einem Lauf wieder auf 0 setzen

// Set to 0 if reconnecting before every job causes trouble
#define WIFI_OFF_BETWEEN_JOBS 1

void setup() {
  LOG_BEGIN(115200);
  setCpuFrequencyMhz(80);  // lower clock runs cooler, WiFi and BLE still work
  #ifndef RETAIL_BUILD
  delay(3000);  // time to attach the monitor
  #endif
  device::connectWifi();
  syncTime();
  device::initBluetooth();

  #if CLEAR_PANEL_ON_BOOT
  LOG_PRINTLN(panel::clearAll() ? "Panel cleared" : "Panel clear failed");
  #endif

  // Clean up calender slots
  for (int i = 0; i < calendar::MAX_ITEMS; i++) {
    panel::deleteSlot(SLOT_CALENDAR + i);
  }
  panel::deleteSlot(SLOT_FROST);
  panel::deleteSlot(SLOT_DWD);
  panel::deleteSlot(SLOT_LEGACY_TRAIN);
#ifdef TANKERKOENIG_API_KEY
  panel::deleteSlot(SLOT_FUEL);
  fuel::begin();
#endif

  program::add(SLOT_WEATHER, false);
  program::add(SLOT_FORECAST, false);
  program::add(SLOT_DWD, true);  // alerts right after the weather
  program::add(SLOT_FROST, true);  // garden frost right after the weather
  program::add(SLOT_RONJA, false);
#ifdef UNTIS_MADITA
  program::add(SLOT_MADITA, false);
#endif
#ifdef TANKERKOENIG_API_KEY
  program::add(SLOT_FUEL, true);
#endif
  program::add(SLOT_BOT, true);
  for (int i = 0; i < calendar::MAX_ITEMS; i++) program::add(SLOT_CALENDAR + i, true);
  program::apply();
}

void loop() {
  if (isNightTime()) {
    enterNight();
    if (nightActive) {  // panel shows the black slot, no radio needed until morning
      device::disconnectPanel();
      device::wifiOff();
      if (isRestartTime()) {
        LOG_PRINTLN("[night] scheduled restart to defragment heap");
        delay(200);
        ESP.restart();  // fresh heap, setup() re-applies the program list
      }
    }
    delay(NIGHT_POLL_MS);
    return;
  }
  if (!leaveNight()) {
    delay(RETRY_INTERVAL_MS);
    return;
  }

  uint32_t now = millis();
  for (Job& job : jobs) {
    if ((int32_t)(now - job.nextRun) < 0) continue;

    if (job.active && !job.active()) {
      if (job.slot && program::isListed(job.slot)) {
        if (!program::hide(job.slot)) {
          job.nextRun = now + RETRY_INTERVAL_MS;
          break;
        }
        if (job.onHide) job.onHide();
      }
      job.nextRun = now + job.interval;
      break;
    }

    LOG_PRINTF("[job] %s start free=%u max=%u\n", job.name,
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    bool ok = device::ensureWifi() && job.run();
#if WIFI_OFF_BETWEEN_JOBS
    device::wifiOff();  // uploads already ran over BLE
#endif
    LOG_PRINTF("[job] %s end free=%u max=%u\n", job.name,
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    if (ok && job.slot) ok = program::show(job.slot);
    if (!ok) LOG_PRINTF("[job] %s failed\n", job.name);
    uint32_t next = RETRY_INTERVAL_MS;
    if (ok) next = job.nextDelayMs ? job.nextDelayMs() : job.interval;
    job.nextRun = millis() + next;
    break;  // one job per pass to save heap
  }
  delay(1000);
}
