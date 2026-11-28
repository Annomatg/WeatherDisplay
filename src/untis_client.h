#pragma once

#include <Arduino.h>

namespace untis {

struct Account {
  const char* name;    // Preferences-Key-Praefix, max. 8 Zeichen
  const char* host;    // z.B. "your-school.webuntis.com"
  const char* school;  // Schulname laut WebUntis, z.B. "your-school"
  const char* user;
  const char* secret;  // Base32-Schluessel der Untis-Mobile-App
  int elemId;
  char elemType[12];
  uint64_t masterTs;

  Account(const char* n, const char* h, const char* sc, const char* u, const char* s)
      : name(n), host(h), school(sc), user(u), secret(s), elemId(0), masterTs(0) {
    elemType[0] = 0;
  }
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

// true = Abfrage erfolgreich (out.valid == false: kein Unterricht im Zeitraum)
bool nextSchoolStart(Account& account, SchoolStart& out, int maxDays = 10);

}
