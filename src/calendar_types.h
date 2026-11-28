#pragma once

namespace calendar {

enum class Kind { Event, Birthday, Holiday, Observance };

constexpr int LINE1_MAX = 20;
constexpr int TITLE_MAX = 64;
constexpr int MAX_ITEMS = 4;  // one panel slot per item

// One panel entry, mirrors the "items" JSON from the Python prototype.
struct Item {
  Kind kind = Kind::Event;
  char line1[LINE1_MAX] = "";  // e.g. "Mo 09:30", "Morgen"
  char title[TITLE_MAX] = "";  // full title, UTF-8
};

}  // namespace calendar