#pragma once
#include <stdint.h>

namespace program {

// Registers a slot. Rotation order equals registration order.
// Optional slots start hidden and are shown only after show().
void add(uint8_t slot, bool optional);

bool isListed(uint8_t slot);

// Adds an optional slot to the program list and sends the list. No-op if already listed.
bool show(uint8_t slot);

// Removes the slot from the list, sends the list, then erases the slot on the panel.
bool hide(uint8_t slot);

// Sends the current list to the panel.
bool apply();

// Restores the initial list state (required slots listed, optional hidden).
// Call after panel::clearAll(). Does not talk to the panel; call apply() afterwards.
void reset();

}  // namespace program