#pragma once

#include <stdint.h>

namespace fuel {

constexpr int ID_MAX = 37;  // station UUID + 0

enum class Trend : uint8_t { Same, Up, Down };

// One panel entry: the E5 price of the configured station.
struct Item {
  int priceMilli = 0;    // e.g. 1809 for 1.809 EUR
  bool open = true;      // station open at fetch time
  Trend trend = Trend::Same;
  int hour = -1;         // local time of the fetch, -1 = unknown
  int minute = -1;
};

// Result of one prices.php entry.
enum class Status : uint8_t { Open, Closed, NoPrice, Error };

struct Reading {
  Status status = Status::Error;
  int priceMilli = 0;  // valid for Status::Open
};

}  // namespace fuel
