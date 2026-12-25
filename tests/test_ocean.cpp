#include "../Ocean.h"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
constexpr int width=480, height=272;
uint16_t frame[width*height], saved[width*height];

uint32_t at(const char *utc) {
  return buoy::detail::utc(utc);
}

void phases() {
  // U.S. Naval Observatory, Dates of Primary Phases of the Moon (UT).
  // https://aa.usno.navy.mil/calculated/moon/phases?year=2026
  const struct { const char *utc, *name; float amount; } samples[] = {
    {"2026 01 18 19 52 ","New moon",0}, {"2026 01 26 04 47 ","First quarter",.5f},
    {"2026 02 01 22 09 ","Full moon",1}, {"2026 02 09 12 43 ","Last quarter",.5f},
    {"2026 12 09 00 52 ","New moon",0}, {"2026 12 17 05 42 ","First quarter",.5f},
    {"2026 12 24 01 28 ","Full moon",1}, {"2026 12 30 18 59 ","Last quarter",.5f}
  };
  for (const auto &s:samples) {
    auto t=at(s.utc);
    assert(!strcmp(ocean::moonPhase(t),s.name));
    assert(fabsf(ocean::moonFraction(t)-s.amount)<.02f);
  }
  assert(!strcmp(ocean::moonPhase(at("2026 12 13 00 00 ")),"Waxing crescent"));
  assert(!strcmp(ocean::moonPhase(at("2026 12 20 00 00 ")),"Waxing gibbous"));
  assert(!strcmp(ocean::moonPhase(at("2026 12 27 00 00 ")),"Waning gibbous"));
  assert(!strcmp(ocean::moonPhase(at("2026 12 04 00 00 ")),"Waning crescent"));
  assert(!strcmp(ocean::moonPhase(0),"--") && isnan(ocean::moonFraction(0)));
}

void conditions() {
  buoy::Reading r{};
  r.lat=5; r.lon=0; r.wind=1; r.wave=.2f; r.period=8; r.pressure=1025;
  r.timestamp=at("2026 12 17 00 00 ");
  assert(!strcmp(ocean::light(r,0),"NIGHT"));
  assert(!strcmp(ocean::light(r,r.timestamp+43200),"DAY"));
  // The first-quarter disk should be bright on opposite sides of the
  // same phase symbol when viewed from opposite hemispheres.
  auto bright=[](int x) { return (frame[33*width+x]>>11)>25; };
  ocean::draw(frame,0,180,0,r,0);
  assert(!bright(94) && bright(114));
  r.lat=-5;
  ocean::draw(frame,0,180,0,r,0);
  assert(bright(94) && !bright(114));

  auto render=[&](float t) { ocean::draw(frame,0,180,t,r,r.timestamp+43200); };
  render(0);
  memcpy(saved,frame,sizeof(frame));
  render(1);
  assert(memcmp(saved,frame,sizeof(frame)));
  render(0);
  assert(!memcmp(saved,frame,sizeof(frame)));
  r.pressure=986;
  render(0);
  assert(memcmp(saved,frame,60*width*sizeof(*frame)));
  r.wind=23; r.wave=8;
  render(0);
  // Daytime foam white should be much more abundant in steep rough seas.
  int added=0;
  for (int i=90*width;i<180*width;++i) {
    added += (frame[i]>=0xf7ff) - (saved[i]>=0xf7ff);
  }
  assert(added>100);
}

void bounds() {
  buoy::Reading r{};
  r.lat=r.lon=r.wave=r.wind=r.pressure=r.period=NAN;
  assert(!strcmp(ocean::light(r,0),"--"));
  ocean::draw(frame,0,height,NAN,r,0);
  for (int h=1;h<=height;++h) {
    r.lat=h%175-87; r.lon=h-136;
    r.wind=h%3==0 ? NAN : float(h%36);
    r.wave=h%5==0 ? NAN : float(h%21);
    r.period=h%7==0 ? NAN : float(h%30);
    r.pressure=h%11==0 ? NAN : 980+h%60;
    int y=(height-h)/2;
    memset(frame,0xaa,sizeof(frame));
    ocean::draw(frame,y,y+h,h*.4f,r,1700000000U+h*900);
    for (int i=0;i<width*y;++i) assert(frame[i]==0xaaaa);
    for (int i=(y+h)*width;i<width*height;++i) assert(frame[i]==0xaaaa);
    // Every pixel of the strip must be independent of the previous frame.
    memcpy(saved,frame,sizeof(frame));
    memset(frame,0,sizeof(frame));
    ocean::draw(frame,y,y+h,h*.4f,r,1700000000U+h*900);
    assert(!memcmp(frame+y*width,saved+y*width,h*width*sizeof(*frame)));
  }
}
} // namespace

int main() {
  phases();
  conditions();
  bounds();
  puts("Lunar phases, hemisphere, sea state, repeatability and all 272 strip heights passed");
}
