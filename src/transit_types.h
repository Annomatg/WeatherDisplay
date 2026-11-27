#pragma once
#include <stdint.h>

namespace transit {

enum class Status : uint8_t { Unknown, OnTime, Delayed, Cancelled, NotFound };

struct Departure {
  Status status = Status::NotFound;
  int plannedHour = -1;
  int plannedMinute = -1;
  int delayMinutes = 0;
};

struct Query {
  const char* line;
  const char* directionPart;
  int targetHour;
  int targetMinute;
};

}  // namespace transit