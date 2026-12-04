#include "untis_client.h"

#include <ArduinoJson.h>
#include <time.h>

#include "http_json.h"
#include "log.h"
#include "secrets.h"

namespace untis {

bool timeValid() {
  return time(nullptr) > 1700000000;
}

bool nextSchoolStart(const Account& a, SchoolStart& out) {
  String url = String(UNTIS_SCRIPT_URL) + "?name=" + a.name + "&token=" + UNTIS_TOKEN;
  String tag = String("untis ") + a.name;

  JsonDocument filter;
  filter.set(true);  // the script answer is tiny, keep everything
  JsonDocument doc;
  http_json::Options options;
  options.tag = tag.c_str();
  options.followRedirects = true;  // Apps Script redirects to googleusercontent.com
  if (!http_json::request(url.c_str(), options, filter, doc)) return false;
  if (!doc["error"].isNull()) {
    LOG_PRINTF("[untis] %s script: %s\n", a.name, doc["error"] | "?");
    return false;
  }

  out = SchoolStart();
  out.valid = doc["valid"] | false;
  out.isToday = doc["isToday"] | false;
  strlcpy(out.date, doc["date"] | "", sizeof(out.date));
  strlcpy(out.start, doc["start"] | "", sizeof(out.start));
  strlcpy(out.end, doc["end"] | "", sizeof(out.end));
  out.startCancelled = doc["startCancelled"] | false;
  out.endCancelled = doc["endCancelled"] | false;
  return true;
}

}
