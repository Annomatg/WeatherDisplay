#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

class String;

class Print {
 public:
  virtual ~Print() {}

  virtual size_t write(uint8_t value) = 0;

  virtual size_t write(const uint8_t* buffer, size_t size) {
    size_t written = 0;
    while (size--) written += write(*buffer++);
    return written;
  }

  size_t write(const char* text) {
    return text ? write(reinterpret_cast<const uint8_t*>(text), strlen(text)) : 0;
  }

  size_t print(const char* text) { return write(text); }
  size_t print(char value) { return write(static_cast<uint8_t>(value)); }
  size_t println() { return write(reinterpret_cast<const uint8_t*>("\r\n"), 2); }
};