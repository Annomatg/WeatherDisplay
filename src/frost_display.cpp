#include "frost_display.h"

#include <Arduino.h>
#include <math.h>
#include <time.h>
#include <vector>

#include "device_setup.h"
#include "frost_parse.h"
#include "frost_render.h"
#include "frost_rule.h"
#include "gif_upload.h"
#include "http_json.h"
#include "log.h"
#include "program.h"
#include "secrets.h"

namespace frost {

namespace {

constexpr int HOUR_TEXT = 14;                  // "YYYY-MM-DDTHH" + 0
constexpr time_t NIGHT_LOOKBACK_S = 12 * 3600;  // a night started in March may end in April

Item lastSent;
bool haveLast = false;

int monthOf(time_t t) {
  struct tm local;
  localtime_r(&t, &local);
  return local.tm_mon + 1;
}

// Saves network traffic outside the frost months.
bool frostSeason() {
  const time_t now = time(nullptr);
  return isFrostMonth(monthOf(now)) || isFrostMonth(monthOf(now - NIGHT_LOOKBACK_S));
}

void localHour(char* out, size_t size) {
  time_t t = time(nullptr);
  struct tm local;
  localtime_r(&t, &local);
  strftime(out, size, "%Y-%m-%dT%H", &local);
}

bool fetch(JsonDocument& doc) {
  JsonDocument filter;
  buildFilter(filter);
  http_json::Options options;
  options.tag = "frost";
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + WEATHER_LATITUDE +
               "&longitude=" + WEATHER_LONGITUDE +
               "&hourly=temperature_2m&past_days=1&forecast_days=2&timezone=Europe%2FBerlin";
  return http_json::request(url.c_str(), options, filter, doc);
}

bool hideSlot(uint8_t slot) {
  if (program::isListed(slot) && !program::hide(slot)) return false;
  haveLast = false;
  return true;
}

bool uploadItem(const Item& item, uint8_t slot) {
  const int total = frameCount(item);
  const size_t estimate = (size_t)total * gif_upload::StreamEncoder::BYTES_PER_FRAME + 256;
  if (ESP.getMaxAllocHeap() < estimate + 4096) {
    LOG_PRINTLN("[frost] not enough heap for GIF, skipped");
    return false;
  }

  std::vector<uint8_t> gif;
  {
    gif_upload::StreamEncoder encoder(device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS,
                                      total);
    GFXcanvas16& canvas = device::canvas();
    for (int phase = 0; phase < total; phase++) {
      render(canvas, item, phase);
      if (!encoder.addFrame(canvas.getBuffer())) return false;
    }
    gif = encoder.finish();
  }
  if (gif.empty()) return false;
  LOG_PRINTF("[frost] gif %u bytes\n", (unsigned)gif.size());
  if (!device::connectPanel()) return false;
  return gif_upload::upload(gif, slot);
}

}  // namespace

void invalidate() { haveLast = false; }

bool update(uint8_t slot) {
  if (!frostSeason()) return hideSlot(slot);

  JsonDocument doc;
  if (!fetch(doc)) return false;

  char nowHour[HOUR_TEXT];
  localHour(nowHour, sizeof(nowHour));

  HourPoint points[MAX_POINTS];
  int nowIndex = -1;
  const int count = parseHours(doc, nowHour, points, MAX_POINTS, nowIndex);

  Item item;
  if (!isFullFrostNight(points, count, nowIndex, item.minTemperature)) {
    LOG_PRINTLN("[frost] no full frost night");
    return hideSlot(slot);
  }
  LOG_PRINTF("[frost] full frost night, min %.1f\n", item.minTemperature);

  // Re-upload only when the shown (rounded) minimum changes.
  if (haveLast && lroundf(lastSent.minTemperature) == lroundf(item.minTemperature) &&
      program::isListed(slot)) {
    return true;
  }
  if (!uploadItem(item, slot)) return false;
  lastSent = item;
  haveLast = true;
  return program::show(slot);
}

}  // namespace frost
