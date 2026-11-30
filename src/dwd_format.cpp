#include "dwd_format.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace dwd {

namespace {

constexpr int DATE_LENGTH = 10;   // "YYYY-MM-DD"
constexpr int MINUTE_LENGTH = 16;  // "YYYY-MM-DDTHH:MM"
const char* const WEEKDAYS[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};

bool validTime(const char* text) { return text && strlen(text) >= MINUTE_LENGTH; }

int compareMinutes(const char* a, const char* b) { return strncmp(a, b, MINUTE_LENGTH); }

bool sameDay(const char* a, const char* b) { return strncmp(a, b, DATE_LENGTH) == 0; }

// Sakamoto's algorithm, 0 = Sunday.
int weekdayOf(const char* date) {
  static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  int year = atoi(date);
  const int month = atoi(date + 5);
  const int day = atoi(date + 8);
  if (month < 1 || month > 12) return 0;
  if (month < 3) year -= 1;
  return (year + year / 4 - year / 100 + year / 400 + offsets[month - 1] + day) % 7;
}

void formatPoint(const char* prefix, const char* time, const char* now, char* out, int outSize) {
  if (sameDay(time, now)) {
    snprintf(out, outSize, "%s %.5s", prefix, time + 11);
  } else {
    snprintf(out, outSize, "%s %s %.5s", prefix, WEEKDAYS[weekdayOf(time)], time + 11);
  }
}

}  // namespace

uint8_t levelOf(const char* severity) {
  if (!severity) return 0;
  if (strcmp(severity, "extreme") == 0) return 4;
  if (strcmp(severity, "severe") == 0) return 3;
  if (strcmp(severity, "moderate") == 0) return 2;
  if (strcmp(severity, "minor") == 0) return 1;
  return 0;
}

Icon iconOf(int code) {
  if ((code >= 31 && code <= 49) || (code >= 90 && code <= 96)) return Icon::Thunder;
  if ((code >= 11 && code <= 13) || (code >= 51 && code <= 58)) return Icon::Wind;
  if (code == 59) return Icon::Fog;
  if ((code >= 61 && code <= 66) || code == 88 || code == 89) return Icon::Rain;
  if (code == 22 || code == 24 || (code >= 70 && code <= 87)) return Icon::Snow;
  if (code >= 246 && code <= 248) return Icon::Heat;
  return Icon::Generic;
}

bool isExpired(const char* expires, const char* now) {
  if (!validTime(expires) || !validTime(now)) return false;  // no end time: keep it
  return compareMinutes(expires, now) <= 0;
}

bool hasStarted(const char* onset, const char* now) {
  if (!validTime(onset) || !validTime(now)) return true;
  return compareMinutes(onset, now) <= 0;
}

void formatWindow(const char* onset, const char* expires, const char* now, char* out, int outSize) {
  out[0] = 0;
  if (!validTime(now)) return;
  if (!hasStarted(onset, now)) {
    formatPoint("ab", onset, now, out, outSize);
  } else if (validTime(expires)) {
    formatPoint("bis", expires, now, out, outSize);
  }
}

int rankOf(uint8_t level, bool active) { return level * 2 + (active ? 1 : 0); }

}  // namespace dwd
