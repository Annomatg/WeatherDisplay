#include "frost_rule.h"

namespace frost {

bool isFrostMonth(int month) { return month == 11 || month == 3; }

bool isNightHour(int hour) { return hour >= NIGHT_START_HOUR || hour <= NIGHT_END_HOUR; }

bool isFullFrostNight(const HourPoint* points, int count, int nowIndex, float& minTemperature) {
  if (!points || nowIndex < 0 || nowIndex >= count) return false;

  // First night hour at or after now, then back to the start of that night.
  int start = -1;
  for (int i = nowIndex; i < count; i++) {
    if (isNightHour(points[i].hour)) {
      start = i;
      break;
    }
  }
  if (start < 0) return false;
  while (start > 0 && isNightHour(points[start - 1].hour)) start--;

  // The night must begin at 20:00, otherwise the data does not reach back far enough.
  if (points[start].hour != NIGHT_START_HOUR) return false;
  if (!isFrostMonth(points[start].month)) return false;

  int hours = 0;
  float minTemp = 1000.0f;
  float maxTemp = -1000.0f;
  for (int i = start; i < count && isNightHour(points[i].hour); i++) {
    hours++;
    if (points[i].temperature < minTemp) minTemp = points[i].temperature;
    if (points[i].temperature > maxTemp) maxTemp = points[i].temperature;
  }
  if (hours < NIGHT_HOURS) return false;  // incomplete data: no warning

  minTemperature = minTemp;
  return maxTemp < FREEZE_LIMIT;
}

}  // namespace frost
