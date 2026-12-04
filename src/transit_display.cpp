#include "transit_display.h"

#include <Arduino.h>
#include <time.h>
#include <vector>

#include "device_setup.h"
#include "gif_upload.h"
#include "transit_render.h"
#include "http_json.h"
#include "log.h"
#include "secrets.h"

namespace transit {

namespace {

constexpr int MAX_SLOTS = 8;
Departure lastSent[MAX_SLOTS];
bool haveLast[MAX_SLOTS] = {};

bool insideWindow(const Trip& trip) {
  struct tm info;
  if (!getLocalTime(&info, 0)) return false;
  int minutes = info.tm_hour * 60 + info.tm_min;
  bool weekday = info.tm_wday >= 1 && info.tm_wday <= 5;
  return weekday && minutes >= trip.windowStartMinute && minutes <= trip.windowEndMinute;
}

bool sameAsLast(int slot, const Departure& d) {
  if (slot < 0 || slot >= MAX_SLOTS || !haveLast[slot]) return false;
  const Departure& l = lastSent[slot];
  return l.status == d.status && l.delayMinutes == d.delayMinutes &&
         l.plannedHour == d.plannedHour && l.plannedMinute == d.plannedMinute;
}

String urlEncode(const char* text) {
  String out;
  for (const uint8_t* p = (const uint8_t*)text; *p; p++) {
    if (isalnum(*p) || *p == '-' || *p == '_' || *p == '.' || *p == '~') {
      out += (char)*p;
    } else {
      char buf[4];
      snprintf(buf, sizeof(buf), "%%%02X", *p);
      out += buf;
    }
  }
  return out;
}

// Start of the VRR query: 15 minutes before the target departure, as HHmm.
String queryFrom(const Trip& trip) {
  int minutes = trip.hour * 60 + trip.minute - 15;
  if (minutes < 0) minutes = 0;
  const int hour = (minutes / 60) % 24;  // bounded ranges keep the buffer size provably enough
  const int minute = minutes % 60;
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d%02d", hour, minute);
  return String(buf);
}

bool fetch(const Trip& trip, Departure& out) {
  String url = String(TRANSIT_URL) + "?token=" + urlEncode(TRANSIT_TOKEN) +
               "&stop=" + urlEncode(trip.stopId) + "&line=" + urlEncode(trip.line) +
               "&dir=" + urlEncode(trip.directionPart) + "&h=" + trip.hour +
               "&m=" + trip.minute + "&from=" + queryFrom(trip);

  JsonDocument filter;
  buildResultFilter(filter);
  JsonDocument doc;
  http_json::Options options;
  options.tag = "transit";
  options.followRedirects = true;
  if (!http_json::request(url.c_str(), options, filter, doc)) return false;
  return parseResult(doc, out);
}

}  // namespace

bool update(const Trip& trip, uint8_t slot) {
  if (!isActive(trip)) return true;  // nothing to do outside the commute window

  Departure dep;
  if (!fetch(trip, dep)) return false;
  LOG_PRINTF("[transit] %s %d:%02d status %d delay %d\n", trip.line, dep.plannedHour,
                dep.plannedMinute, (int)dep.status, dep.delayMinutes);

  if (sameAsLast(slot, dep)) return true;

  std::vector<gif_upload::Frame> frames;
  GFXcanvas16& canvas = device::canvas();
  for (int phase = 0; phase < FRAMES; phase++) {
    render(canvas, dep, trip.badgeLabel, trip.badgeColor, phase);
    const uint16_t* pixels = canvas.getBuffer();
    frames.emplace_back(pixels, pixels + device::PANEL_WIDTH * device::PANEL_HEIGHT);
  }
  std::vector<uint8_t> gif =
      gif_upload::encode(frames, device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS);
  if (gif.empty()) return false;

  if (!device::connectPanel()) return false;
  bool ok = gif_upload::upload(gif, slot);
  if (ok && slot < MAX_SLOTS) {
    lastSent[slot] = dep;
    haveLast[slot] = true;
  }
  return ok;
}

bool isActive(const Trip& trip) { return insideWindow(trip); }

void invalidate(uint8_t slot) {
  if (slot < MAX_SLOTS) haveLast[slot] = false;
}

}  // namespace transit