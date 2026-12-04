#include "http_json.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "log.h"

namespace http_json {

namespace {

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

constexpr int SMALL_RESPONSE_LIMIT = 24000;
constexpr uint32_t CHUNKED_STRING_MIN_HEAP = 49152;  // largest free block needed for getString

}  // namespace

bool request(const char* url, const Options& options, const JsonDocument& filter,
             JsonDocument& out) {
  WiFiClientSecure client;
  if (options.caCert) {
    client.setCACert(options.caCert);
  } else {
    client.setInsecure();  // TODO: provide a root CA via Options::caCert
  }

  HTTPClient http;
  http.setTimeout(options.timeoutMs);
  if (!http.begin(client, url)) return false;
  if (options.followRedirects) http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (options.contentType) http.addHeader("Content-Type", options.contentType);
  if (options.userAgent) http.addHeader("User-Agent", options.userAgent);
  http.addHeader("Accept-Encoding", "identity");
  const char* wanted[] = {"Transfer-Encoding"};
  http.collectHeaders(wanted, 1);

  int code = options.body ? http.POST(String(options.body)) : http.GET();
  if (code != 200) {
    LOG_PRINTF("[%s] HTTP %d (%s)\n", options.tag, code,
                  HTTPClient::errorToString(code).c_str());
    http.end();
    return false;
  }

  bool chunked = http.header("Transfer-Encoding").indexOf("chunked") >= 0;
  int size = http.getSize();
  [[maybe_unused]] uint32_t t0 = millis();  // only read by logging, gone in retail
  DeserializationError err;

  const bool fitsInMemory =
      size > 0 && (uint32_t)size + 16384 < (uint32_t)ESP.getMaxAllocHeap();
  const bool loadAsString =
      (!chunked && ((size > 0 && size < SMALL_RESPONSE_LIMIT) || fitsInMemory)) ||
      (chunked && ESP.getMaxAllocHeap() > CHUNKED_STRING_MIN_HEAP);

  if (loadAsString) {
    String payload = http.getString();
    err = deserializeJson(out, payload, DeserializationOption::Filter(filter));
    if (!err && out.isNull()) {
      LOG_PRINTF("[%s] empty result, payload %u bytes: %.80s\n", options.tag,
                 (unsigned)payload.length(), payload.c_str());
    }
  } else {
    WiFiClient& raw = http.getStream();
    uint32_t waitStart = millis();
    while (raw.connected() && !raw.available() && millis() - waitStart < 10000) delay(5);
    if (chunked) {
      ChunkedStream chunks(raw);
      err = deserializeJson(out, chunks, DeserializationOption::Filter(filter));
    } else {
      err = deserializeJson(out, raw, DeserializationOption::Filter(filter));
    }
  }

  if (err) {
    LOG_PRINTF("[%s] JSON: %s | http_size=%d chunked=%d heap=%u t=%lums\n", options.tag,
                  err.c_str(), size, chunked, (unsigned)ESP.getFreeHeap(),
                  (unsigned long)(millis() - t0));
    http.end();
    return false;
  }
  LOG_PRINTF("[%s] ok | http_size=%d chunked=%d heap=%u t=%lums\n", options.tag, size,
                chunked, (unsigned)ESP.getFreeHeap(), (unsigned long)(millis() - t0));
  http.end();
  return true;
}

}  // namespace http_json