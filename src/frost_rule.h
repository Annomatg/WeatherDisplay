// frost_rule.h - hardware-free (no JSON, no Arduino), mirrored in tools/tests/test_frost.py
#pragma once

#include "frost_types.h"

namespace frost {

// Only November and March matter: from December on the pipes are drained,
// outside these months it is not cold enough.
bool isFrostMonth(int month);

bool isNightHour(int hour);

// Evaluates the night that contains nowIndex, or the next night if now is daytime.
// The month of the evening (20:00) decides. Returns true if all 12 night hours are
// below FREEZE_LIMIT. Missing hours mean no warning.
bool isFullFrostNight(const HourPoint* points, int count, int nowIndex, float& minTemperature);

}  // namespace frost
