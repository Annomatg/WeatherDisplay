// http_json.h (firmware only)
#pragma once
#include <ArduinoJson.h>

namespace http_json {

struct Options {
  const char* tag = "http";           // used in log lines
  const char* body = nullptr;         // POST body, GET if null
  const char* contentType = nullptr;
  const char* userAgent = nullptr;
  uint32_t timeoutMs = 20000;
  const char* caCert = nullptr;       // PEM root certificate, null = setInsecure()
  bool followRedirects = false;       // needed for Apps Script web apps
};

// Streams the response through a filter into `out`. Handles chunked encoding.
bool request(const char* url, const Options& options, const JsonDocument& filter,
             JsonDocument& out);

}  // namespace http_json