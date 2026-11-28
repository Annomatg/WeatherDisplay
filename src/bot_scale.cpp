#include "bot_scale.h"

#include <algorithm>

namespace bot {

namespace {

int distanceSq(uint16_t a, uint16_t b) {
  int ar = ((a >> 11) & 0x1F) * 255 / 31;
  int ag = ((a >> 5) & 0x3F) * 255 / 63;
  int ab = (a & 0x1F) * 255 / 31;
  int br = ((b >> 11) & 0x1F) * 255 / 31;
  int bg = ((b >> 5) & 0x3F) * 255 / 63;
  int bb = (b & 0x1F) * 255 / 31;
  return (ar - br) * (ar - br) + (ag - bg) * (ag - bg) + (ab - bb) * (ab - bb);
}

// Most frequent color of a 2x2 block. Ties prefer foreground, then the medoid.
uint16_t pickBlockColor(const uint16_t px[4]) {
  int counts[4];
  int top = 0;
  for (int i = 0; i < 4; i++) {
    counts[i] = 0;
    for (int j = 0; j < 4; j++)
      if (px[j] == px[i]) counts[i]++;
    top = std::max(top, counts[i]);
  }

  bool anyForeground = false;
  for (int i = 0; i < 4; i++)
    if (counts[i] == top && px[i] != BACKGROUND) anyForeground = true;

  int best = 0;
  int bestTotal = 0x7FFFFFFF;
  for (int i = 0; i < 4; i++) {
    if (counts[i] != top) continue;
    if (anyForeground && px[i] == BACKGROUND) continue;
    int total = 0;
    for (int j = 0; j < 4; j++) total += distanceSq(px[i], px[j]);
    if (total < bestTotal) {
      bestTotal = total;
      best = i;
    }
  }
  return px[best];
}

struct WindowMode {
  uint16_t color;
  int share;
  int size;
};

// Most frequent color in the 4x4 window around block (bx, by).
WindowMode surroundingMode(const uint16_t* src, int bx, int by) {
  uint16_t colors[16];
  int counts[16];
  int n = 0;
  int size = 0;
  int y0 = std::max(0, 2 * by - 1), y1 = std::min(SRC_SIZE, 2 * by + 3);
  int x0 = std::max(0, 2 * bx - 1), x1 = std::min(SRC_SIZE, 2 * bx + 3);
  for (int y = y0; y < y1; y++) {
    for (int x = x0; x < x1; x++) {
      uint16_t c = src[y * SRC_SIZE + x];
      int k = 0;
      while (k < n && colors[k] != c) k++;
      if (k == n) {
        colors[n] = c;
        counts[n] = 0;
        n++;
      }
      counts[k]++;
      size++;
    }
  }
  int best = 0;
  for (int k = 1; k < n; k++)
    if (counts[k] > counts[best]) best = k;
  return {colors[best], counts[best], size};
}

struct ColorCount {
  uint16_t color;
  uint32_t count;
};

}  // namespace

void downscaleDetail(const uint16_t* src, uint16_t* dst, int threshold, int minRefShare) {
  const int thresholdSq = threshold * threshold;
  for (int by = 0; by < TILE_SIZE; by++) {
    for (int bx = 0; bx < TILE_SIZE; bx++) {
      const uint16_t block[4] = {
          src[(2 * by) * SRC_SIZE + 2 * bx], src[(2 * by) * SRC_SIZE + 2 * bx + 1],
          src[(2 * by + 1) * SRC_SIZE + 2 * bx], src[(2 * by + 1) * SRC_SIZE + 2 * bx + 1]};

      WindowMode ref = surroundingMode(src, bx, by);
      bool refDominant = ref.share * 16 >= minRefShare * ref.size;

      bool found = false;
      int bestDist = thresholdSq;
      uint16_t distinct = 0;
      for (int i = 0; i < 4; i++) {
        int d = distanceSq(block[i], ref.color);
        if (d > bestDist) {
          bestDist = d;
          distinct = block[i];
          found = true;
        }
      }
      dst[by * TILE_SIZE + bx] = (found && refDominant) ? distinct : pickBlockColor(block);
    }
  }
}

void composePanel(const uint16_t* tile, uint16_t* panel) {
  std::fill(panel, panel + PANEL_W * PANEL_H, BACKGROUND);
  for (int y = 0; y < TILE_SIZE; y++) {
    for (int x = 0; x < TILE_SIZE; x++) {
      panel[y * PANEL_W + x] = tile[y * TILE_SIZE + x];
      panel[y * PANEL_W + (PANEL_W - TILE_SIZE) + x] = tile[y * TILE_SIZE + (TILE_SIZE - 1 - x)];
    }
  }
}

void reducePalette(std::vector<std::vector<uint16_t>>& frames, int maxColors,
                   const std::vector<uint16_t>& protectedColors) {
  auto isProtected = [&](uint16_t c) {
    return std::find(protectedColors.begin(), protectedColors.end(), c) != protectedColors.end();
  };

  std::vector<ColorCount> entries;
  for (const auto& frame : frames) {
    for (uint16_t c : frame) {
      size_t k = 0;
      while (k < entries.size() && entries[k].color != c) k++;
      if (k == entries.size()) entries.push_back({c, 0});
      entries[k].count++;
    }
  }
  if ((int)entries.size() <= maxColors) return;

  std::vector<uint16_t> originals;
  for (const auto& e : entries) originals.push_back(e.color);
  std::vector<std::pair<uint16_t, uint16_t>> merges;  // dropped -> kept

  while ((int)entries.size() > maxColors) {
    size_t bi = 0, bj = 0;
    double bestCost = 1e30;
    for (size_t i = 0; i < entries.size(); i++) {
      for (size_t j = i + 1; j < entries.size(); j++) {
        if (isProtected(entries[i].color) && isProtected(entries[j].color)) continue;
        double ci = entries[i].count, cj = entries[j].count;
        double cost = (double)distanceSq(entries[i].color, entries[j].color) * ci * cj / (ci + cj);
        if (cost < bestCost) {
          bestCost = cost;
          bi = i;
          bj = j;
        }
      }
    }
    if (bestCost >= 1e30) break;  // only protected colors left

    size_t keep, drop;
    if (isProtected(entries[bi].color)) {
      keep = bi;
      drop = bj;
    } else if (isProtected(entries[bj].color)) {
      keep = bj;
      drop = bi;
    } else {
      keep = entries[bi].count >= entries[bj].count ? bi : bj;
      drop = keep == bi ? bj : bi;
    }
    merges.push_back({entries[drop].color, entries[keep].color});
    entries[keep].count += entries[drop].count;
    entries.erase(entries.begin() + drop);
  }

  std::vector<std::pair<uint16_t, uint16_t>> finalMap;
  for (uint16_t c : originals) {
    uint16_t resolved = c;
    for (const auto& m : merges)
      if (resolved == m.first) resolved = m.second;
    finalMap.push_back({c, resolved});
  }
  for (auto& frame : frames) {
    for (uint16_t& c : frame) {
      for (const auto& m : finalMap) {
        if (m.first == c) {
          c = m.second;
          break;
        }
      }
    }
  }
}

}  // namespace bot