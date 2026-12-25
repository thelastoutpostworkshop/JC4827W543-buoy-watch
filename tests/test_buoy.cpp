// Build with a host C++11 compiler. Run without arguments for offline tests.
// Optional additional check: test_buoy stations.xml latest.txt unix_seconds
#include "../Stations.h"
#include <assert.h>
#include <stdio.h>

using namespace buoy;
static Catalog catalog;
static History history;
static Snapshot results;
static Directory directory;
static const uint32_t start = 1798192800U; // 2026-12-25 10:00 UTC

static void verify(const History &readings, uint32_t now) {
  Snapshot solo;
  readings.summarize(now, solo);
  readings.summarize(now, results, &directory);
  assert(results.reporting == directory.count);
  assert(solo.reporting == results.reporting && solo.waveCount == results.waveCount);
  for (int i = 0; i < directory.count; ++i) {
    const Reading &r = directory.rows[i];
    if (i) assert(strcmp(directory.rows[i-1].id, r.id) < 0);
    assert(directory.find(r.id) == &r);
    int x, y;
    assert(Map().project(r.lat, r.lon, x, y));
  }
  for (int m = 0; m < Count; ++m) {
    assert(!strcmp(solo.best[m].id, results.best[m].id));
    assert(solo.best[m].timestamp == results.best[m].timestamp);
    int valid = 0;
    for (int i = 0; i < directory.count; ++i) {
      float v = metricValue(directory.rows[i], m);
      if (!isnan(v) && (m != Rising || v > 0)) ++valid;
    }
    for (int j = 0; j < 10; ++j) {
      int index = directory.top[m][j];
      if (j >= valid) { assert(index == -1); continue; }
      assert(index >= 0 && index < directory.count);
      const Reading &r = directory.rows[index];
      float v = metricValue(r, m);
      assert(!isnan(v) && (m != Rising || v > 0));
      if (j == 0) {
        assert(!strcmp(r.id, results.best[m].id));
        assert(metricTime(r, m) == results.best[m].timestamp);
      } else {
        const Reading &prev = directory.rows[directory.top[m][j-1]];
        float p = metricValue(prev, m);
        assert((m == Cold || m == Pressure) ? v >= p : v <= p);
        if (v == p) {
          assert(metricTime(prev, m) >= metricTime(r, m));
          if (metricTime(prev, m) == metricTime(r, m)) assert(strcmp(prev.id, r.id) < 0);
        }
      }
    }
  }
}

static void mapTests() {
  Map map;
  int x, y;
  assert(map.project(0, 0, x, y) && x == 240 && y == 136);
  assert(map.project(90, 180, x, y) && x == 0 && y == 40);
  assert(map.project(-90, -180, x, y) && x == 0 && y == 231);
  assert(!map.project(NAN, 0, x, y));
  assert(map.nearest(directory, 240, 136) == -1);
  map.pan(240, 0);
  map.changeZoom(8);
  assert(map.zoom == 6 && map.lon == -180);
  assert(map.project(0, 179, x, y) && x < 240);
  assert(map.project(0, -179, x, y) && x > 240);
  assert(!map.project(0, 0, x, y));
  map.pan(10, 12);
  assert(map.project(0, 180, x, y) && x == 250 && y == 148);
  for (int z = 6; z >= 0; --z) {
    map.pan(137, z % 2 ? 120000 : -120000);
    assert(map.project(z % 2 ? 90 : -90, map.lon, x, y));
    assert(y == (z % 2 ? 40 : 231));
    for (int row = 40; row < 232; ++row) for (int col = 0; col < 480; ++col) {
      float lat, lon;
      map.geo(col, row, lat, lon);
      assert(lat >= -90 && lat <= 90 && lon >= -180 && lon < 180);
      assert(map.project(lat, lon, x, y) && x == col && y == row);
    }
    map.changeZoom(-1);
  }
  assert(map.zoom == 0 && map.lat == 0);
  map = Map();
  directory.count = 4;
  // Two overlapping stations, one nearby, and a distant station.
  for (int i = 0; i < directory.count; ++i) {
    directory.rows[i].lat = 0;
    directory.rows[i].lon = i == 0 ? 5 : i == 3 ? -30 : 0;
  }
  assert(map.nearest(directory, 240, 136) == 1);
  assert(map.nearest(directory, 240, 136, 1) == 2);
  assert(map.nearest(directory, 240, 136, 2) == 0);
  assert(map.nearest(directory, 240, 136, 0) == 1);
  assert(map.nearest(directory, 240, 136, 3) == 1);
  assert(map.nearest(directory, 240, 136, 999) == 1);
  assert(map.nearest(directory, 300, 136) == -1);
  assert(map.nearest(directory, 230, 39) == -1);
  directory.clear();
}

