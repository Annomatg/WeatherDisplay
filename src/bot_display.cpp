#include "bot_display.h"

#include <Arduino.h>
#include <AnimatedGIF.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <time.h>

#include <memory>
#include <new>
#include <vector>

#include "bot_scale.h"
#include "device_setup.h"
#include "gif_upload.h"
#include "http_json.h"
#include "bot_overlay.h"
#include "log.h"

namespace bot {

namespace {

constexpr const char* RANDOM_URL = "https://pixabots.com/api/pixabot/random?format=json";
constexpr const char* BOT_URL = "https://pixabots.com/api/pixabot/";
constexpr const char* BOT_QUERY = "?animated=true&size=32&bg=%23000000";
constexpr size_t MAX_DOWNLOAD_BYTES = 16 * 1024;
constexpr uint32_t MIN_HEAP_DOWNLOAD = 20 * 1024;  // checked while TLS is open
constexpr uint32_t MIN_FREE_HEAP_DECODE = 70 * 1024;  // checked after the download, tune via log
constexpr int MAX_FRAMES = 24;
constexpr int MAX_ATTEMPTS = 3;
constexpr int MAX_PALETTE_COLORS = 16;
constexpr int DEFAULT_DELAY_MS = 70;

constexpr uint16_t OVERLAY_WEEKDAY_COLOR = 0xFFFF;  // white
constexpr uint16_t OVERLAY_DATE_COLOR = 0xFFE0;     // yellow
const std::vector<uint16_t> OVERLAY_COLORS = {OVERLAY_WEEKDAY_COLOR, OVERLAY_DATE_COLOR};

// Renders weekday and date once per GIF and copies them into the middle of every frame.
void dateOverlay(uint16_t* panel, int frameIndex) {
  static GFXcanvas16 block(OVERLAY_W, PANEL_H);
  if (frameIndex == 0) {
    struct tm t;
    if (getLocalTime(&t, 0)) {
      drawDateBlock(block, t.tm_wday, t.tm_mday, t.tm_mon + 1, OVERLAY_WEEKDAY_COLOR,
                    OVERLAY_DATE_COLOR);
    } else {
      block.fillScreen(0);
    }
  }
  const uint16_t* src = block.getBuffer();
  for (int y = 0; y < PANEL_H; y++)
    for (int x = 0; x < OVERLAY_W; x++)
      panel[y * PANEL_W + OVERLAY_X + x] = src[y * OVERLAY_W + x];
}

OverlayFn overlay = dateOverlay;

uint32_t lastUploadedDay = 0;

uint32_t todayKey() {
  struct tm t;
  if (!getLocalTime(&t, 0) || t.tm_year + 1900 < 2024) return 0;
  return (uint32_t)(t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

bool isValidId(const char* id) {
  size_t len = strlen(id);
  if (len == 0 || len > 16) return false;
  for (size_t i = 0; i < len; i++)
    if (!isalnum((unsigned char)id[i])) return false;
  return true;
}

String loadCachedId(uint32_t day) {
  Preferences prefs;
  prefs.begin("bot", false);
  String id = prefs.getUInt("day", 0) == day ? prefs.getString("id", "") : String();
  prefs.end();
  return id;
}

void saveId(uint32_t day, const String& id) {
  Preferences prefs;
  prefs.begin("bot", false);
  prefs.putUInt("day", day);
  prefs.putString("id", id);
  prefs.end();
}

void clearId() {
  Preferences prefs;
  prefs.begin("bot", false);
  prefs.putUInt("day", 0);
  prefs.end();
}

bool fetchRandomId(String& id) {
  JsonDocument filter;
  filter["id"] = true;
  JsonDocument doc;
  http_json::Options options;
  options.tag = "bot";
  options.userAgent = "WeatherDisplay/1.0";
  if (!http_json::request(RANDOM_URL, options, filter, doc)) return false;
  const char* value = doc["id"] | "";
  if (!isValidId(value)) return false;
  id = value;
  return true;
}

// Collects the response body into a vector with a hard size limit.
class VectorSink : public Stream {
 public:
  VectorSink(std::vector<uint8_t>& out, size_t limit) : out_(out), limit_(limit) {}

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t* buffer, size_t size) override {
    if (out_.size() + size > limit_) {
      overflow_ = true;
      return 0;
    }
    out_.insert(out_.end(), buffer, buffer + size);
    return size;
  }
  bool overflow() const { return overflow_; }

 private:
  std::vector<uint8_t>& out_;
  size_t limit_;
  bool overflow_ = false;
};

bool download(const String& id, std::vector<uint8_t>& out) {
  WiFiClientSecure client;
  client.setInsecure();  // same as the other fetchers, see TODO in http_json
  HTTPClient http;
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  String url = String(BOT_URL) + id + BOT_QUERY;
  if (!http.begin(client, url)) return false;

  int code = http.GET();
  if (code != 200) {
    LOG_PRINTF("[bot] HTTP %d (%s)\n", code, HTTPClient::errorToString(code).c_str());
    http.end();
    return false;
  }

  int size = http.getSize();  // -1 when chunked
  if (size > (int)MAX_DOWNLOAD_BYTES || ESP.getMaxAllocHeap() < MIN_HEAP_DOWNLOAD) {
    LOG_PRINTF("[bot] too big or low heap: size=%d max=%u\n", size,
                (unsigned)ESP.getMaxAllocHeap());
    http.end();
    return false;
  }
  if (size > 0) out.reserve(size);

  VectorSink sink(out, MAX_DOWNLOAD_BYTES);
  int written = http.writeToStream(&sink);
  http.end();
  bool ok = written > 0 && !sink.overflow() && out.size() > 6 && memcmp(out.data(), "GIF8", 4) == 0;
  LOG_PRINTF("[bot] downloaded %u bytes, ok=%d\n", (unsigned)out.size(), ok);
  return ok;
}

struct DecodeState {
  uint16_t canvas[SRC_SIZE * SRC_SIZE];
  uint16_t tile[TILE_SIZE * TILE_SIZE];
  uint16_t panel[PANEL_W * PANEL_H];
  int linesDrawn;
  int frameX, frameY, frameW, frameH;
  int disposal;
};

// Draws one decoded line into the persistent 32x32 canvas, skipping transparent pixels.
void drawLine(GIFDRAW* draw) {
  DecodeState* state = static_cast<DecodeState*>(draw->pUser);
  int y = draw->iY + draw->y;
  if (y < 0 || y >= SRC_SIZE) return;
  state->linesDrawn++;
  state->frameX = draw->iX;
  state->frameY = draw->iY;
  state->frameW = draw->iWidth;
  state->frameH = draw->iHeight;
  state->disposal = draw->ucDisposalMethod;
  for (int x = 0; x < draw->iWidth; x++) {
    int cx = draw->iX + x;
    if (cx < 0 || cx >= SRC_SIZE) continue;
    uint8_t index = draw->pPixels[x];
    if (draw->ucHasTransparency && index == draw->ucTransparent) continue;
    state->canvas[y * SRC_SIZE + cx] = draw->pPalette[index];
  }
}

void clearFrameRect(DecodeState& state) {
  for (int y = state.frameY; y < state.frameY + state.frameH && y < SRC_SIZE; y++)
    for (int x = state.frameX; x < state.frameX + state.frameW && x < SRC_SIZE; x++)
      state.canvas[y * SRC_SIZE + x] = BACKGROUND;
}

bool buildFrames(const std::vector<uint8_t>& data, std::vector<gif_upload::Frame>& frames,
                 uint16_t& delayCs) {
  std::unique_ptr<AnimatedGIF> gif(new (std::nothrow) AnimatedGIF());
  std::unique_ptr<DecodeState> state(new (std::nothrow) DecodeState());
  if (!gif || !state) {
    LOG_PRINTLN("[bot] out of memory");
    return false;
  }
  std::fill(state->canvas, state->canvas + SRC_SIZE * SRC_SIZE, BACKGROUND);

  gif->begin(GIF_PALETTE_RGB565_LE);
  if (!gif->open(const_cast<uint8_t*>(data.data()), (int)data.size(), drawLine)) {
    LOG_PRINTF("[bot] gif open failed (%d)\n", gif->getLastError());
    return false;
  }
  if (gif->getCanvasWidth() != SRC_SIZE || gif->getCanvasHeight() != SRC_SIZE) {
    LOG_PRINTLN("[bot] unexpected gif size");
    gif->close();
    return false;
  }

  int firstDelayMs = 0;
  while ((int)frames.size() < MAX_FRAMES) {
    int delayMs = 0;
    state->linesDrawn = 0;
    int rc = gif->playFrame(false, &delayMs, state.get());
    if (state->linesDrawn > 0) {
      downscaleDetail(state->canvas, state->tile);
      composePanel(state->tile, state->panel);
      frames.emplace_back(state->panel, state->panel + PANEL_W * PANEL_H);
      if (firstDelayMs == 0) firstDelayMs = delayMs;
      if (state->disposal == 2) clearFrameRect(*state);
    }
    if (rc <= 0) break;
  }
  gif->close();

  if (frames.empty()) return false;
  int ms = firstDelayMs > 0 ? firstDelayMs : DEFAULT_DELAY_MS;
  delayCs = (uint16_t)std::max(2, ms / 10);
  LOG_PRINTF("[bot] %u frames, delay %u cs\n", (unsigned)frames.size(), (unsigned)delayCs);
  return true;
}

}  // namespace

void setOverlay(OverlayFn fn) { overlay = fn; }

void invalidate() { lastUploadedDay = 0; }

bool update(uint8_t slot) {
  uint32_t today = todayKey();
  if (today == 0) {
    LOG_PRINTLN("[bot] time not valid yet");
    return false;
  }
  if (today == lastUploadedDay) return true;

  for (int attempt = 0; attempt < MAX_ATTEMPTS; attempt++) {
    String id = attempt == 0 ? loadCachedId(today) : String();
    if (id.isEmpty()) {
      if (!fetchRandomId(id)) return false;  // network problem, retry later
      saveId(today, id);
    }
    LOG_PRINTF("[bot] id %s\n", id.c_str());

    std::vector<uint8_t> data;
    if (!download(id, data)) {
      clearId();
      continue;
    }

    LOG_PRINTF("[bot] before decode: free=%u max=%u\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap());
    if (ESP.getFreeHeap() < MIN_FREE_HEAP_DECODE) {
      LOG_PRINTLN("[bot] not enough heap to decode, retry later");
      return false;
    }

    std::vector<gif_upload::Frame> frames;
    uint16_t delayCs = 7;
    bool built = buildFrames(data, frames, delayCs);
    std::vector<uint8_t>().swap(data);  // free the download buffer before encoding
    if (!built) {
      clearId();
      continue;
    }

    if (overlay) {
      for (size_t i = 0; i < frames.size(); i++) overlay(frames[i].data(), (int)i);
    }
    reducePalette(frames, MAX_PALETTE_COLORS, overlay ? OVERLAY_COLORS : std::vector<uint16_t>());

    std::vector<uint8_t> gif = gif_upload::encode(frames, PANEL_W, PANEL_H, delayCs);
    std::vector<gif_upload::Frame>().swap(frames);
    if (gif.empty()) {
      clearId();
      continue;
    }
    LOG_PRINTF("[bot] gif %u bytes\n", (unsigned)gif.size());

    if (!device::connectPanel()) return false;
    if (!gif_upload::upload(gif, slot)) return false;  // keep the id, retry later
    lastUploadedDay = today;
    return true;
  }
  return false;
}

}  // namespace bot