#include "program.h"

#include <Arduino.h>

#include "panel_commands.h"
#include "log.h"

namespace program {

namespace {

constexpr int MAX_ENTRIES = 16;

struct Entry {
  uint8_t slot;
  bool optional;
  bool listed;
};

Entry entries[MAX_ENTRIES];
int entryCount = 0;

Entry* find(uint8_t slot) {
  for (int i = 0; i < entryCount; i++)
    if (entries[i].slot == slot) return &entries[i];
  return nullptr;
}

}  // namespace

void add(uint8_t slot, bool optional) {
  if (entryCount >= MAX_ENTRIES || find(slot)) return;
  entries[entryCount++] = {slot, optional, !optional};
}

bool isListed(uint8_t slot) {
  const Entry* e = find(slot);
  return e && e->listed;
}

bool apply() {
  uint8_t list[MAX_ENTRIES];
  uint16_t count = 0;
  for (int i = 0; i < entryCount; i++)
    if (entries[i].listed) list[count++] = entries[i].slot;

  // List slots
  LOG_PRINT("[program] slots:");
  for (uint16_t i = 0; i < count; i++) LOG_PRINTF(" %u", list[i]);
  LOG_PRINTLN();

  bool ok = panel::setProgramList(list, count);
  LOG_PRINTLN(ok ? "[program] list ok" : "[program] list failed");
  return ok;
}

bool show(uint8_t slot) {
  Entry* e = find(slot);
  if (!e || e->listed) return true;
  e->listed = true;
  if (apply()) return true;
  e->listed = false;
  return false;
}

bool hide(uint8_t slot) {
  Entry* e = find(slot);
  if (!e || !e->optional || !e->listed) return true;
  e->listed = false;
  if (!apply()) {
    e->listed = true;
    return false;
  }
  panel::deleteSlot(slot);
  return true;
}

void reset() {
  // Same state as after add(): required slots listed, optional slots hidden.
  for (int i = 0; i < entryCount; i++) entries[i].listed = !entries[i].optional;
}

}  // namespace program