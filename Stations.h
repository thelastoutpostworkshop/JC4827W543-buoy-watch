#pragma once
#include "BuoyData.h"

namespace buoy {
constexpr const char *regions[]={"Worldwide","Great Lakes","Hawaii","Caribbean","Pacific","Atlantic","Gulf","Alaska"};
constexpr int regionCount=sizeof(regions)/sizeof(regions[0]);
// Geographic windows intentionally overlap (for example Hawaii and Pacific).
inline bool inRegion(const Reading &r,int area) {
  float a=r.lat,b=r.lon;
  switch(area) {
    case 1:return a>=41 && a<=49.2f && b>=-92.5f && b<=-75.5f;
    case 2:return a>=16 && a<=30 && b>=-179 && b<=-150;
    case 3:return a>=9 && a<=23.5f && b>=-89 && b<=-59;
    case 4:return b<=-105 || b>=120 || (a<20 && b<=-90);
    case 5:return b>=-82 && b<=20 && !inRegion(r,1) && !inRegion(r,3) && !inRegion(r,6);
    case 6:return a>=18 && a<=31 && b>=-98 && b<=-81;
    case 7:return a>=50 && a<=73 && (b<=-130 || b>=165);
    default:return true;
  }
}
// Equirectangular viewport. The map occupies columns 0..479 and rows 40..231.
// A drag moves the map in screen pixels. Positive latitude points north.
struct Map {
  float lon = 0, lat = 0;
  int zoom = 0;

  bool project(float latitude, float longitude, int &x, int &y) const {
    if (!(latitude >= -90 && latitude <= 90 && longitude >= -180 && longitude <= 180))
      return false;
    const float s = scale();
    const float center = clampLat(lat);
    float px = (wrap(longitude - lon) + 180.f/s) * (s * 480.f / 360.f);
    float py = 40.f + (center + 90.f/s - latitude) * (s * 192.f / 180.f);
    // Both poles belong to the world. Put the exact south pole in its final row.
    if (latitude == -90 && center == -90.f + 90.f/s) py = 231;
    if (zoom == 0 && px >= 480) px = 479;
    if (px < 0 || px >= 480 || py >= 232 || py < 40) return false;
    x = int(px);
    y = int(py);
    return true;
  }

  // Sample pixel centers, keeping the rightmost column just west of the seam.
  void geo(int x, int y, float &latitude, float &longitude) const {
    const float s = scale();
    longitude = wrap(lon + (x - 239.5f) * (360.f / 480.f) / s);
    latitude = clampLat(lat) - (y - 135.5f) * (180.f / 192.f) / s;
  }

  void pan(int dx, int dy) {
    lon = wrap(lon - dx * (360.f / 480.f) / scale());
    lat = clampLat(clampLat(lat) + dy * (180.f / 192.f) / scale());
  }
  void changeZoom(int delta) {
    zoom = delta > 6 - zoom ? 6 : delta < -zoom ? 0 : zoom + delta;
    lon = wrap(lon);
    lat = clampLat(lat);
  }

  // Search by distance, then by station ID (directory order). Repeated taps
  // advance through all hits within 14 px, including coincident positions.
  int nearest(const Directory &d, int x, int y, int after = -1,int region=0) const {
    if (x < 0 || x >= 480 || y < 40 || y >= 232) return -1;
    const int limit = 14 * 14;
    int previous = -1;
    if (after >= 0 && after < d.count) {
      previous = distance2(d.rows[after], x, y);
      if (previous > limit) previous = -1;
    }
    int first = -1, firstDist = limit + 1, next = -1, nextDist = limit + 1;
    for (int i = 0; i < d.count; ++i) {
      if (!inRegion(d.rows[i],region)) continue;
      int dist = distance2(d.rows[i], x, y);
      if (dist > limit) continue;
      if (dist < firstDist) { first = i; firstDist = dist; }
      if ((dist > previous || (dist == previous && i > after)) && dist < nextDist) {
        next = i;
        nextDist = dist;
      }
    }
    return next >= 0 ? next : first;
  }

private:
  float scale() const { return float(1 << (zoom < 0 ? 0 : zoom > 6 ? 6 : zoom)); }
  float clampLat(float v) const {
    const float limit = 90.f - 90.f / scale();
    return v < -limit ? -limit : v > limit ? limit : v;
  }
  static float wrap(float v) {
    if (v >= 180 || v < -180) v -= 360.f * floorf((v + 180.f) / 360.f);
    return v;
  }
  int distance2(const Reading &r, int x, int y) const {
    int px, py;
    if (!project(r.lat, r.lon, px, py)) return 480*480 + 192*192;
    return (px-x)*(px-x) + (py-y)*(py-y);
  }
};
} // namespace buoy
