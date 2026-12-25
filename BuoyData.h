#pragma once

// Each call consumes one complete, NUL-terminated line. No Arduino or network
// dependencies. Allocate Catalog and History once, outside the task stack.
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace buoy {
enum Metric { Waves, Wind, Pressure, Cold, Warm, Rising, Count };
struct Reading {
  char id[12], name[56];
  float lat, lon, wave, period, wind, pressure, water, rise;
  uint32_t timestamp, waveTimestamp;
};
struct Snapshot {
  Reading best[Count];
  int reporting;
  int waveCount;
};

namespace detail {
const unsigned capacity = 1024;
const uint32_t lifetime = 2U * 3600U;

inline void normalize(char *s) {
  for (; *s; ++s) if (*s >= 'a' && *s <= 'z') *s -= 'a' - 'A';
}
inline unsigned hashId(const char *s) {
  unsigned h = 0;
  while (*s) h = 31U * h + (unsigned char)*s++;
  return h % capacity;
}
inline bool fresh(uint32_t now, uint32_t t) {
  return t != 0 && t <= now && now - t < lifetime;
}
inline bool space(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}
inline const char *skip(const char *s) {
  while (space(*s)) ++s;
  return s;
}
// Return the attribute's full length, even when the output is truncated.
template<size_t N>
inline size_t attr(const char *s, const char *key, char (&out)[N]) {
  out[0] = 0;
  const size_t len = strlen(key);
  while (*(s = skip(s)) && *s != '/' && *s != '>') {
    const char *k = s;
    while (*s && !space(*s) && *s != '=') ++s;
    bool match = size_t(s - k) == len && !memcmp(k, key, len);
    s = skip(s);
    if (*s != '=') return 0;
    s = skip(s + 1);
    if (*s != '"' && *s != '\'') return 0;
    const char *e = strchr(s + 1, *s);
    if (!e) return 0;
    if (match) {
      const char *v = skip(s + 1);
      while (e > v && space(e[-1])) --e;
      size_t n = size_t(e - v), i = 0;
      while (v < e && i + 1 < N) {
        if (*v == '&' && !strncmp(v, "&amp;", 5)) { out[i++] = '&'; v += 5; }
        else if (*v == '&' && !strncmp(v, "&apos;", 6)) { out[i++] = '\''; v += 6; }
        else out[i++] = *v++;
      }
      out[i] = 0;
      return n;
    }
    s = e + 1;
  }
  return 0;
}
inline bool token(const char *&s, char *out, size_t limit) {
  const char *p = s = skip(s);
  while (*s && !space(*s)) ++s;
  const size_t n = size_t(s - p);
  if (!n || n >= limit) return false;
  memcpy(out, p, n);
  out[n] = 0;
  return true;
}
inline uint32_t utc(const char *&s) {
  // NOAA uses UTC, with a four-digit year and two-digit month through minute.
  unsigned d[5] = {};
  for (unsigned i = 0; i < 5; ++i) {
    s = skip(s);
    for (unsigned j = 0; j < (i == 0 ? 4U : 2U); ++j) {
      if (*s < '0' || *s > '9') return 0;
      d[i] = d[i] * 10 + (*s++ - '0');
    }
    if (!space(*s)) return 0;
  }
  unsigned y = d[0], m = d[1];
  const unsigned lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (y < 2000 || y > 2099 || !m || m > 12 || !d[2] ||
      d[2] > lengths[m-1] + (m == 2 && y % 4 == 0) || d[3] > 23 || d[4] > 59)
    return 0;
  unsigned days = 10957 + 365 * (y - 2000) + (y - 1997) / 4;
  for (unsigned i = 1; i < m; ++i) days += lengths[i-1];
  if (m > 2 && y % 4 == 0) ++days;
  return ((days + d[2] - 1) * 24U + d[3]) * 3600U + d[4] * 60U;
}
inline float number(const char *v, float lo, float hi) {
  if (*v == 'M') return NAN;
  char *end;
  float x = strtof(v, &end);
  return end != v && !*end && x >= lo && x <= hi ? x : NAN;
}
} // namespace detail

struct Catalog {
  struct Station { char id[12], name[56]; };
  Catalog() : stations(), used(0) {}
  unsigned size() const { return used; }
  bool addLine(const char *xml) {
    if (!xml) return false;
    const char *s = detail::skip(xml);
    if (strncmp(s, "<station", 8) || !detail::space(s[8]) || !strchr(s, '>')) return false;
    s += 8;
    char type[12];
    if (detail::attr(s, "type", type) != 4 || strcmp(type, "buoy")) return false;
    Station item = {};
    size_t len = detail::attr(s, "id", item.id);
    if (!len || len >= sizeof(item.id)) return false;
    detail::normalize(item.id);
    if (!detail::attr(s, "name", item.name)) strcpy(item.name, item.id);
    unsigned i = locate(item.id);
    if (i == detail::capacity) return false;
    if (!stations[i].id[0]) ++used;
    stations[i] = item;
    return true;
  }
  const Station *find(const char *id) const {
    unsigned i = locate(id);
    return i < detail::capacity && stations[i].id[0] ? &stations[i] : nullptr;
  }
private:
  Station stations[detail::capacity];
  unsigned used;
  unsigned locate(const char *id) const {
    unsigned pos = detail::hashId(id);
    for (unsigned i = 0; i < detail::capacity; ++i) {
      if (!stations[pos].id[0] || !strcmp(stations[pos].id, id)) return pos;
      pos = (pos + 1) % detail::capacity;
    }
    return detail::capacity;
  }
};

struct History {
  History() : entries() {}
  bool addLine(const char *latest, const Catalog &catalog, uint32_t now) {
    const char *s = latest;
    Reading r = {};
    if (!s || !detail::token(s, r.id, sizeof(r.id))) return false;
    detail::normalize(r.id);
    const Catalog::Station *station = catalog.find(r.id);
    if (!station) return false;
    strcpy(r.name, station->name);
    char v[24];
    if (!detail::token(s, v, sizeof(v))) return false;
    r.lat = detail::number(v, -90, 90);
    if (!detail::token(s, v, sizeof(v))) return false;
    r.lon = detail::number(v, -180, 180);
    r.timestamp = detail::utc(s);
    if (isnan(r.lat) || isnan(r.lon) || !detail::fresh(now, r.timestamp)) return false;
    // WDIR WSPD GST WVHT DPD APD MWD PRES PTDY ATMP WTMP [DEWP VIS TIDE]
    for (int column = 0; column <= 10; ++column) {
      if (!detail::token(s, v, sizeof(v))) return false;
      switch (column) {
        case 1: r.wind = detail::number(v, 0, 120); break;
        case 3: r.wave = detail::number(v, 0, 40); break;
        case 4: r.period = detail::number(v, 0.1f, 60); break;
        case 7: r.pressure = detail::number(v, 800, 1100); break;
        case 10: r.water = detail::number(v, -3, 45); break;
      }
    }
    Entry *e = locate(r.id, now);
    if (!e || e->last.timestamp > r.timestamp) return false;
    r.rise = NAN;
    if (!isnan(r.wave)) {
      r.waveTimestamp = r.timestamp;
      // Six 5-minute buckets cover the latest observation and a baseline
      // at least 20 minutes earlier, even with repeated polls of one file.
      if (e->samples[0].time / 300 != r.timestamp / 300) {
        memmove(e->samples + 1, e->samples, sizeof(e->samples) - sizeof(Sample));
      }
      e->samples[0] = Sample{r.timestamp, r.wave};
    } else if (detail::fresh(now, e->last.waveTimestamp)) {
      r.wave = e->last.wave;
      r.period = e->last.period;
      r.waveTimestamp = e->last.waveTimestamp;
    } else r.period = NAN;
    e->last = r;
    return true;
  }

  void summarize(uint32_t now, Snapshot &out) const {
    memset(&out, 0, sizeof(out));
    for (const Entry &e : entries) {
      Reading r = e.last;
      if (!detail::fresh(now, r.timestamp)) continue;
      ++out.reporting;
      if (detail::fresh(now, r.waveTimestamp)) {
        ++out.waveCount;
        for (const Sample &p : e.samples) {
          if (detail::fresh(now, p.time) && r.waveTimestamp >= p.time + 1200U) {
            // Normalize to meters/hour when reporting intervals differ.
            r.rise = (r.wave - p.height) * 3600.0f / (r.waveTimestamp - p.time);
            break;
          }
        }
      } else {
        r.waveTimestamp = 0;
        r.wave = r.period = NAN;
      }
      consider(out.best[Wind], r, &Reading::wind, false);
      consider(out.best[Pressure], r, &Reading::pressure, true);
      consider(out.best[Cold], r, &Reading::water, true);
      consider(out.best[Warm], r, &Reading::water, false);
      r.timestamp = r.waveTimestamp;
      consider(out.best[Waves], r, &Reading::wave, false);
      if (r.rise > 0) consider(out.best[Rising], r, &Reading::rise, false);
    }
  }
private:
  struct Sample { uint32_t time; float height; };
  struct Entry { Reading last; Sample samples[6]; };
  Entry entries[detail::capacity];
  Entry *locate(const char *id, uint32_t now) {
    unsigned pos = detail::hashId(id);
    Entry *vacant = nullptr;
    for (unsigned i = 0; i < detail::capacity; ++i) {
      Entry &e = entries[pos];
      if (!e.last.id[0]) {
        if (!vacant) vacant = &e;
        break;
      }
      if (!strcmp(e.last.id, id)) return &e;
      if (!vacant && !detail::fresh(now, e.last.timestamp)) vacant = &e;
      pos = (pos + 1) % detail::capacity;
    }
    if (vacant) memset(vacant, 0, sizeof(Entry));
    return vacant;
  }
  static void consider(Reading &best, const Reading &r, float Reading::*field, bool lower) {
    const float v = r.*field;
    if (isnan(v)) return;
    if (!best.id[0] || (lower ? v < best.*field : v > best.*field) ||
        (v == best.*field && r.timestamp > best.timestamp))
      best = r;
  }
};
} // namespace buoy
