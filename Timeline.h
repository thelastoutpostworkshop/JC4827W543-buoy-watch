#pragma once

#include "BuoyData.h"

namespace extras {
struct Point {
  uint32_t timestamp;   // UTC seconds, newest reading within this time bin
  float wave, wind, water, pressure;  // m, m/s, deg C, hPa; NAN if missing
};

struct Timeline {
  int count;
  Point points[144];    // Oldest first; ten-minute bins without data omitted
};

// Consume a complete, writable /data/realtime2/<station>.txt file.
// This file lacks the station/position prefix of latest_obs.txt and places
// the pressure tendency AFTER the water temperature, not before it.
inline bool parseHistory(char *file, uint32_t now, Timeline &out) {
  memset(&out, 0, sizeof(out));
  if (!file || strncmp(file, "#YY", 3)) return false;
  for (char *line = file, *next; line; line = next) {
    next = strchr(line, '\n');
    if (next) *next++ = 0;
    const char *s = line;
    const uint32_t t = buoy::detail::utc(s);
    if (!t || t > now || now - t >= 86400) continue;
    Point p{t, NAN, NAN, NAN, NAN};
    char v[24];
    int col = 0;
    for (; col < 10; ++col) {
      if (!buoy::detail::token(s, v, sizeof(v))) break;
      switch (col) {
        case 1: p.wind = buoy::detail::number(v, 0, 120); break;
        case 3: p.wave = buoy::detail::number(v, 0, 40); break;
        case 7: p.pressure = buoy::detail::number(v, 800, 1100); break;
        case 9: p.water = buoy::detail::number(v, -3, 45); break;
      }
    }
    if (col != 10 || (isnan(p.wind) && isnan(p.wave) && isnan(p.pressure) &&
                      isnan(p.water))) continue;
    // Bin relative to now, preserving the latest observation of each metric
    // even for sites sending several partial reports per ten minutes.
    Point &slot = out.points[143 - (now - t) / 600];
    if (!slot.timestamp) {
      slot = p;
    } else {
      const Point older = t > slot.timestamp ? slot : p;
      if (t > slot.timestamp) slot = p;
      if (isnan(slot.wave)) slot.wave = older.wave;
      if (isnan(slot.wind)) slot.wind = older.wind;
      if (isnan(slot.water)) slot.water = older.water;
      if (isnan(slot.pressure)) slot.pressure = older.pressure;
    }
  }
  for (const Point &p : out.points) {
    if (p.timestamp) out.points[out.count++] = p;
  }
  return out.count != 0;
}
}  // namespace extras
