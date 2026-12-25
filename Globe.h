#pragma once
#include "Stations.h"

namespace buoy {
// Orthographic view from the equator. Rotation, picking and drawing all use
// the same longitude, so a finger always selects the last rendered position.
struct Globe {
  static constexpr int cx=119, cy=145, radius=94, split=240;
  float lon=-78;
  bool paused=false;
  uint32_t last=0, elapsed=0;

  static float wrap(float degrees) {
    return degrees-360.f*floorf((degrees+180.f)/360.f);
  }
  void advance(uint32_t now) {
    if (paused) return;
    uint32_t dt=last ? now-last : 0;
    last=now;
    if (dt>350) return; // Re-entering after a pause or a different page.
    elapsed+=dt;
    lon=wrap(lon+.0075f*dt);
  }
  void drag(int dx) {
    lon=wrap(lon-dx*.75f);
    paused=true;
    last=0;
  }
  void toggle(bool reducedMotion) {
    if (reducedMotion) *this=Globe{};
    else { paused=!paused; last=0; }
  }
  bool project(const Reading &r,int &x,int &y) const {
    if (!(fabsf(r.lat)<=90 && fabsf(r.lon)<=180)) return false;
    float d=wrap(r.lon-lon);
    if (fabsf(d)>90) return false;
    constexpr float rad=.01745329252f;
    float latitude=r.lat*rad;
    x=int(cx+.5f+radius*cosf(latitude)*sinf(d*rad));
    y=int(cy+.5f-radius*sinf(latitude));
    return true;
  }
  static int rowTop(int metric) { return 40+metric*232/Count; }
  template<class View>
  const Reading *pick(const View &v,int x,int y) const {
    if (x<0 || x>=480 || y<40 || y>=272) return nullptr;
    if (x>=split) {
      int m=0;
      while (m+1<Count && y>=rowTop(m+1)) ++m;
      const auto *leader=v.leader(m);
      return leader && leader->id[0] && isfinite(metricValue(*leader,m)) ? leader : nullptr;
    }
    if (!v.stations) return nullptr;
    const Reading *result=nullptr;
    int best=12*12+1;
    for (int i=0;i<v.stations->count;++i) {
      const auto &r=v.stations->rows[i];
      int u,w;
      if (!inRegion(r,v.options.region) || !project(r,u,w)) continue;
      int distance=(u-x)*(u-x)+(w-y)*(w-y);
      if (distance<best) { result=&r; best=distance; }
    }
    // A leader is painted over all nearby points, including exact ties.
    // Favor the topmost circle when the tap falls within its visible disk.
    for (int m=Count-1;m>=0;--m) {
      const auto *r=v.leader(m);
      int u,w;
      if (r && r->id[0] && isfinite(metricValue(*r,m)) && project(*r,u,w) &&
          (u-x)*(u-x)+(w-y)*(w-y)<=25) return r;
    }
    return result;
  }
};
} // namespace buoy
