#include "fuel_display.h"

#include <Arduino.h>
#include <time.h>
#include <vector>

#include "device_setup.h"
#include "fuel_format.h"
#include "fuel_parse.h"
#include "fuel_render.h"
#include "gif_upload.h"
#include "http_json.h"
#include "log.h"
#include "program.h"
#include "secrets.h"

#ifdef TANKERKOENIG_API_KEY  // optional feature, see secrets.example.h

#ifndef FUEL_STATION_ID
#error "TANKERKOENIG_API_KEY is set, but FUEL_STATION_ID is missing in secrets.h (see secrets.example.h)"
#endif

namespace fuel {

namespace {

constexpr time_t MIN_VALID_TIME = 1700000000;  // NTP not synced before this
constexpr uint32_t CLOCK_RETRY_MS = 30UL * 1000UL;

int targetMinute = 17;
int targetSecond = 43;
time_t nextFetch = 0;  // 0 = fetch on the first update()

Item current;
bool haveCurrent = false;
time_t fetchedAt = 0;

Item lastSent;
bool haveLast = false;

bool sameItem(const Item& a, const Item& b) {
  return a.priceMilli == b.priceMilli && a.open == b.open && a.trend == b.trend &&
         a.hour == b.hour && a.minute == b.minute;
}

struct tm localOf(time_t t) {
  struct tm local;
  localtime_r(&t, &local);
  return local;
}

time_t nextTargetAfter(time_t now) {
  const struct tm local = localOf(now);
  return now + secondsUntilNext(local.tm_min, local.tm_sec, targetMinute, targetSecond);
}

bool fetch(JsonDocument& doc) {
  JsonDocument filter;
  buildFilter(filter, FUEL_STATION_ID);
  http_json::Options options;
  options.tag = "fuel";
  options.userAgent = "WeatherDisplay";
  String url = String("https://creativecommons.tankerkoenig.de/json/prices.php?ids=") +
               FUEL_STATION_ID + "&apikey=" + TANKERKOENIG_API_KEY;
  return http_json::request(url.c_str(), options, filter, doc);
}

// Requests the price and updates `current`. Returns false if nothing usable came back.
bool refresh(time_t now) {
  JsonDocument doc;
  if (!fetch(doc)) return false;
  const Reading reading = parseStation(doc, FUEL_STATION_ID);
  const struct tm local = localOf(now);

  switch (reading.status) {
    case Status::Open: {
      const int previous = haveCurrent ? current.priceMilli : 0;
      current.trend = trendOf(previous, reading.priceMilli);
      current.priceMilli = reading.priceMilli;
      current.open = true;
      break;
    }
    case Status::Closed:
      if (!haveCurrent) {
        LOG_PRINTLN("[fuel] station closed, no price known yet");
        return false;
      }
      current.open = false;  // keep the last known price, shown grey
      current.trend = Trend::Same;
      break;
    case Status::NoPrice:
    case Status::Error:
      LOG_PRINTLN("[fuel] no E5 price in response");
      return false;
  }
  current.hour = local.tm_hour;
  current.minute = local.tm_min;
  haveCurrent = true;
  fetchedAt = now;
  LOG_PRINTF("[fuel] E5 %d.%03d %s\n", current.priceMilli / 1000, current.priceMilli % 1000,
             current.open ? "open" : "closed");
  return true;
}

bool hideSlot(uint8_t slot) {
  if (program::isListed(slot) && !program::hide(slot)) return false;
  haveLast = false;
  return true;
}

bool uploadItem(const Item& item, uint8_t slot) {
  const size_t estimate = (size_t)FRAMES * gif_upload::StreamEncoder::BYTES_PER_FRAME + 256;
  if (ESP.getMaxAllocHeap() < estimate + 4096) {
    LOG_PRINTLN("[fuel] not enough heap for GIF, skipped");
    return false;
  }

  std::vector<uint8_t> gif;
  {
    gif_upload::StreamEncoder encoder(device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS,
                                      FRAMES);
    GFXcanvas16& canvas = device::canvas();
    for (int phase = 0; phase < FRAMES; phase++) {
      render(canvas, item, phase);
      if (!encoder.addFrame(canvas.getBuffer())) return false;
    }
    gif = encoder.finish();
  }
  if (gif.empty()) return false;
  LOG_PRINTF("[fuel] gif %u bytes\n", (unsigned)gif.size());
  if (!device::connectPanel()) return false;
  return gif_upload::upload(gif, slot);
}

}  // namespace

// Arduino random() uses the ESP32 hardware RNG, so no seed is needed.
void begin() {
  targetMinute = targetMinuteOf(static_cast<uint32_t>(random(0x7FFFFFFF)));
  targetSecond = targetSecondOf(static_cast<uint32_t>(random(0x7FFFFFFF)));
  LOG_PRINTF("[fuel] hourly fetch at xx:%02d:%02d\n", targetMinute, targetSecond);
}

void invalidate() { haveLast = false; }

uint32_t msUntilNextRun() {
  const time_t now = time(nullptr);
  if (now < MIN_VALID_TIME) return CLOCK_RETRY_MS;
  if (nextFetch <= now) return 1000;
  return (uint32_t)(nextFetch - now) * 1000UL;
}

bool update(uint8_t slot) {
  const time_t now = time(nullptr);
  if (now < MIN_VALID_TIME) return false;  // no clock, no schedule

  if (now >= nextFetch) {
    if (refresh(now)) {
      nextFetch = nextTargetAfter(now);
    } else {
      nextFetch = now + RETRY_DELAY_S;  // the API allows only rare requests, no fast retry
    }
  }

  if (!haveCurrent || now - fetchedAt > MAX_AGE_S) {
    LOG_PRINTLN("[fuel] no current price");
    return hideSlot(slot);
  }

  if (haveLast && sameItem(lastSent, current) && program::isListed(slot)) return true;
  if (!uploadItem(current, slot)) return false;  // retried soon, uses the cache
  lastSent = current;
  haveLast = true;
  return program::show(slot);
}

}  // namespace fuel

#endif  // TANKERKOENIG_API_KEY
