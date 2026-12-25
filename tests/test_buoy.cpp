// Build with a host C++11 compiler. Run without arguments for offline tests.
// Optional additional check: test_buoy stations.xml latest.txt unix_seconds
#include "../BuoyData.h"
#include <assert.h>
#include <stdio.h>

using namespace buoy;
static Catalog catalog;
static History history;
static Snapshot results;
static const uint32_t start = 1798192800U; // 2026-12-25 10:00 UTC

static void unitTests() {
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
  history.summarize(start + 1800, results);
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
  history.summarize(start + 3600, results);
  assert(results.best[Rising].rise == 3.0f && results.best[Waves].wave == 6.0f);
  assert(results.best[Waves].timestamp == start+1800 && results.best[Wind].timestamp == start+3600);
  history.summarize(start + 9000, results);
  assert(results.reporting == 1 && results.waveCount == 0);
  assert(!results.best[Waves].id[0] && !results.best[Rising].id[0]);
  assert(isnan(results.best[Wind].wave) && !results.best[Cold].id[0]);
  history.summarize(start + 10800, results);
  assert(!results.reporting && !results.best[Wind].id[0]);

  char text[192];
  for (unsigned i = 0; i < 800; ++i) {
    snprintf(text, sizeof(text), "<station id='s%04u' type='buoy'/>", i);
    assert(catalog.addLine(text));
    snprintf(text, sizeof(text), "S%04u 0 0 2026 12 25 14 00 MM 0 MM 0 MM MM MM MM MM MM MM", i);
    assert(history.addLine(text, catalog, start + 14400));
  }
  history.summarize(start+14400, results);
  assert(results.reporting == 800 && results.waveCount == 800);
  assert(results.best[Waves].wave == 0 && !results.best[Warm].id[0]);
  puts("BuoyData tests passed");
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
  readings.summarize(now, results);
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
