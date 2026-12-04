#include "school_display.h"

#include <Arduino.h>
#include <string.h>
#include <vector>

#include "device_setup.h"
#include "gif_upload.h"
#include "log.h"

namespace school {

namespace {

constexpr int MAX_SLOTS = 4;

untis::SchoolStart lastSent[MAX_SLOTS];
bool haveLast[MAX_SLOTS] = {false, false, false, false};

bool sameAsLast(int slot, const untis::SchoolStart& s) {
  if (slot < 0 || slot >= MAX_SLOTS || !haveLast[slot]) return false;
  const untis::SchoolStart& l = lastSent[slot];
    return l.valid == s.valid && l.isToday == s.isToday && strcmp(l.date, s.date) == 0 &&
         strcmp(l.start, s.start) == 0 && strcmp(l.end, s.end) == 0 &&
         l.startCancelled == s.startCancelled && l.endCancelled == s.endCancelled;
}

}  // namespace

bool update(const untis::Account& account, char initial, uint16_t color, uint8_t slot) {
  if (!untis::timeValid()) {
    LOG_PRINTLN("[school] time not synced yet");
    return false;
  }

  untis::SchoolStart info;
  if (!untis::nextSchoolStart(account, info)) return false;

  if (sameAsLast(slot, info)) {
        LOG_PRINTF("[school] %s unchanged (%s %s-%s)\n", account.name, info.date,
                  info.start, info.end);
    return true;
  }

  std::vector<gif_upload::Frame> frames;
  GFXcanvas16& canvas = device::canvas();
  for (int phase = 0; phase < FRAMES; phase++) {
    render(canvas, info, initial, color, phase);
    const uint16_t* pixels = canvas.getBuffer();
    frames.emplace_back(pixels, pixels + device::PANEL_WIDTH * device::PANEL_HEIGHT);
  }

  std::vector<uint8_t> gif =
      gif_upload::encode(frames, device::PANEL_WIDTH, device::PANEL_HEIGHT, FRAME_DELAY_CS);
  if (gif.empty()) return false;

  if (!device::connectPanel()) return false;
  bool ok = gif_upload::upload(gif, slot);
  if (info.valid) {
    LOG_PRINTF("[school] %s -> slot %u: %s %s-%s%s %s (%u bytes)\n", account.name, slot,
                  info.date, info.start, info.end, info.isToday ? " (today)" : "",
                  ok ? "ok" : "FAILED", (unsigned)gif.size());
  } else {
    LOG_PRINTF("[school] %s -> slot %u: %s free %s (%u bytes)\n", account.name, slot,
                  info.date, ok ? "ok" : "FAILED", (unsigned)gif.size());
  }
  if (ok && slot < MAX_SLOTS) {
    lastSent[slot] = info;
    haveLast[slot] = true;
  }
  return ok;
}

void invalidate() {
  for (int i = 0; i < MAX_SLOTS; i++) haveLast[i] = false;
}

}  // namespace school