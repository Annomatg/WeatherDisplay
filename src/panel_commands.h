#pragma once

#include <Arduino.h>

namespace panel {

// Loescht alle gespeicherten Slots (laut Community-Doku auch Geraeteeinstellungen).
bool clearAll();

// Loescht einen einzelnen Slot.
bool deleteSlot(uint8_t slot);

// Legt fest, welche gespeicherten Slots nacheinander abgespielt werden.
bool setProgramList(const uint8_t* slots, uint16_t count);

}