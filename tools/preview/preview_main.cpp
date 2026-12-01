#include <Arduino.h>
#include <Adafruit_GFX.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "calendar_render.h"
#include "frost_render.h"
#include "frost_rule.h"
#include "dwd_format.h"
#include "dwd_render.h"
#include "fuel_format.h"
#include "fuel_render.h"
#include "gif_encoder.h"
#include "school_display.h"
#include "weather_render.h"
#include "transit_render.h"

namespace {

constexpr int PANEL_WIDTH = 64;
constexpr int PANEL_HEIGHT = 16;
constexpr int SCALE = 4;
constexpr int GAP = 2;
constexpr int SHEET_FRAMES = 8;  // columns in the contact sheet, frames are sampled evenly

struct TestCase {
  std::string name;
  int frames;
  uint16_t delayCs;
  std::function<void(GFXcanvas16&, int)> render;
};

untis::SchoolStart makeStart(bool valid, bool isToday, const char* date, const char* start,
                             const char* end = "", bool startCancelled = false, bool endCancelled = false) {
  untis::SchoolStart s;
  s.valid = valid;
  s.isToday = isToday;
  snprintf(s.date, sizeof(s.date), "%s", date);
  snprintf(s.start, sizeof(s.start), "%s", start);
  snprintf(s.end, sizeof(s.end), "%s", end);
  s.startCancelled = startCancelled;
  s.endCancelled = endCancelled;
  return s;
}

void addWeatherPage(std::vector<TestCase>& cases, const std::string& name,
                    const weather::Conditions& conditions, weather::Page page) {
  cases.push_back({name, weather::ANIMATION_FRAMES, weather::FRAME_DELAY_CS,
                   [conditions, page](GFXcanvas16& c, int phase) {
                     weather::render(c, conditions, phase, page);
                   }});
}

void addWeather(std::vector<TestCase>& cases, const char* name, weather::Conditions now,
                weather::Conditions forecast) {
  addWeatherPage(cases, std::string("weather_") + name, now, weather::Page::Current);
  addWeatherPage(cases, std::string("weather_") + name + "_forecast", forecast,
                 weather::Page::Forecast);
}

void addSchool(std::vector<TestCase>& cases, const char* name, const untis::SchoolStart& info,
               char initial, uint16_t color) {
  cases.push_back({std::string("school_") + name, school::FRAMES, school::FRAME_DELAY_CS,
                   [info, initial, color](GFXcanvas16& c, int phase) {
                     school::render(c, info, initial, color, phase);
                   }});
}

void addTransit(std::vector<TestCase>& cases, const char* name, transit::Status status,
                int hour, int minute, int delayMinutes, const char* badge = "S1",
                uint16_t color = transit::COLOR_TRAIN) {
  transit::Departure dep;
  dep.status = status;
  dep.plannedHour = hour;
  dep.plannedMinute = minute;
  dep.delayMinutes = delayMinutes;
  cases.push_back({std::string("transit_") + name, transit::FRAMES, transit::FRAME_DELAY_CS,
                   [dep, badge, color](GFXcanvas16& c, int phase) {
                     transit::render(c, dep, badge, color, phase);
                   }});
}

void addCalendar(std::vector<TestCase>& cases, const char* name, calendar::Kind kind,
                 const char* line1, const char* title) {
  calendar::Item item;
  item.kind = kind;
  snprintf(item.line1, sizeof(item.line1), "%s", line1);
  snprintf(item.title, sizeof(item.title), "%s", title);
  cases.push_back({std::string("calendar_") + name, calendar::frameCount(item),
                   calendar::FRAME_DELAY_CS, [item](GFXcanvas16& c, int phase) {
                     calendar::render(c, item, phase);
                   }});
}

// Runs the frost rule on a 12 hour night (20:00 .. 07:00) and adds the panel only if it fires.
void addFrost(std::vector<TestCase>& cases, const char* name, int month,
              const std::vector<float>& nightTemps) {
  std::vector<frost::HourPoint> points;
  for (size_t i = 0; i < nightTemps.size(); i++) {
    points.push_back({month, static_cast<int>((frost::NIGHT_START_HOUR + i) % 24), nightTemps[i]});
  }
  frost::Item item;
  const bool fires = frost::isFullFrostNight(points.data(), static_cast<int>(points.size()), 0,
                                             item.minTemperature);
  std::cout << "[frost] " << name << ": " << (fires ? "warning" : "no warning") << "\n";
  if (!fires) return;
  cases.push_back({std::string("frost_") + name, frost::frameCount(item), frost::FRAME_DELAY_CS,
                   [item](GFXcanvas16& c, int phase) { frost::render(c, item, phase); }});
}

// Builds the item like dwd::parseWorst does, from raw Bright Sky field values.
void addDwd(std::vector<TestCase>& cases, const char* name, const char* severity, int eventCode,
            const char* event, const char* onset, const char* expires, const char* now) {
  dwd::Item item;
  item.level = dwd::levelOf(severity);
  item.icon = dwd::iconOf(eventCode);
  snprintf(item.event, sizeof(item.event), "%s", event);
  dwd::formatWindow(onset, expires, now, item.window, sizeof(item.window));
  cases.push_back({std::string("dwd_") + name, dwd::frameCount(item), dwd::FRAME_DELAY_CS,
                   [item](GFXcanvas16& c, int phase) { dwd::render(c, item, phase); }});
}

// Builds the item like fuel::update does, from the raw prices.php e5 values.
void addFuel(std::vector<TestCase>& cases, const char* name, float previous, float price,
             bool open, int hour, int minute) {
  fuel::Item item;
  item.priceMilli = fuel::toMilli(price);
  item.trend = fuel::trendOf(fuel::toMilli(previous), item.priceMilli);
  item.open = open;
  item.hour = hour;
  item.minute = minute;
  cases.push_back({std::string("fuel_") + name, fuel::FRAMES, fuel::FRAME_DELAY_CS,
                   [item](GFXcanvas16& c, int phase) { fuel::render(c, item, phase); }});
}

std::vector<TestCase> buildCases() {
  std::vector<TestCase> cases;

  addWeather(cases, "clear_21_5", {21.5f, 0, 18, 45}, {14.2f, 61, 22, 0});
  addWeather(cases, "partly_9_4", {9.4f, 2, 7, 0}, {12.0f, 0, 11, 0});
  addWeather(cases, "fog_minus3", {-3.0f, 45, 23, 15}, {-5.8f, 45, 3, 0});
  addWeather(cases, "snow_minus12", {-12.3f, 73, 6, 45}, {-14.0f, 73, 10, 0});
  addWeather(cases, "thunder_18", {18.0f, 95, 15, 10}, {20.0f, 3, 19, 0});

  addSchool(cases, "ronja_mon_0805", makeStart(true, true, "2026-11-30", "08:05", "13:25"), 'R',
            school::COLOR_RONJA);
  addSchool(cases, "ronja_tue_0755", makeStart(true, true, "2026-12-01", "07:55", "15:25"), 'R',
            school::COLOR_RONJA);
  addSchool(cases, "ronja_wed_1205", makeStart(true, true, "2026-12-02", "12:05", "16:27"), 'R',
            school::COLOR_RONJA);
  addSchool(cases, "madita_thu_0815", makeStart(true, false, "2026-12-03", "08:15", "11:40"), 'M',
            school::COLOR_MADITA);
  addSchool(cases, "madita_fri_1030", makeStart(true, false, "2026-11-27", "10:30", "14:30"), 'M',
            school::COLOR_MADITA);
  // Glyph coverage: all digits 0-9 and the two-digit hour width
  addSchool(cases, "digits_1234", makeStart(true, true, "2026-11-28", "12:34", "12:34"), 'R',
            school::COLOR_RONJA);
  addSchool(cases, "digits_0567", makeStart(true, true, "2026-11-29", "05:67", "05:67"), 'R',
            school::COLOR_RONJA);
  addSchool(cases, "digits_0890", makeStart(true, true, "2026-11-30", "08:90", "08:90"), 'M',
            school::COLOR_MADITA);
  addSchool(cases, "madita_free", makeStart(false, false, "2026-11-30", ""), 'M', school::COLOR_MADITA);
  addSchool(cases, "madita_thu_0815_startC", makeStart(true, false, "2026-12-03", "08:15", "11:40", true, false), 'M',
            school::COLOR_MADITA);
  addSchool(cases, "ronja_wed_1205_endC", makeStart(true, true, "2026-12-02", "12:05", "16:27", false, true), 'R',
            school::COLOR_RONJA);
  addSchool(cases, "ronja_mon_0805_bothC", makeStart(true, true, "2026-11-30", "08:05", "13:25", true, true), 'R',
            school::COLOR_RONJA);

  using transit::Status;
  addTransit(cases, "s1_ontime", Status::OnTime, 8, 45, 0);
  addTransit(cases, "s1_late_1", Status::Delayed, 8, 45, 1);
  addTransit(cases, "s1_late_4", Status::Delayed, 8, 45, 4);
  addTransit(cases, "s1_late_12", Status::Delayed, 8, 45, 12);
  addTransit(cases, "s1_cancelled", Status::Cancelled, 8, 45, 0);
  addTransit(cases, "s1_unknown", Status::Unknown, 8, 45, 0);
  addTransit(cases, "s1_notfound", Status::NotFound, -1, -1, 0);
  addTransit(cases, "s1_late_7_hour", Status::Delayed, 7, 7, 7);
  addTransit(cases, "bus_unknown", Status::Unknown, 7, 37, 0, "131", transit::rgb565(80, 140, 255));

  // Calendar items, mirrors the "items" JSON of the Python prototype
  using calendar::Kind;
  addCalendar(cases, "advent", Kind::Observance, "Morgen", "Erster Advent");
  addCalendar(cases, "doctor", Kind::Event, "Mo 09:30", "Hausarzt Gespräch, Bericht");
  addCalendar(cases, "ballet", Kind::Event, "Fr 16:15", "Madita Ballett");
  addCalendar(cases, "birthday", Kind::Birthday, "Heute", "Stefan GB");
  addCalendar(cases, "holiday", Kind::Holiday, "Fr", "Erster Weihnachtstag");
  addCalendar(cases, "umlaut", Kind::Event, "Mi", "Müll Straße Äpfel");
  addCalendar(cases, "long_line1", Kind::Event, "Morgen 09:30", "Zahnarzt");

  // Garden frost: only nights completely below 0 in November and March show a panel
  addFrost(cases, "nov_minus4", 11, {-0.5f, -1, -1.5f, -2, -2.5f, -3, -3.5f, -4, -3.8f, -3, -2, -1});
  addFrost(cases, "mar_minus0_3", 3, {-0.1f, -0.2f, -0.3f, -0.3f, -0.3f, -0.3f, -0.2f, -0.2f, -0.2f,
                                       -0.1f, -0.1f, -0.1f});
  addFrost(cases, "nov_minus12", 11, {-8, -9, -10, -11, -12, -12, -11.6f, -11, -10, -9, -8, -7});
  addFrost(cases, "nov_one_hour_above", 11, {0.2f, -1, -2, -3, -4, -4, -4, -4, -3, -2, -1, -1});
  addFrost(cases, "dec_minus5", 12, {-5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5});
  
  // DWD alerts, "now" is Monday 2026-11-30 12:00
  const char* now = "2026-11-30T12:00";
  addDwd(cases, "frost_minor", "minor", 22, "FROST", "2026-11-30T19:00:00+01:00",
         "2026-12-01T11:00:00+01:00", now);
  addDwd(cases, "wind_moderate", "moderate", 51, "WINDBÖEN", "2026-11-30T08:00:00+01:00",
         "2026-11-30T18:00:00+01:00", now);
  addDwd(cases, "storm_severe", "severe", 53, "SCHWERE STURMBÖEN", "2026-11-30T10:00:00+01:00",
         "2026-12-01T06:00:00+01:00", now);
  addDwd(cases, "thunder_extreme", "extreme", 46,
         "EXTREM HEFTIGES GEWITTER mit ORKANBÖEN und HAGEL", "2026-11-30T11:00:00+01:00",
         "2026-11-30T16:00:00+01:00", now);
  addDwd(cases, "rain_upcoming", "moderate", 63, "DAUERREGEN", "2026-12-01T06:00:00+01:00",
         "2026-12-02T06:00:00+01:00", now);
  addDwd(cases, "snow", "moderate", 71, "SCHNEEFALL", "2026-11-30T09:00:00+01:00",
         "2026-11-30T21:00:00+01:00", now);
  addDwd(cases, "fog", "moderate", 59, "NEBEL", "2026-11-30T05:00:00+01:00",
         "2026-11-30T13:00:00+01:00", now);
  addDwd(cases, "heat", "severe", 247, "HITZE", "2026-11-30T11:00:00+01:00",
         "2026-11-30T19:00:00+01:00", now);
  addDwd(cases, "unknown_code", "moderate", 999, "TEST", "", "", now);

  // E5 prices, fetched hourly at an odd minute
  addFuel(cases, "same", 1.809f, 1.809f, true, 14, 17);
  addFuel(cases, "up", 1.749f, 1.809f, true, 15, 17);
  addFuel(cases, "down", 1.869f, 1.759f, true, 16, 17);
  addFuel(cases, "closed", 1.809f, 1.809f, false, 22, 17);
  addFuel(cases, "first_fetch", 0.0f, 1.699f, true, 7, 3);
  addFuel(cases, "digits_2_345", 2.345f, 2.345f, true, 8, 56);
  addFuel(cases, "digits_1_067", 1.067f, 1.067f, true, 9, 41);
  addFuel(cases, "invalid", 0.0f, 0.0f, true, -1, -1);

  return cases;
}

struct Rgb {
  uint8_t r, g, b;
};

Rgb toRgb(uint16_t c) {
  return {static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31),
          static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63),
          static_cast<uint8_t>((c & 0x1F) * 255 / 31)};
}

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
  }
  return ~crc;
}

