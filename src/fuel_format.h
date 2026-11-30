// fuel_format.h - hardware-free helpers (no JSON, no Arduino), mirrored in tools/tests/test_fuel.py
#pragma once

#include "fuel_types.h"

namespace fuel {

// Tankerkoenig asks to avoid round polling times. The fetch minute and second are picked
// once at boot from a random value and stay fixed, e.g. every hour at xx:17:43.
constexpr int RETRY_DELAY_S = 5 * 60;      // after a failed request
constexpr int MAX_AGE_S = 90 * 60;         // older prices are hidden (e.g. after the night)
constexpr int MIN_TARGET_MINUTE = 3;
constexpr int MAX_TARGET_MINUTE = 56;

// Maps any random value to a fetch minute in 3..56 that is not a multiple of 5.
int targetMinuteOf(uint32_t random);
// Maps any random value to a fetch second in 5..54.
int targetSecondOf(uint32_t random);

// Seconds from now (minute:second of the current hour) to the next targetMinute:targetSecond.
// Always 1..3600, so a fetch never happens twice in the same hour.
int secondsUntilNext(int minute, int second, int targetMinute, int targetSecond);

// 1.809 -> 1809. Rounds to the nearest tenth cent, returns 0 for invalid values.
int toMilli(float price);

// 1809 -> main "1,80" and tenth "9" (small superscript digit). Invalid -> "-,--" and "".
void formatPrice(int priceMilli, char* main, int mainSize, char* tenth, int tenthSize);

Trend trendOf(int previousMilli, int currentMilli);

}  // namespace fuel
