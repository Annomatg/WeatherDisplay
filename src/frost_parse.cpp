#include "frost_parse.h"

#include <stdlib.h>
#include <string.h>

namespace frost {

namespace {
constexpr int HOUR_PREFIX = 13;  // "YYYY-MM-DDTHH"
}  // namespace

void buildFilter(JsonDocument& filter) {
  filter["hourly"]["time"] = true;
  filter["hourly"]["temperature_2m"] = true;
}

int parseHours(const JsonDocument& doc, const char* nowHour, HourPoint* out, int maxPoints,
               int& nowIndex) {
  nowIndex = -1;
  JsonArrayConst times = doc["hourly"]["time"];
  JsonArrayConst temps = doc["hourly"]["temperature_2m"];
  int count = 0;
  for (size_t i = 0; i < times.size() && i < temps.size() && count < maxPoints; i++) {
    const char* t = times[i] | "";
    if (strlen(t) < HOUR_PREFIX || temps[i].isNull()) return 0;
    if (nowIndex < 0 && strncmp(t, nowHour, HOUR_PREFIX) == 0) nowIndex = count;
    out[count].month = atoi(t + 5);
    out[count].hour = atoi(t + 11);
    out[count].temperature = temps[i].as<float>();
    count++;
  }
  return count;
}

}  // namespace frost
