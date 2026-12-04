#pragma once

#include <Arduino.h>

namespace untis {

// Host, school and credentials live in the Apps Script properties,
// the ESP only knows the account name.
struct Account {
  const char* name;  // must match the property prefix, e.g. "ronja"

  explicit Account(const char* n) : name(n) {}
};

struct SchoolStart {
  bool valid;
  bool isToday;
  bool startCancelled;  // first lesson of the day is cancelled
  bool endCancelled;    // last lesson of the day is cancelled
  char date[11];   // YYYY-MM-DD
  char start[6];   // HH:MM
  char end[6];     // HH:MM

  SchoolStart() : valid(false), isToday(false), startCancelled(false), endCancelled(false) {
    date[0] = 0;
    start[0] = 0;
    end[0] = 0;
  }
};

bool timeValid();

// true = request succeeded (out.valid == false: no lessons in the range)
bool nextSchoolStart(const Account& account, SchoolStart& out);

}
