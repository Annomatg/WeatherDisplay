#pragma once
#include <Arduino.h>

// Logging compiles to nothing in the retail build.
#ifdef RETAIL_BUILD
  #define LOG_BEGIN(baud)  ((void)0)
  #define LOG_PRINTLN(x)   ((void)0)
  #define LOG_PRINT(x)   ((void)0)
  #define LOG_PRINTF(...)  ((void)0)
#else
  #define LOG_BEGIN(baud)  Serial.begin(baud)
  #define LOG_PRINT(x)     Serial.print(x)
  #define LOG_PRINTLN(x)   Serial.println(x)
  #define LOG_PRINTF(...)  Serial.printf(__VA_ARGS__)
#endif