void putBe32(std::vector<uint8_t>& out, uint32_t v) {
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back((v >> shift) & 0xFF);
}

void appendChunk(std::vector<uint8_t>& png, const char* type, const std::vector<uint8_t>& data) {
  putBe32(png, static_cast<uint32_t>(data.size()));
  std::vector<uint8_t> body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  png.insert(png.end(), body.begin(), body.end());
  putBe32(png, crc32(body.data(), body.size()));
}

// Writes an uncompressed RGB PNG (stored deflate blocks), no external library needed.
bool writePng(const std::string& path, int width, int height, const std::vector<Rgb>& pixels) {
  std::vector<uint8_t> raw;
  for (int y = 0; y < height; y++) {
    raw.push_back(0);
    for (int x = 0; x < width; x++) {
      const Rgb& p = pixels[y * width + x];
      raw.push_back(p.r);
      raw.push_back(p.g);
      raw.push_back(p.b);
    }
  }

  std::vector<uint8_t> z = {0x78, 0x01};
  size_t pos = 0;
  while (pos < raw.size()) {
    size_t n = std::min<size_t>(65535, raw.size() - pos);
    bool last = pos + n >= raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(n & 0xFF);
    z.push_back(n >> 8);
    z.push_back(~n & 0xFF);
    z.push_back((~n >> 8) & 0xFF);
    z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
    pos += n;
  }
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) {
    a = (a + v) % 65521;
    b = (b + a) % 65521;
  }
  putBe32(z, (b << 16) | a);

  std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  std::vector<uint8_t> ihdr;
  putBe32(ihdr, width);
  putBe32(ihdr, height);
  ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
  appendChunk(png, "IHDR", ihdr);
  appendChunk(png, "IDAT", z);
  appendChunk(png, "IEND", {});

  std::ofstream file(path, std::ios::binary);
  if (!file) return false;
  file.write(reinterpret_cast<const char*>(png.data()), png.size());
  return file.good();
}

