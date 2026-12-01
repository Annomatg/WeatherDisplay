#include "fuel_format.h"

#include <math.h>
#include <stdio.h>

namespace fuel {

namespace {
constexpr int SECONDS_PER_HOUR = 3600;
constexpr float MAX_PLAUSIBLE_PRICE = 9.999f;
}  // namespace

int targetMinuteOf(uint32_t random) {
  const int span = MAX_TARGET_MINUTE - MIN_TARGET_MINUTE + 1;
  int minute = MIN_TARGET_MINUTE + static_cast<int>(random % span);
  if (minute % 5 == 0) minute += 1;  // 5..55 -> 6..56, still inside the range
  return minute;
}

int targetSecondOf(uint32_t random) { return 5 + static_cast<int>(random % 50); }

int secondsUntilNext(int minute, int second, int targetMinute, int targetSecond) {
  const int now = minute * 60 + second;
  const int target = targetMinute * 60 + targetSecond;
  int delta = target - now;
  if (delta <= 0) delta += SECONDS_PER_HOUR;
  return delta;
}

int toMilli(float price) {
  if (!(price > 0.0f) || price > MAX_PLAUSIBLE_PRICE) return 0;
  return static_cast<int>(lroundf(price * 1000.0f));
}

void formatPrice(int priceMilli, char* main, int mainSize, char* tenth, int tenthSize) {
  if (priceMilli <= 0) {
    snprintf(main, mainSize, "-,--");
    tenth[0] = 0;
    return;
  }
  snprintf(main, mainSize, "%d,%02d", priceMilli / 1000, (priceMilli / 10) % 100);
  snprintf(tenth, tenthSize, "%d", priceMilli % 10);
}

Trend trendOf(int previousMilli, int currentMilli) {
  if (previousMilli <= 0 || currentMilli <= 0 || previousMilli == currentMilli) return Trend::Same;
  return currentMilli > previousMilli ? Trend::Up : Trend::Down;
}

}  // namespace fuel
