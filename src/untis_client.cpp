#include "untis_client.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <time.h>

#include "mbedtls/md.h"
#include "http_json.h"
#include "log.h"

namespace untis {

namespace {

bool b32decode(const char* s, uint8_t* out, size_t& len) {
  uint32_t buf = 0;
  int bits = 0;
  len = 0;
  for (; *s; ++s) {
    char c = *s;
    int v;
    if (c >= 'A' && c <= 'Z') v = c - 'A';
    else if (c >= 'a' && c <= 'z') v = c - 'a';
    else if (c >= '2' && c <= '7') v = c - '2' + 26;
    else if (c == '=' || c == ' ') continue;
    else return false;
    buf = (buf << 5) | v;
    bits += 5;
    if (bits >= 8) {
      bits -= 8;
      if (len < 64) out[len++] = (buf >> bits) & 0xFF;
    }
  }
  return len > 0;
}

uint32_t totp(const char* secret, time_t now) {
  uint8_t key[64];
  size_t keyLen;
  if (!b32decode(secret, key, keyLen)) return 0;

  uint64_t counter = (uint64_t)now / 30;
  uint8_t msg[8];
  for (int i = 7; i >= 0; --i) {
    msg[i] = counter & 0xFF;
    counter >>= 8;
  }

  uint8_t h[20];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA1), 1);
  mbedtls_md_hmac_starts(&ctx, key, keyLen);
  mbedtls_md_hmac_update(&ctx, msg, 8);
  mbedtls_md_hmac_finish(&ctx, h);
  mbedtls_md_free(&ctx);

  int o = h[19] & 0x0F;
  uint32_t bin = ((uint32_t)(h[o] & 0x7F) << 24) | ((uint32_t)h[o + 1] << 16) |
                 ((uint32_t)h[o + 2] << 8) | h[o + 3];
  return bin % 1000000;
}

void fillAuth(JsonObject p, const Account& a) {
  time_t now = time(nullptr);
  JsonObject auth = p["auth"].to<JsonObject>();
  auth["clientTime"] = (uint64_t)now * 1000ULL;
  auth["user"] = a.user;
  auth["otp"] = totp(a.secret, now);
}

bool rpc(const Account& a, const char* method, const JsonDocument& req,
         const JsonDocument& filter, JsonDocument& out) {
  String body;
  serializeJson(req, body);
  String url = String("https://") + a.host + "/WebUntis/jsonrpc_intern.do?m=" + method +
               "&school=" + a.school + "&v=i2.2";
  String tag = String("untis ") + a.name;

  http_json::Options options;
  options.tag = tag.c_str();
  options.body = body.c_str();
  options.contentType = "application/json";
  options.userAgent = "Untis/5.0";
  options.timeoutMs = 20000;
  if (!http_json::request(url.c_str(), options, filter, out)) return false;

  if (!out["error"].isNull()) {
    LOG_PRINTF("[untis] %s API: %s\n", a.name, out["error"]["message"] | "?");
    return false;
  }
  return true;
}

void loadCache(Account& a) {
  Preferences pr;
  if (!pr.begin("untis", true)) return;
  String k = a.name;
  a.elemId = pr.getInt((k + "_id").c_str(), 0);
  a.elemType[0] = 0;
  pr.getString((k + "_ty").c_str(), a.elemType, sizeof(a.elemType));
  a.masterTs = pr.getULong64((k + "_ts").c_str(), 0);
  pr.end();
}

void saveCache(const Account& a) {
  Preferences pr;
  if (!pr.begin("untis", false)) return;
  String k = a.name;
  pr.putInt((k + "_id").c_str(), a.elemId);
  pr.putString((k + "_ty").c_str(), a.elemType);
  pr.putULong64((k + "_ts").c_str(), a.masterTs);
  pr.end();
}

bool login(Account& a) {
  JsonDocument req;
  req["id"] = "esp";
  req["jsonrpc"] = "2.0";
  req["method"] = "getUserData2017";
  JsonObject p = req["params"].add<JsonObject>();
  fillAuth(p, a);

  JsonDocument filter;
  filter["result"]["userData"]["elemId"] = true;
  filter["result"]["userData"]["elemType"] = true;
  filter["result"]["masterData"]["timeStamp"] = true;
  filter["error"] = true;

  JsonDocument doc;
  if (!rpc(a, "getUserData2017", req, filter, doc)) return false;

  a.elemId = doc["result"]["userData"]["elemId"] | 0;
  strlcpy(a.elemType, doc["result"]["userData"]["elemType"] | "", sizeof(a.elemType));
  a.masterTs = doc["result"]["masterData"]["timeStamp"] | (uint64_t)0;
  if (!a.elemId || !a.elemType[0]) return false;
  saveCache(a);
  LOG_PRINTF("[untis] %s: elemId=%d type=%s\n", a.name, a.elemId, a.elemType);
  return true;
}

enum class DayResult { Error, NoLessons, AllCancelled, Ok };

