// g++ -std=c++11 -Wall -Wextra -Werror tests/test_daily.cpp -o /tmp/test_daily
#include "../Daily.h"
#include <assert.h>
#include <stdio.h>

using namespace buoy;
static Daily daily;
static Directory dir;
static Logbook book;
static Feed feed{};
constexpr uint32_t base=1798192800U; // 2026-12-25 10:00:00 UTC

static Reading sample(const char *id,uint32_t t,float wave,float wind,float pressure) {
  Reading r{};
  strcpy(r.id,id);
  r.timestamp=r.waveTimestamp=t;
  r.wave=wave;
  r.wind=wind;
  r.pressure=pressure;
  r.rise=r.water=NAN;
  return r;
}
static void update(uint32_t now) {
  feed.fetched=now;
  dir.indexRows();
  daily.observe(dir,feed,book,now);
  if (!feed.cached && !feed.fault) {
    Area area;
    Options options;
    area.build(dir,0);
    book.observe(dir,area,options,now);
  }
}

int main() {
  const auto &s=daily.report;
  assert(!daily.stationAt(70));
  dir.count=2;
  dir.rows[0]=sample("A",base,5,8,990);
  dir.rows[1]=sample("B",base+60,4,19,1000);
  feed.cached=true;
  update(base+60);
  feed.cached=false;
  feed.fault=true;
  update(base+120);
  assert(!s.updates && !s.rows[0].id[0]);
  feed.fault=false;
  update(base+180);
  assert(s.updates==1 && !s.recordMask);
  assert(s.first==base+180 && s.first==s.last);
  assert(!strcmp(daily.stationAt(70),"A") && !strcmp(daily.stationAt(109),"A"));
  assert(!strcmp(daily.stationAt(110),"B") && !strcmp(daily.stationAt(150),"A"));
  assert(!daily.stationAt(69) && !daily.stationAt(190) && !daily.stationAt(270));
  // The UI receives periodic publications, sometimes with a new download
  // timestamp but no changes to the reports. Neither extends coverage.
  daily.observe(dir,feed,book,base+240);
  update(base+300);
  assert(s.updates==1 && s.last==base+180);
  auto &b=dir.rows[1];
  b=sample("B",base+1800,3,23,996);
  b.rise=2.5f;
  b.delta[Pressure]=-3;
  b.deltaMinutes[Pressure]=30;
  update(base+1800);
  assert(s.updates==2 && s.last==base+1800);
  assert(s.recordMask==(1U<<Wind));
  assert(s.rows[3].value==2.5f && s.rows[4].value==-6);
  assert(!strcmp(daily.stationAt(269),"B"));
  // Different wave and station clocks. A repeated wave must not count as new.
  b.timestamp=base+2400;
  b.wind=23;
  b.pressure=985;
  b.delta[Pressure]=-1;
  update(base+2400);
  assert(s.rows[1].time==base+1800 && s.rows[3].time==base+1800);
  assert(s.rows[2].value==985 && s.rows[2].time==base+2400);
  assert(s.recordMask==((1U<<Wind)|(1U<<Pressure)));
  assert(s.updates==3);
  // Expiration is by observation time. The runner-up at the first download
  // becomes the leader when its older, initially stronger neighbor expires.
  feed.cached=true;
  daily.observe(dir,feed,book,base+86400);
  assert(s.rows[0].value==4 && s.rows[0].time==base+60);
  daily.observe(dir,feed,book,base+86460);
  assert(s.rows[0].value==3);
  daily.observe(dir,feed,book,base+86400+2400);
  assert(!s.updates && !s.first && !s.last && !s.recordMask && !daily.stationAt(70));
  // Reuse the same minute slots on subsequent days.
  feed.cached=false;
  dir.count=1;
  dir.rows[0]=sample("C",base+172800,9,32,975);
  update(base+172800);
  assert(s.updates==1 && s.recordMask==7);
  assert(!strcmp(daily.stationAt(110),"C"));
  assert(!s.rows[3].id[0] && !s.rows[4].id[0]);
  printf("Rolling 24h report, fresh samples, record markers and station taps passed (%zu bytes)\n",
         sizeof(Daily));
}
