#include "calendar_display.h"

#include <Arduino.h>
#include <string.h>
#include <vector>

#include "calendar_parse.h"
#include "calendar_render.h"
#include "device_setup.h"
#include "gif_upload.h"
#include "http_json.h"
#include "program.h"
#include "secrets.h"

namespace calendar {

namespace {

Item lastSent[MAX_ITEMS];
bool haveLast[MAX_ITEMS] = {};

bool sameItem(const Item& a, const Item& b) {
  return a.kind == b.kind && strcmp(a.line1, b.line1) == 0 && strcmp(a.title, b.title) == 0;
}

bool fetch(Item* items, int& count) {
  JsonDocument filter;
  buildFilter(filter);
  JsonDocument doc;
  http_json::Options options;
  options.tag = "calendar";
  options.followRedirects = true;
  if (!http_json::request(CALENDAR_URL, options, filter, doc)) return false;
  serializeJson(doc, Serial);  // temporary debug output
  Serial.println();
  count = parseItems(doc, items, MAX_ITEMS);
  return true;
}

bool uploadItem(const Item& item, uint8_t slot) {
  const int total = frameCount(item);
  const size_t estimate = (size_t)total * gif_upload::StreamEncoder::BYTES_PER_FRAME + 256;
  Serial.printf("[calendar] %d frames, ~%u bytes, max block %u\n", total, (unsigned)estimate,
                (unsigned)ESP.getMaxAllocHeap());
  if (ESP.getMaxAllocHeap() < estimate + 4096) {
    Serial.println("[calendar] not enough heap for GIF, skipped");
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
  Serial.printf("[calendar] gif %u bytes, free=%u max=%u\n", (unsigned)gif.size(),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  if (!device::connectPanel()) return false;
  return gif_upload::upload(gif, slot);
}

}  // namespace

bool update(uint8_t firstSlot) {
  Item items[MAX_ITEMS];
  int count = 0;
  if (!fetch(items, count)) return false;
  Serial.printf("[calendar] %d items\n", count);

  bool allOk = true;
  for (int i = 0; i < MAX_ITEMS; i++) {
    const uint8_t slot = firstSlot + i;

    if (i >= count) {
      if (program::isListed(slot)) {
        if (program::hide(slot)) haveLast[i] = false;
        else allOk = false;
      }
      continue;
    }

    if (haveLast[i] && sameItem(lastSent[i], items[i]) && program::isListed(slot)) continue;

    if (!uploadItem(items[i], slot)) {
      allOk = false;
      continue;
    }
    lastSent[i] = items[i];
    haveLast[i] = true;
    if (!program::show(slot)) allOk = false;
  }
  return allOk;
}

}  // namespace calendar