// Portable checks for the same decision logic the main loop runs after readFeed().
#include "../AlertAudio.h"
#include <cassert>
#include <cstdio>

namespace {
Stations stations;
Feed feed{};
buoy::Area area;
buoy::Logbook logbook;
Options options;
AlertAudio audio;
uint32_t now=1800000000U;

uint8_t listen(int hour=12) {
  return audio.update(feed,stations,area,logbook,options,now,hour);
}

uint8_t poll(int mask,int hour=12) {
  now+=60;
  stations.clear();
  auto &r=stations.rows[stations.count++];
  r={};
  strcpy(r.id,"44097");
  r.timestamp=r.waveTimestamp=now;
  r.wave=mask&1?2:1;
  r.wind=mask&2?10:5;
  r.pressure=mask&4?995:1010;
  r.water=mask&8?30:20;
  r.lat=21; r.lon=-158;
  stations.indexRows();
  area.build(stations,options.region);
  logbook.observe(stations,area,options,now);
  feed.fetched=now;
  return listen(hour);
}

void schedule() {
  assert(!options.audible);
  assert(AlertAudio::quiet(options,22) && AlertAudio::quiet(options,6));
  assert(!AlertAudio::quiet(options,7) && !AlertAudio::quiet(options,21));
  options.quietStart=10; options.quietEnd=16;
  assert(!AlertAudio::quiet(options,9) && AlertAudio::quiet(options,10));
  assert(AlertAudio::quiet(options,15) && !AlertAudio::quiet(options,16));
  options.quietStart=16;
  for (int h=0;h<24;++h) assert(AlertAudio::quiet(options,h));
  options.quietStart=24;
  assert(!AlertAudio::quiet(options,16) && AlertAudio::quiet(options,-1));
  options=Options{};
}

void limits() {
  options.levels[0]=4; options.levels[1]=10;
  options.levels[2]=12; options.levels[3]=33;
  options.audible=1;
  assert(!poll(15));  // Existing limits on first live download.
  assert(!poll(15) && !poll(0));
  assert(poll(15)==15 && !listen());
  for (int bit=1;bit<=8;bit*=2) {
    assert(!poll(0));
    assert(poll(bit)==bit);
    assert(!poll(bit));
  }
  assert(!poll(0) && !poll(1,23) && !poll(1,9));
  options.audible=0;
  assert(!poll(2));
  options.audible=1;
  assert(!poll(2));
  options.volume=0;
  assert(!poll(4));
  options.volume=3;
  assert(!poll(4));
  options.levels[0]=2;
  assert(!poll(0));  // Changing a limit alone can make a new alert active.
  options.region=2;
  assert(!poll(15)); // New region primes silently.
  assert(!poll(0) && poll(8)==8);
  // Save an inactive limit. Its first future crossing should play.
  options.levels[0]=4;
  logbook.observe(stations,area,options,now);
  audio.sync(logbook);
  assert(poll(1)==1);
  // Ignore stale timestamps even if the logbook still has a latched bit.
  stations.rows[0].timestamp=now-7200;
  logbook.active|=2;
  feed.fetched=++now;
  assert(!listen());
  feed.fault=true;
  assert(!poll(4));
  feed.fault=false; feed.cached=true;
  assert(!poll(4));
  feed.cached=false;
  now+=7201;
  assert(!listen());
}

void hurricanes() {
  auto &nhc=stations.cyclones;
  nhc.count=1;
  nhc.fetched=++now;
  auto &r=nhc.rows[0];
  strcpy(r.id,"AL012026"); strcpy(r.category,"Hurricane Cat 2");
  r.timestamp=now;
  assert(!listen()); // Already active at boot.
  nhc.fetched=++now;
  assert(!listen());
  strcpy(r.id,"EP022026"); strcpy(r.category,"Tropical storm");
  nhc.fetched=++now;
  assert(!listen());
  strcpy(r.category,"Hurricane Cat 1");
  nhc.fetched=r.timestamp=++now;
  assert(listen()==AlertAudio::Hurricane && !listen());
  nhc.fetched=r.timestamp=++now;
  assert(!listen());
  strcpy(r.id,"CP032026");
  nhc.fetched=++now; r.timestamp=now-9*3600;
  assert(!listen());
  nhc.fetched=r.timestamp=++now; nhc.fault=true;
  assert(!listen());
  nhc.fault=false;
  assert(!listen(23));
  nhc.fetched=r.timestamp=++now;
  assert(!listen(10));
}
}
int main() {
  schedule();
  limits();
  hurricanes();
  puts("Audible alert checks passed");
}
