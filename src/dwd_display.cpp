#include "dwd_display.h"

#include <Arduino.h>
#include <string.h>
#include <time.h>
#include <vector>

#include "device_setup.h"
#include "dwd_parse.h"
#include "dwd_render.h"
#include "gif_upload.h"
#include "http_json.h"
#include "log.h"
#include "program.h"
#include "secrets.h"

namespace dwd {

namespace {

Item lastSent;
bool haveLast = false;

bool sameItem(const Item& a, const Item& b) {
  return a.level == b.level && a.icon == b.icon && strcmp(a.event, b.event) == 0 &&
         strcmp(a.window, b.window) == 0;
}

void localNow(char* out, size_t size) {
  time_t t = time(nullptr);
  struct tm local;
  localtime_r(&t, &local);
  strftime(out, size, "%Y-%m-%dT%H:%M", &local);
}

bool fetch(JsonDocument& doc) {
  JsonDocument filter;
  buildFilter(filter);
  http_json::Options options;
  options.tag = "dwd";
  options.userAgent = "WeatherDisplay";
  String url = String("https://api.brightsky.dev/alerts?lat=") + WEATHER_LATITUDE +
               "&lon=" + WEATHER_LONGITUDE + "&tz=Europe/Berlin";
  return http_json::request(url.c_str(), options, filter, doc);
}

bool uploadItem(const Item& item, uint8_t slot) {
  const int total = frameCount(item);
  const size_t estimate = (size_t)total * gif_upload::StreamEncoder::BYTES_PER_FRAME + 256;
  LOG_PRINTF("[dwd] %d frames, ~%u bytes, max block %u\n", total, (unsigned)estimate,
             (unsigned)ESP.getMaxAllocHeap());
  if (ESP.getMaxAllocHeap() < estimate + 4096) {
    LOG_PRINTLN("[dwd] not enough heap for GIF, skipped");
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
  LOG_PRINTF("[dwd] gif %u bytes\n", (unsigned)gif.size());
  if (!device::connectPanel()) return false;
  return gif_upload::upload(gif, slot);
}

}  // namespace

void invalidate() { haveLast = false; }

bool update(uint8_t slot) {
  JsonDocument doc;
  if (!fetch(doc)) return false;

  char now[TIME_MAX];
  localNow(now, sizeof(now));

  Item item;
  if (!parseWorst(doc, now, item)) {
    LOG_PRINTLN("[dwd] no alert");
    if (program::isListed(slot) && !program::hide(slot)) return false;
    haveLast = false;
    return true;
  }
  LOG_PRINTF("[dwd] level %u %s %s\n", (unsigned)item.level, item.event, item.window);

  if (haveLast && sameItem(lastSent, item) && program::isListed(slot)) return true;
  if (!uploadItem(item, slot)) return false;
  lastSent = item;
  haveLast = true;
  return program::show(slot);
}

}  // namespace dwd
