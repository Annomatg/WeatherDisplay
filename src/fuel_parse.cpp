#include "fuel_parse.h"

#include <string.h>

#include "fuel_format.h"

namespace fuel {

void buildFilter(JsonDocument& filter, const char* stationId) {
  filter["ok"] = true;
  filter["prices"][stationId]["status"] = true;
  filter["prices"][stationId]["e5"] = true;
}

Reading parseStation(const JsonDocument& doc, const char* stationId) {
  Reading reading;
  if (!(doc["ok"] | false)) return reading;

  JsonVariantConst station = doc["prices"][stationId];
  const char* status = station["status"] | "";
  if (strcmp(status, "closed") == 0) {
    reading.status = Status::Closed;
    return reading;
  }
  if (strcmp(status, "open") != 0) {
    reading.status = Status::NoPrice;  // "no prices" or unknown station
    return reading;
  }

  // e5 is false when the station does not sell it
  JsonVariantConst e5 = station["e5"];
  reading.priceMilli = e5.is<float>() ? toMilli(e5.as<float>()) : 0;
  reading.status = reading.priceMilli > 0 ? Status::Open : Status::NoPrice;
  return reading;
}

}  // namespace fuel