DayResult fetchDay(const Account& a, const tm& day, char* start, char* end,
                   bool& startCancelled, bool& endCancelled) {
  char d[9];
  strftime(d, sizeof(d), "%Y%m%d", &day);

  JsonDocument req;
  req["id"] = "esp";
  req["jsonrpc"] = "2.0";
  req["method"] = "getTimetable2017";
  JsonObject p = req["params"].add<JsonObject>();
  p["id"] = a.elemId;
  p["type"] = a.elemType;
  p["startDate"] = atol(d);
  p["endDate"] = atol(d);
  p["masterDataTimestamp"] = a.masterTs;
  fillAuth(p, a);

  JsonDocument filter;
  JsonObject f = filter["result"]["timetable"]["periods"][0].to<JsonObject>();
  f["startDateTime"] = true;
  f["endDateTime"] = true;
  f["is"] = true;
  filter["error"] = true;

  JsonDocument doc;
  if (!rpc(a, "getTimetable2017", req, filter, doc)) {
    delay(1500);
    doc.clear();
    fillAuth(req["params"][0].as<JsonObject>(), a);   // neuer OTP und clientTime
    if (!rpc(a, "getTimetable2017", req, filter, doc)) return DayResult::Error;
  }

  start[0] = 0;
  end[0] = 0;
  char planStart[6] = {0};  // planned times including cancelled lessons
  char planEnd[6] = {0};
  JsonArray periods = doc["result"]["timetable"]["periods"].as<JsonArray>();
  for (JsonObject per : periods) {
    const char* sd = per["startDateTime"] | "";  // 2026-11-26T08:15Z (local time)
    const char* ed = per["endDateTime"] | "";
    const bool timesOk = strlen(sd) >= 16 && strlen(ed) >= 16;

    if (timesOk) {
      if (!planStart[0] || strncmp(sd + 11, planStart, 5) < 0) {
        strncpy(planStart, sd + 11, 5);
        planStart[5] = 0;
      }
      if (!planEnd[0] || strncmp(ed + 11, planEnd, 5) > 0) {
        strncpy(planEnd, ed + 11, 5);
        planEnd[5] = 0;
      }
    }

    bool cancelled = false;
    JsonArray flags = per["is"].as<JsonArray>();
    for (JsonVariant s : flags) {
      const char* v = s.as<const char*>();
      if (!v) continue;
      if (strcmp(v, "REGULAR") != 0) {
        LOG_PRINTF("[untis] %s %s: %s\n", a.name, sd, v);
      }
      if (strstr(v, "CANCEL") != nullptr) cancelled = true;
    }
    if (cancelled || !timesOk) continue;

    if (!start[0] || strncmp(sd + 11, start, 5) < 0) {
      strncpy(start, sd + 11, 5);
      start[5] = 0;
    }
    if (!end[0] || strncmp(ed + 11, end, 5) > 0) {
      strncpy(end, ed + 11, 5);
      end[5] = 0;
    }
  }
  startCancelled = start[0] && strcmp(start, planStart) != 0;
  endCancelled = end[0] && strcmp(end, planEnd) != 0;
  if (start[0]) return DayResult::Ok;
  if (planEnd[0]) {
    // Lessons exist but all are cancelled: hand over the planned end of the day
    strlcpy(end, planEnd, 6);
    return DayResult::AllCancelled;
  }
  return DayResult::NoLessons;  // no timetable entries at all (weekend, holiday)
}

}  // namespace

bool timeValid() {
  return time(nullptr) > 1700000000;
}

bool nextSchoolStart(Account& a, SchoolStart& out, int maxDays) {
  if (!a.elemId || !a.elemType[0]) {
    loadCache(a);
    if (!a.elemId || !a.elemType[0]) {
      if (!login(a)) return false;
    }
  }

  time_t now = time(nullptr);
  tm nowTm;
  localtime_r(&now, &nowTm);
  char nowHM[6];
  strftime(nowHM, sizeof(nowHM), "%H:%M", &nowTm);

  for (int i = 0; i < maxDays; ++i) {
    time_t t = now + (time_t)i * 86400;
    tm day;
    localtime_r(&t, &day);
    if (day.tm_wday == 0 || day.tm_wday == 6) continue;  // weekend

    char s[6], e[6];
    bool sc = false, ec = false;
    DayResult r = fetchDay(a, day, s, e, sc, ec);
    if (r == DayResult::Error) return false;

    if (i == 0) {
      // Today without any timetable entries: look at the next school day
      if (r == DayResult::NoLessons) continue;
      // Today cancelled and the planned school day is over: next school day
      if (r == DayResult::AllCancelled && strncmp(nowHM, e, 5) >= 0) continue;
    }

    if (r == DayResult::NoLessons || r == DayResult::AllCancelled) {
      // Cancelled day: show it as free (for today until the planned end)
      out = SchoolStart();
      out.valid = false;
      out.isToday = (i == 0);
      strftime(out.date, sizeof(out.date), "%Y-%m-%d", &day);
      return true;
    }

    if (i == 0 && strncmp(nowHM, e, 5) >= 0) continue;  // school day already over

    out.valid = true;
    out.isToday = (i == 0);
    strftime(out.date, sizeof(out.date), "%Y-%m-%d", &day);
    strlcpy(out.start, s, sizeof(out.start));
    strlcpy(out.end, e, sizeof(out.end));
    out.startCancelled = sc;
    out.endCancelled = ec;
    return true;
  }

  out.valid = false;
  return true;
}

}