bool writeFile(const std::string& path, const std::vector<uint8_t>& data) {
  std::ofstream file(path, std::ios::binary);
  if (!file) return false;
  file.write(reinterpret_cast<const char*>(data.data()), data.size());
  return file.good();
}

}  // namespace

int main(int argc, char** argv) {
  const std::filesystem::path outDir = argc > 1 ? argv[1] : "preview_out";
  std::filesystem::create_directories(outDir);

  const std::vector<TestCase> cases = buildCases();

  const int cellW = PANEL_WIDTH * SCALE + GAP;
  const int cellH = PANEL_HEIGHT * SCALE + GAP;
  const int sheetW = cellW * SHEET_FRAMES;
  const int sheetH = cellH * static_cast<int>(cases.size());
  std::vector<Rgb> sheet(sheetW * sheetH, Rgb{40, 40, 40});

  GFXcanvas16 canvas(PANEL_WIDTH, PANEL_HEIGHT);
  int failures = 0;

  for (size_t row = 0; row < cases.size(); row++) {
    const TestCase& test = cases[row];
    std::vector<gif_upload::Frame> frames;

    for (int phase = 0; phase < test.frames; phase++) {
      test.render(canvas, phase);
      const uint16_t* pixels = canvas.getBuffer();
      frames.emplace_back(pixels, pixels + PANEL_WIDTH * PANEL_HEIGHT);

      // The contact sheet only shows evenly sampled frames to keep it small.
      for (int col = 0; col < SHEET_FRAMES; col++) {
        if (phase != col * test.frames / SHEET_FRAMES) continue;
        for (int y = 0; y < PANEL_HEIGHT * SCALE; y++) {
          for (int x = 0; x < PANEL_WIDTH * SCALE; x++) {
            Rgb color = toRgb(pixels[(y / SCALE) * PANEL_WIDTH + (x / SCALE)]);
            sheet[(row * cellH + y) * sheetW + col * cellW + x] = color;
          }
        }
      }
    }

    std::vector<uint8_t> gif = gif_upload::encode(frames, PANEL_WIDTH, PANEL_HEIGHT, test.delayCs);
    if (gif.empty()) {
      std::cout << "[FAIL] " << test.name << ": GIF encoding failed\n";
      failures++;
      continue;
    }
    writeFile((outDir / (test.name + ".gif")).string(), gif);
    std::cout << "[ok]   " << test.name << ": " << gif.size() << " bytes\n";
  }

  const std::string sheetPath = (outDir / "contact_sheet.png").string();
  if (!writePng(sheetPath, sheetW, sheetH, sheet)) {
    std::cout << "[FAIL] could not write " << sheetPath << "\n";
    failures++;
  }

  std::cout << "Output: " << std::filesystem::absolute(outDir).string() << "\n";
  return failures == 0 ? 0 : 1;
}