// Host-only C++11 tests. All coordinates are in the 480 x 272 framebuffer.
#include "../Screen.h"
#include <cassert>
#include <cstdio>

namespace {
using namespace buoy;
static Stations data;
Reading station(const char *id,float lat,float lon) {
  Reading r{};
  strcpy(r.id,id);
  r.lat=lat; r.lon=lon;
  return r;
}

void projection() {
  Globe g;
  int x,y;
  assert(g.project(station("C",0,g.lon),x,y) && x==Globe::cx && y==Globe::cy);
  assert(g.project(station("N",90,g.lon),x,y) && y==Globe::cy-Globe::radius);
  assert(g.project(station("S",-90,g.lon),x,y) && y==Globe::cy+Globe::radius);
  assert(g.project(station("E",0,12),x,y) && x==Globe::cx+Globe::radius);
  assert(!g.project(station("BACK",0,13),x,y));
  assert(!g.project(station("BAD",NAN,12),x,y));
  g.lon=179;
  assert(g.project(station("SEAM",0,-179),x,y) && x>Globe::cx && x<Globe::cx+5);
  g.lon=-179;
  assert(g.project(station("SEAM",0,179),x,y) && x<Globe::cx && x>Globe::cx-5);
}

void motion() {
  Globe g;
  g.advance(100); g.advance(200);
  assert(g.elapsed==100 && g.lon>Globe{}.lon);
  const float before=g.lon;
  g.toggle(false);
  g.advance(300);
  assert(g.paused && before==g.lon && g.elapsed==100);
  g.toggle(false);
  g.advance(9000); g.advance(9100);
  assert(!g.paused && g.elapsed==200);
  g.drag(100);
  assert(g.paused && g.lon<before);
  g.drag(430);
  assert(g.lon>=-180 && g.lon<180);
  g.toggle(true);
  assert(g.lon==Globe{}.lon && !g.elapsed);
  g.advance(UINT32_MAX-49);
  g.advance(50);
  assert(g.elapsed==100);
}

void picking() {
  screen::View v{};
  auto &g=v.globe;
  v.stations=&data;
  data.rows[data.count++]=station("A",0,g.lon);
  data.rows[data.count++]=station("B",0,g.lon+180);
  data.rows[data.count++]=station("C",46,-78);
  data.indexRows();
  v.reindex();
  auto at=[&](int x,int y){return g.pick(v,x,y);};
  assert(at(g.cx,g.cy)==data.find("A"));
  assert(!at(g.cx+13,g.cy));
  g.drag(240);
  assert(at(g.cx,g.cy)==data.find("B"));
  assert(!at(-1,40) && !at(480,100) && !at(300,39) && !at(300,272));
  for (int m=0;m<Count;++m) {
    assert(!at(300,g.rowTop(m)));
    auto &r=v.feed.data.best[m];
    r=*data.find("C");
    assert(at(240,g.rowTop(m))==&r);
    assert(at(479,g.rowTop(m+1)-1)==&r);
  }
  g.toggle(true);
  v.options.region=1;
  v.reindex();
  assert(!at(g.cx,g.cy));
  int x,y;
  assert(g.project(*data.find("C"),x,y));
  assert(at(x,y)==data.find("C"));
  assert(at(310,50)==data.find("C"));
  v.options.region=2;
  v.reindex();
  assert(!at(x,y) && !at(310,50));
}
} // namespace

int main() {
  projection();
  motion();
  picking();
  puts("Globe projection, antimeridian, pause, drag, regions and leader taps passed");
}
