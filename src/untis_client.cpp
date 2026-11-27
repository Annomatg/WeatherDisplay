#include "untis_client.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <WiFiClient.h>
#include <time.h>

#include "mbedtls/md.h"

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

class ChunkedStream : public Stream {
 public:
  explicit ChunkedStream(Stream& s) : s_(s) {}

  int available() override { return done_ ? 0 : (remaining_ > 0 ? s_.available() : 0); }
  int peek() override { return -1; }  // wird von ArduinoJson nicht benutzt
  size_t write(uint8_t) override { return 0; }

  int read() override {
    if (remaining_ == 0 && !advance()) return -1;
    int c = readByte();
    if (c < 0) { done_ = true; return -1; }
    total_++;
    if (--remaining_ == 0) needCrlf_ = true;
    return c;
  }

  size_t readBytes(char* buf, size_t len) override {
    size_t n = 0;
    while (n < len) {
      if (remaining_ == 0 && !advance()) break;
      size_t want = len - n;
      if (want > remaining_) want = remaining_;
      size_t got = s_.readBytes(buf + n, want);
      if (got == 0) { done_ = true; break; }
      n += got;
      total_ += got;
      remaining_ -= got;
      if (remaining_ == 0) needCrlf_ = true;
    }
    return n;
  }

 private:
  Stream& s_;
  size_t remaining_ = 0;
  bool needCrlf_ = false;
  bool done_ = false;

  int readByte() {
    uint32_t t = millis();
    while (!s_.available()) {
      if (millis() - t > 15000) return -1;
      delay(1);
    }
    return s_.read();
  }

  bool advance() {
    if (done_) return false;
    if (needCrlf_) { readByte(); readByte(); needCrlf_ = false; }
    char line[16];
    int n = 0;
    while (n == 0) {
      for (;;) {
        int c = readByte();
        if (c < 0) { done_ = true; return false; }
        if (c == '\n') break;
        if (c != '\r' && n < 15) line[n++] = (char)c;
      }
    }
    line[n] = 0;
    remaining_ = strtoul(line, nullptr, 16);
    if (remaining_ == 0) { done_ = true; return false; }
    return true;
  }

 public:
  size_t total() const { return total_; }
  bool finished() const { return done_; }
 private:
  size_t total_ = 0;
};

bool rpc(const Account& a, const char* method, const JsonDocument& req,
         const JsonDocument& filter, JsonDocument& out) {
  String body;
  serializeJson(req, body);
  String url = String("https://") + a.host + "/WebUntis/jsonrpc_intern.do?m=" + method +
               "&school=" + a.school + "&v=i2.2";

  WiFiClientSecure client;
  client.setInsecure();  // TODO: Root-CA per setCACert() hinterlegen
  HTTPClient http;
  http.setTimeout(20000);
  if (!http.begin(client, url)) return false;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("User-Agent", "Untis/5.0");
  const char* wanted[] = {"Transfer-Encoding"};
  http.collectHeaders(wanted, 1);

  int code = http.POST(body);
  if (code != 200) {
    Serial.printf("[untis] %s HTTP %d\n", a.name, code);
    http.end();
    return false;
  }

  bool chunked = http.header("Transfer-Encoding").indexOf("chunked") >= 0;
  int size = http.getSize();
  uint32_t t0 = millis();
  DeserializationError err;

  if (!chunked && size > 0 && size < 24000) {
    // Small response: read it completely, HTTPClient waits for all bytes
    String payload = http.getString();
    err = deserializeJson(out, payload, DeserializationOption::Filter(filter));
  } else {
    WiFiClient& raw = http.getStream();
    uint32_t w = millis();
    while (raw.connected() && !raw.available() && millis() - w < 10000) delay(5);
    if (chunked) {
      ChunkedStream chunks(raw);
      err = deserializeJson(out, chunks, DeserializationOption::Filter(filter));
    } else {
      err = deserializeJson(out, raw, DeserializationOption::Filter(filter));
    }
  }
  
  if (err) {
    Serial.printf("[untis] %s JSON: %s | http_size=%d chunked=%d heap=%u t=%lums\n",
                  a.name, err.c_str(), size, chunked, (unsigned)ESP.getFreeHeap(),
                  (unsigned long)(millis() - t0));
    http.end();
    return false;
  }
  http.end();

  if (!out["error"].isNull()) {
    Serial.printf("[untis] %s API: %s\n", a.name, out["error"]["message"] | "?");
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
  Serial.printf("[untis] %s: elemId=%d type=%s\n", a.name, a.elemId, a.elemType);
  return true;
}

enum class DayResult { Error, NoLessons, Ok };

DayResult fetchDay(const Account& a, const tm& day, char* start, char* end) {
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
  JsonArray periods = doc["result"]["timetable"]["periods"].as<JsonArray>();
  for (JsonObject per : periods) {
    // LOG entries
    // Serial.printf("[untis] %s period %s -> %s is=%s\n", a.name,
    //               per["startDateTime"] | "?", per["endDateTime"] | "?",
    //               per["is"].as<String>().c_str());

    bool cancelled = false;
    JsonArray flags = per["is"].as<JsonArray>();
    for (JsonVariant s : flags) {
      const char* v = s.as<const char*>();
      if (!v) continue;
      if (strcmp(v, "REGULAR") != 0) {
        Serial.printf("[untis] %s %s: %s\n", a.name, per["startDateTime"] | "?", v);
      }
      if (strstr(v, "CANCEL") != nullptr) cancelled = true;
    }
    if (cancelled) continue;

    const char* sd = per["startDateTime"] | "";  // 2026-11-26T08:15Z (Ortszeit)
    const char* ed = per["endDateTime"] | "";
    if (strlen(sd) < 16 || strlen(ed) < 16) continue;
    if (!start[0] || strncmp(sd + 11, start, 5) < 0) {
      strncpy(start, sd + 11, 5);
      start[5] = 0;
    }
    if (!end[0] || strncmp(ed + 11, end, 5) > 0) {
      strncpy(end, ed + 11, 5);
      end[5] = 0;
    }
  }
  return start[0] ? DayResult::Ok : DayResult::NoLessons;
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
    if (day.tm_wday == 0 || day.tm_wday == 6) continue;  // Wochenende

    char s[6], e[6];
    DayResult r = fetchDay(a, day, s, e);
    if (r == DayResult::Error) return false;
    if (r == DayResult::NoLessons) continue;
    if (i == 0 && strncmp(nowHM, e, 5) >= 0) continue;  // Schultag schon vorbei

    out.valid = true;
    out.isToday = (i == 0);
    strftime(out.date, sizeof(out.date), "%Y-%m-%d", &day);
    strlcpy(out.start, s, sizeof(out.start));
    strlcpy(out.end, e, sizeof(out.end));
    return true;
  }

  out.valid = false;
  return true;
}

}
