// dwd_format.h - hardware-free helpers (no JSON, no Arduino), mirrored in tools/tests/test_dwd.py
#pragma once

#include "dwd_types.h"

namespace dwd {

// "minor" -> 1 ... "extreme" -> 4, unknown -> 0.
uint8_t levelOf(const char* severity);

// Maps the DWD event code to a panel icon.
Icon iconOf(int eventCode);

// Times are local ISO strings "YYYY-MM-DDTHH:MM..." (only the first 16 chars are used).
bool isExpired(const char* expires, const char* now);
bool hasStarted(const char* onset, const char* now);

// "ab 19:00" / "ab Di 06:00" for future alerts, "bis 17:00" / "bis Di 11:00" for active ones.
void formatWindow(const char* onset, const char* expires, const char* now, char* out, int outSize);

// Sort key for picking the most important alert: level first, active beats upcoming.
int rankOf(uint8_t level, bool active);

}  // namespace dwd