static void rankingTests() {
  char text[192];
  for (int i = 0; i < 16; ++i) {
    snprintf(text, sizeof(text), "S%04d 0 0 2026 12 25 14 30 MM %d MM %d 8 MM MM %d MM MM %d",
             i, 16 - i, i, 1000 + i, i);
    assert(history.addLine(text, catalog, start + 16200));
  }
  verify(history, start + 16200);
  for (int j = 0; j < 10; ++j) {
    assert(directory.top[Wind][j] == j && directory.top[Pressure][j] == j);
    assert(directory.top[Cold][j] == j && directory.top[Warm][j] == 15-j);
    assert(directory.top[Waves][j] == 15-j && directory.top[Rising][j] == 15-j);
  }
  assert(results.best[Rising].rise == 30.f);
  // A later non-wave report is not a newer wave for tie breaking.
  assert(history.addLine("S0001 0 0 2026 12 25 14 40 MM 16 MM MM MM MM MM MM MM MM 2", catalog, start+16800));
  assert(history.addLine("S0002 0 0 2026 12 25 14 35 MM 16 MM 15 MM MM MM MM MM MM 2", catalog, start+16800));
  assert(history.addLine("S0015 0 0 2026 12 25 14 45 MM 5 MM MM MM MM MM MM MM MM 3", catalog, start+17100));
  verify(history, start+17100);
  assert(directory.top[Wind][0] == 1 && directory.top[Waves][0] == 2);
  assert(directory.top[Waves][1] == 15);
  assert(directory.find("s0015")->timestamp == start+17100);
  assert(directory.find("S0015")->waveTimestamp == start+16200);
  assert(!directory.find(nullptr) && !directory.find("") && !directory.find("UNKNOWN"));
  verify(history, start+24300);
  assert(!directory.count && !directory.find("S0015"));
}

