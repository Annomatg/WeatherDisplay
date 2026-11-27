#pragma once

// Minimal Arduino API surface so Adafruit_GFX compiles on a PC.

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>

#define PROGMEM
#define PGM_P const char*
#define pgm_read_byte(addr) (*(const unsigned char*)(addr))
#define pgm_read_word(addr) (*(const unsigned short*)(addr))
#define pgm_read_dword(addr) (*(const unsigned int*)(addr))

#define PI 3.1415926535897932384626433832795
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)

class __FlashStringHelper;

class String {
 public:
  String() {}
  String(const char* s) : value_(s ? s : "") {}
  const char* c_str() const { return value_.c_str(); }
  size_t length() const { return value_.length(); }

 private:
  std::string value_;
};

template <class A, class B>
inline auto min(A a, B b) -> decltype(a < b ? a : b) {
  return a < b ? a : b;
}

template <class A, class B>
inline auto max(A a, B b) -> decltype(a > b ? a : b) {
  return a > b ? a : b;
}

#include "Print.h"