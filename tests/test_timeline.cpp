// Build: g++ -std=c++11 tests/test_timeline.cpp -o /tmp/test-timeline
// Optional JPEGDEC integration: compile with -DTEST_PHOTO -D__LINUX__ and
// link ../Extras.cpp and JPEGDEC.cpp. Pass a path to a NOAA station JPG
// followed optionally by the path to NOAA's missing-camera placeholder.
#include "../Extras.h"
#include <cassert>
#include <cstdio>

using namespace extras;
static const uint32_t now = 1798192800;  // 2026-12-25 10:00 UTC
static Timeline series;

static void historyChecks() {
  char rows[] =
      "#YY MM DD hh mm WDIR WSPD GST WVHT DPD APD MWD PRES ATMP WTMP DEWP VIS PTDY TIDE\r\n"
      "#yr mo dy hr mn degT m/s m/s m sec sec degT hPa degC degC degC nmi hPa ft\r\n"
      "2026 12 25 10 01 10 90 5 MM MM MM MM 1021.1 22.9 24.4 MM MM MM MM\n"
      "2026 12 25 10 00 10 3.0 5 MM MM MM MM 1021.1 22.9 24.4 MM MM MM MM\n"
      "2026 12 25 09 59 10 4.0 5 3.3 15 9.8 343 1021.2 22.9 MM MM MM MM MM\n"
      "2026 12 25 09 50 10 MM 5 4.1 MM MM MM MM 10.0 -1.3 MM MM MM MM\n"
      "2026 12 25 09 40 10 2.9 5 MM MM MM MM 999.5 10.0 MM MM MM MM MM\n"
      "2026 12 25 09 30 10 200 5 90 MM MM MM 9999 10.0 90 MM MM MM MM\n"
      "2026 12 25 09 20 10 2.9 5\n"
      "2026 12 24 10 00 10 77 5 5.4 MM MM MM MM 10.0 11 MM MM MM MM\n"
      "2026 12 24 10 01 10 21 5 5.3 MM MM MM MM 10.0 11 MM MM MM MM";
  assert(parseHistory(rows, now, series));
  assert(series.count == 4 && series.points[0].timestamp == now - 86340);
  assert(series.points[0].wave == 5.3f && series.points[0].wind == 21);
  assert(isnan(series.points[1].wave) && series.points[1].pressure == 999.5f);
  assert(isnan(series.points[1].water) && series.points[2].water == -1.3f);
  assert(series.points[3].timestamp == now && series.points[3].wind == 3.0f);
  assert(series.points[3].wave == 3.3f && series.points[3].pressure == 1021.1f);
  assert(series.points[3].water == 24.4f);
  char error[] = "<html>No station</html>";
  assert(!parseHistory(error, now, series) && series.count == 0);
  char day[18000] = "#YY\n";
  size_t pos = strlen(day);
  for (int i = 0; i < 288; ++i) {
    pos += snprintf(day + pos, sizeof(day) - pos,
                    "2026 12 24 %02d %02d MM 1 MM 2 MM MM MM 999 MM 3\n", i / 12, i * 5 % 60);
    assert(pos < sizeof(day));
  }
  assert(parseHistory(day, now - 36000, series));
  assert(series.count == 144);
  for (int i = 1; i < series.count; ++i)
    assert(series.points[i].timestamp > series.points[i - 1].timestamp);
}

#ifdef TEST_PHOTO
#include <vector>
namespace extras { Status decodeCamera(uint8_t *, int, Result &); }
static void photoCheck(const char *path, bool placeholder) {
  FILE *f = fopen(path, "rb");
  assert(f);
  fseek(f, 0, SEEK_END);
  const long n = ftell(f);
  rewind(f);
  assert(n > 0 && n <= 768 * 1024);
  std::vector<uint8_t> bytes(n);
  assert(fread(bytes.data(), 1, n, f) == (size_t)n);
  fclose(f);
  Result output{};
  Status status = decodeCamera(bytes.data(), n, output);
  if (placeholder) {
    assert(status == Status::Unavailable && !output.pixels);
    puts("Missing camera detected");
    return;
  }
  assert(status == Status::Ready && output.pixels);
  assert(output.width >= 480 && output.width <= 1920 && output.height == 192);
  int nonzero = 0;
  for (int i = 0; i < output.width * output.height; ++i) nonzero += output.pixels[i] != 0;
  printf("Photo %dx%d, %d nonzero pixels\n", output.width, output.height, nonzero);
  assert(nonzero > 0);
  free(output.pixels);
}
#endif

int main(int argc, char **argv) {
  historyChecks();
  puts("Timeline checks passed");
#ifdef TEST_PHOTO
  if (argc > 1) photoCheck(argv[1], false);
  if (argc > 2) photoCheck(argv[2], true);
#else
  (void)argc; (void)argv;
#endif
}
