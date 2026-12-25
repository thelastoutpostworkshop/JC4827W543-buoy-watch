#pragma once

// Each call consumes one complete, NUL-terminated line. No Arduino or network
// dependencies. Keep Catalog, History and Directory outside the task stack.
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
  float direction, gust; // wind source in degrees true, peak gust in m/s
  // Current minus previous, in NOAA units. The fourth entry covers both
  // temperature rankings. A missing comparison has NAN and zero minutes.
  float delta[4];             // wave, sustained wind, pressure, water
  uint16_t deltaMinutes[4];
};
struct Snapshot {
  Reading best[Count];
  int reporting;
  int waveCount;
};

// Directory rows retain the station report time even when the latest valid
// wave measurement was reported separately.
inline uint32_t metricTime(const Reading &r, int metric) {
  return metric == Waves || metric == Rising ? r.waveTimestamp : r.timestamp;
}
inline float metricValue(const Reading &r, int metric) {
  switch (metric) {
    case Waves: return r.wave;
    case Wind: return r.wind;
    case Pressure: return r.pressure;
    case Cold: case Warm: return r.water;
    case Rising: return r.rise;
    default: return NAN;
  }
}

namespace detail {
const unsigned capacity = 1024;
const uint32_t lifetime = 2U * 3600U;

// All ranking paths use the same tie breakers, even without a directory.
inline bool ranksBefore(const Reading &r, const Reading *other, int m) {
  float value = metricValue(r, m);
  if (isnan(value) || (m == Rising && value <= 0)) return false;
  if (!other) return true;
  float previous = metricValue(*other, m);
  if (value != previous) return m == Pressure || m == Cold ? value < previous : value > previous;
  if (metricTime(r, m) != metricTime(*other, m)) return metricTime(r, m) > metricTime(*other, m);
  return strcmp(r.id, other->id) < 0;
}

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

struct Directory {
  int count;
  Reading rows[detail::capacity];
  int top[Count][10];

  Directory() { clear(); }
  void clear() {
    count = 0;
    for (auto &list : top) for (int &index : list) index = -1;
  }
  const Reading *find(const char *id) const {
    char key[sizeof(rows[0].id)];
    if (!id || !*id || strlen(id) >= sizeof(key)) return nullptr;
    strcpy(key, id);
    detail::normalize(key);
    int lo = 0, hi = count;
    while (lo < hi) {
      int mid = lo + (hi - lo) / 2;
      int cmp = strcmp(key, rows[mid].id);
      if (cmp == 0) return &rows[mid];
      if (cmp < 0) hi = mid;
      else lo = mid + 1;
    }
    return nullptr;
  }
  // Call after filling rows, including when reconstructing a cached subset.
  void indexRows() {
    for (auto &list : top) for (int &index : list) index = -1;
    // Shell sort uses a single temporary Reading and no recursion. Build the
    // ranking lists only after sorting so their indices always refer to rows.
    int gap = 1;
    while (gap < count / 3) gap = 3 * gap + 1;
    for (; gap; gap /= 3) {
      for (int i = gap; i < count; ++i) {
        Reading item = rows[i];
        int j = i;
        while (j >= gap && strcmp(rows[j-gap].id, item.id) > 0) {
          rows[j] = rows[j-gap];
          j -= gap;
        }
        rows[j] = item;
      }
    }
    for (int i = 0; i < count; ++i) {
      for (int m = 0; m < Count; ++m) {
        int *list = top[m];
        if (!detail::ranksBefore(rows[i], nullptr, m)) continue;
        for (int j = 0; j < 10; ++j) {
          if (list[j] >= 0 && !detail::ranksBefore(rows[i], &rows[list[j]], m)) continue;
          for (int k = 9; k > j; --k) list[k] = list[k-1];
          list[j] = i;
          break;
        }
      }
    }
  }
};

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
        case 0: r.direction = detail::number(v, 0, 360); break;
        case 1: r.wind = detail::number(v, 0, 120); break;
        case 2: r.gust = detail::number(v, 0, 150); break;
        case 3: r.wave = detail::number(v, 0, 40); break;
        case 4: r.period = detail::number(v, 0.1f, 60); break;
        case 7: r.pressure = detail::number(v, 800, 1100); break;
        case 10: r.water = detail::number(v, -3, 45); break;
      }
    }
    Entry *e = locate(r.id, now);
    if (!e || e->last.timestamp > r.timestamp) return false;
    r.rise = NAN;
    // Keep independent baselines. An MM for one sensor must not displace
    // that sensor's last valid measurement or reset another sensor's trend.
    for (int m = 0; m < 4; ++m) {
      r.delta[m] = NAN;
      float value = metricValue(r, m);
      if (isnan(value)) continue;
      auto &samples = e->samples[m];
      // Six distinct five-minute bins cover at least a 20-minute interval.
      if (samples[0].time / 300 != r.timestamp / 300)
        memmove(samples + 1, samples, sizeof(samples) - sizeof(Sample));
      samples[0] = Sample{r.timestamp, value};
    }
    if (!isnan(r.wave)) {
      r.waveTimestamp = r.timestamp;
    } else if (detail::fresh(now, e->last.waveTimestamp)) {
      r.wave = e->last.wave;
      r.period = e->last.period;
      r.waveTimestamp = e->last.waveTimestamp;
    } else r.period = NAN;
    e->last = r;
    return true;
  }

  void summarize(uint32_t now, Snapshot &out, Directory *directory = nullptr) const {
    memset(&out, 0, sizeof(out));
    if (directory) directory->clear();
    for (const Entry &e : entries) {
      Reading r = e.last;
      if (!detail::fresh(now, r.timestamp)) continue;
      ++out.reporting;
      if (detail::fresh(now, r.waveTimestamp)) {
        ++out.waveCount;
      } else {
        r.waveTimestamp = 0;
        r.wave = r.period = NAN;
      }
      for (int m = 0; m < 4; ++m) {
        const float value = metricValue(r, m);
        if (isnan(value)) continue;
        const uint32_t time = metricTime(r, m);
        for (const Sample &p : e.samples[m]) {
          if (detail::fresh(now, p.time) && time >= p.time + 1200U) {
            r.delta[m] = value - p.value;
            r.deltaMinutes[m] = (time - p.time) / 60U;
            if (m == Waves) r.rise = r.delta[m] * 60.f / r.deltaMinutes[m];
            break;
          }
        }
      }
      if (directory) {
        directory->rows[directory->count++] = r;
      } else {
        for (int m = 0; m < Count; ++m) {
          Reading &winner = out.best[m];
          if (detail::ranksBefore(r, winner.id[0] ? &winner : nullptr, m)) winner = r;
        }
      }
    }
    if (directory) directory->indexRows();
    for (int m = 0; m < Count; ++m) {
      if (directory && directory->top[m][0] >= 0) out.best[m] = directory->rows[directory->top[m][0]];
      out.best[m].timestamp = metricTime(out.best[m], m);
    }
  }
private:
  struct Sample { uint32_t time; float value; };
  struct Entry { Reading last; Sample samples[4][6]; };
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
};
} // namespace buoy