static void unitTests() {
  mapTests();
  assert(!catalog.addLine("<stations count='2'>"));
  assert(!catalog.addLine("<station id='COAST' type='fixed'/>"));
  assert(!catalog.addLine("<station id='123456789012' type='buoy'/>"));
  assert(catalog.addLine("  <station id='44137' type='buoy' name='East &amp; West'/>"));
  assert(catalog.addLine("<station type=\"buoy\" id=\"44008\"/>"));
  assert(catalog.addLine("<station type='buoy' name='' id='44008'/>"));
  assert(catalog.size() == 2);
  const char *one = "44137 42.260 -62.030 2026 12 25 10 00 170 16.0 19.0 4.8 8 MM MM 1021.4 -2.8 14.5 14.5 MM MM MM";
  const char *two = "44008 40.500 -69.254 2026 12 25 10 30 160 17 22 MM MM MM MM 1001.1 MM 17.0 -1.5 16.5 MM MM";
  assert(!history.addLine(one, catalog, start - 1));
  assert(!history.addLine(one, catalog, start + 7200));
  assert(!history.addLine("#STN LAT LON", catalog, start));
  assert(!history.addLine("44137 42 -62 2026 12 25 10 00 MM MM", catalog, start));
  assert(!history.addLine("COAST 42 -62 2026 12 25 10 00 MM 50 MM 20 MM MM MM 910 MM MM MM", catalog, start));
  assert(history.addLine(one, catalog, start));
  assert(history.addLine(one, catalog, start + 60));
  assert(history.addLine(two, catalog, start + 1800));
  verify(history, start + 1800);
  assert(results.reporting == 2 && results.waveCount == 1);
  assert(!strcmp(results.best[Waves].name, "East & West"));
  assert(results.best[Waves].timestamp == start && results.best[Waves].period == 8);
  assert(results.best[Waves].wave == 4.8f && results.best[Waves].lon == -62.030f);
  assert(!strcmp(results.best[Pressure].name, "44008"));
  assert(results.best[Pressure].pressure == 1001.1f);
  assert(results.best[Wind].wind == 17 && isnan(results.best[Wind].wave));
  assert(results.best[Cold].water == -1.5f && results.best[Warm].water == 14.5f);
  assert(!results.best[Rising].id[0]);
  assert(history.addLine("44137 42 -62 2026 12 25 10 10 MM 15 MM 5.0 9 MM MM MM MM MM MM", catalog, start+1800));
  assert(history.addLine("44137 42 -62 2026 12 25 10 30 MM 18 MM 6.0 11 MM MM MM MM MM MM", catalog, start+1800));
  assert(!history.addLine(one, catalog, start + 1800));
  assert(history.addLine("44137 42 -62 2026 12 25 11 00 MM 21 MM MM MM MM MM MM MM MM MM", catalog, start+3600));
  verify(history, start + 3600);
  assert(results.best[Rising].rise == 3.0f && results.best[Waves].wave == 6.0f);
  assert(results.best[Waves].timestamp == start+1800 && results.best[Wind].timestamp == start+3600);
  verify(history, start + 9000);
  assert(results.reporting == 1 && results.waveCount == 0);
  assert(!results.best[Waves].id[0] && !results.best[Rising].id[0]);
  assert(isnan(results.best[Wind].wave) && !results.best[Cold].id[0]);
  verify(history, start + 10800);
  assert(!results.reporting && !results.best[Wind].id[0]);

  char text[192];
  for (unsigned i = 0; i < 800; ++i) {
    snprintf(text, sizeof(text), "<station id='s%04u' type='buoy'/>", i);
    assert(catalog.addLine(text));
    snprintf(text, sizeof(text), "S%04u 0 0 2026 12 25 14 00 MM 0 MM 0 MM MM MM MM MM MM MM", i);
    assert(history.addLine(text, catalog, start + 14400));
  }
  verify(history, start+14400);
  assert(results.reporting == 800 && results.waveCount == 800);
  assert(results.best[Waves].wave == 0 && !results.best[Warm].id[0]);
  rankingTests();
  puts("BuoyData, Directory and Map tests passed");
}

static void fixture(const char *xml, const char *txt, uint32_t now) {
  static Catalog stations;
  static History readings;
  char line[1024];
  FILE *f = fopen(xml, "r");
  assert(f);
  while (fgets(line, sizeof(line), f)) stations.addLine(line);
  fclose(f);
  f = fopen(txt, "r");
  assert(f);
  while (fgets(line, sizeof(line), f)) readings.addLine(line, stations, now);
  fclose(f);
  verify(readings, now);
  printf("%u buoys, %d reporting, %d with waves\n", stations.size(), results.reporting, results.waveCount);
  assert(results.waveCount > 0 && results.reporting >= results.waveCount);
  for (int i = 0; i < Count; ++i) {
    const Reading &r = results.best[i];
    if (r.id[0]) printf("%d %s %s waves=%.1f wind=%.1f pressure=%.1f water=%.1f\n",
                        i, r.id, r.name, r.wave, r.wind, r.pressure, r.water);
  }
}

int main(int argc, char **argv) {
  unitTests();
  if (argc == 4) fixture(argv[1], argv[2], (uint32_t)strtoul(argv[3], nullptr, 10));
  return 0;
}
