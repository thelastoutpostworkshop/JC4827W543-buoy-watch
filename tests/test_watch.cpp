// Standalone C++11 test. Uses the same headers as the firmware without Arduino.
#include "../Screen.h"
#include "../AlertAudio.h"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace buoy;
const uint32_t now=1798192800U;
static Stations stations;

Reading reading(const char *id, float lat=45, float lon=-85) {
  Reading r{};
  assert(strlen(id)<sizeof(r.id));
  strcpy(r.id,id);
  r.lat=lat; r.lon=lon;
  r.timestamp=now; r.waveTimestamp=now-300;
  r.wave=1; r.wind=4; r.pressure=1010; r.water=15;
  r.rise=NAN;
  for (float &value:r.delta) value=NAN;
  return r;
}

void checkRegions() {
  // The named windows can overlap. Atlantic explicitly excludes Lakes,
  // Caribbean and Gulf stations, even inside its longitude interval.
  assert(inRegion(reading("A",41,-92.5f),1));
  assert(inRegion(reading("B",49.2f,-75.5f),1));
  assert(!inRegion(reading("C",40.99f,-80),1));
  assert(!inRegion(reading("D",43,-78),5));
  assert(!inRegion(reading("E",16,-70),5));
  assert(!inRegion(reading("F",27,-82),5));
  assert(inRegion(reading("G",35,-77),5));
  assert(inRegion(reading("H",16,-70),3));
  assert(inRegion(reading("I",27,-91),6));
  Reading hawaii=reading("J",21,-158);
  assert(inRegion(hawaii,0) && inRegion(hawaii,2) && inRegion(hawaii,4));
  assert(inRegion(reading("K",54,-179),7) && inRegion(reading("L",54,179),7));
  stations.clear();
  stations.rows[stations.count++]=reading("ATL",40.9f,-79);
  stations.rows[stations.count++]=reading("LAKE",41.1f,-79);
  stations.indexRows();
  Map map;
  int x,y;
  assert(map.project(40.9f,-79,x,y));
  assert(map.nearest(stations,x,y,-1,1)==1);
  assert(map.nearest(stations,x,y,-1,5)==0);
  assert(map.nearest(stations,x,y,-1,2)==-1);
}

void rankings() {
  stations.clear();
  Reading outside=reading("SEA",21,-157);
  outside.wave=19;
  stations.rows[stations.count++]=outside;
  for (int i=12;i>=1;--i) {
    char id[16];
    snprintf(id,sizeof(id),"L%02d",i);
    Reading r=reading(id);
    r.wave=i; r.pressure=990+i; r.water=i;
    r.wind=i==12 ? NAN : float(i);
    r.rise=i-10;
    stations.rows[stations.count++]=r;
  }
  stations.indexRows();
  screen::View v{};
  v.stations=&stations;
  v.feed.data.best[Waves]=outside;
  v.page=screen::Page::Top;
  v.reindex();
  assert(v.area.total==13 && v.listSize()==10);
  assert(!strcmp(v.listId(0),"SEA") && !strcmp(v.leader(Waves)->id,"SEA"));
  v.options.region=1;
  v.reindex();
  assert(v.area.total==12 && v.listSize()==10);
  assert(!v.listId(-1) && !v.listId(10));
  for(int i=0;i<10;++i) {
    assert(stations.rows[v.rank(Waves)[i]].wave==12-i);
    assert(stations.rows[v.rank(Pressure)[i]].pressure==991+i);
  }
  assert(v.leader(Wind)->wind==11);
  assert(v.leader(Warm)->water==12 && v.leader(Cold)->water==1);
  v.metric=Rising;
  assert(v.listSize()==2 && v.leader(Rising)->rise==2);
  v.options.region=6;
  v.reindex();
  assert(!v.area.total && !v.listSize() && !v.leader(Waves));
  // A recent report may carry an older wave measurement. Break ties on
  // wave time for wave ranks, on report time for wind, and then on ID.
  stations.clear();
  stations.rows[stations.count++]=reading("A");
  stations.rows[stations.count++]=reading("B");
  stations.rows[stations.count++]=reading("C");
  stations.rows[0].waveTimestamp-=60;
  stations.rows[1].timestamp-=60;
  stations.indexRows();
  v.options.region=1;
  v.reindex();
  assert(!strcmp(v.leader(Waves)->id,"B") && !strcmp(v.leader(Wind)->id,"A"));
}

void stormSignals() {
  Reading r=reading("TEST");
  assert(isnan(hourly(r,Pressure)) && !signals(r));
  r.delta[Pressure]=-1; r.deltaMinutes[Pressure]=30;
  r.delta[Waves]=.25f; r.deltaMinutes[Waves]=30;
  r.delta[Wind]=1; r.deltaMinutes[Wind]=20;
  assert(signals(r)==3);
  ++r.deltaMinutes[Wind];
  assert(signals(r)==2);
  r.delta[Pressure]=1;
  r.delta[Waves]=NAN;
  assert(!signals(r));
  stations.clear();
  for(int i=0;i<16;++i) {
    char id[16];
    snprintf(id,sizeof(id),"S%02d",i);
    Reading s=reading(id);
    for (int m=0;m<i%4;++m) {
      s.deltaMinutes[m]=60;
      s.delta[m]=m==Pressure ? -2.f : 4.f;
    }
    stations.rows[stations.count++]=s;
  }
  stations.indexRows();
  Area area{};
  area.build(stations,1);
  assert(area.watchCount==10);
  const int expected[]={3,7,11,15,2,6,10,14,1,5};
  for (int i=0;i<10;++i) assert(area.watch[i]==expected[i]);
  area.build(stations,2);
  assert(!area.watchCount);
}

void alerts() {
  Options o;
  o.region=1;
  o.levels[0]=4; o.levels[1]=12; o.levels[2]=12; o.levels[3]=29;
  o.units=1; o.windMode=2;
  assert(o.threshold(0)==2 && o.threshold(1)==12 && o.threshold(2)==995 && o.threshold(3)==26);
  stations.clear();
  stations.rows[stations.count++]=reading("A");
  stations.rows[stations.count++]=reading("B");
  stations.rows[stations.count++]=reading("Z",21,-156);
  auto &a=stations.rows[0], &b=stations.rows[1], &z=stations.rows[2];
  z.wave=9; z.wind=30; z.pressure=975; z.water=31;
  Area area{};
  Logbook book{};
  auto observe=[&]() {
    stations.indexRows();
    area.build(stations,o.region);
    return book.observe(stations,area,o,now);
  };
  // Records stay global even though Hawaii is outside the alert region.
  assert(observe() && book.valid() && !book.count && !book.active);
  assert(book.records[0].value==9 && book.records[0].time==z.waveTimestamp);
  assert(book.records[1].value==30 && book.records[1].time==now);
  assert(book.records[2].value==975 && !book.records[2].region);
  assert(!observe());
  a.wave=2; a.wind=12; b.pressure=995; b.water=26;
  assert(observe() && book.active==15 && book.count==4);
  screen::View v{};
  v.online=true; v.options=o; v.utc=now;
  v.stations=&stations;v.log=&book;
  v.reindex();
  assert(v.activeAlerts()==15);
  v.feed.cached=true;
  assert(!v.activeAlerts());
  v.feed.cached=false;
  v.feed.fault=true;
  assert(!v.activeAlerts());
  v.feed.fault=false;
  v.utc=now+7200;
  assert(!v.activeAlerts() && book.active==15);
  v.utc=now;
  v.area.top[Waves][0]=-1;
  assert(v.activeAlerts()==14 && book.active==15);
  assert(book.events[0].metric==Warm && !strcmp(book.events[0].id,"B"));
  assert(book.events[3].metric==Waves && book.events[3].time==a.waveTimestamp);
  for(int i=0;i<4;++i) assert(book.events[i].region==1);
  b.wave=3;
  assert(!observe() && book.count==4); // A different leader keeps the latch.
  a.wave=b.wave=1;
  assert(observe() && book.active==14 && book.count==4);
  a.wave=3;
  a.waveTimestamp=now-7200; // The wave is stale while the report is current.
  assert(!observe());
  a.waveTimestamp=now+60;
  assert(!observe());
  a.waveTimestamp=now-60;
  assert(observe() && book.active==15 && book.count==5);
  o.levels[Waves]=0;
  assert(observe() && book.active==14 && book.count==5);
  o.region=2;
  assert(observe() && book.count==8 && book.events[0].region==2);
  z.wave=8; z.wind=29; z.pressure=980;
  assert(!observe() && book.records[0].value==9 && book.records[2].value==975);
  z.wave=10; z.wind=32; z.pressure=968;
  assert(observe() && book.records[0].value==10 && book.records[1].value==32 &&
         book.records[2].value==968 && book.count==8);
  for(int n=0;n<20;++n) {
    z.water=25;
    assert(observe() && !(book.active&8));
    z.water=26+n*.5f;
    assert(observe() && (book.active&8) && book.valid());
  }
  assert(book.count==16);
  for(int i=0;i<16;++i) assert(book.events[i].value==26+(19-i)*.5f);
  Logbook corrupt=book;
  corrupt.events[15].value=NAN;
  assert(!corrupt.valid());
  corrupt=book; corrupt.records[0].metric=Count;
  assert(!corrupt.valid());
  corrupt=book; corrupt.count=17;
  assert(!corrupt.valid());
}

void favorites() {
  stations.clear();
  stations.rows[stations.count++]=reading("A");
  stations.rows[stations.count++]=reading("B");
  stations.rows[stations.count++]=reading("Z",21,-156);
  stations.rows[2].wind=NAN;
  stations.indexRows();
  screen::View v{};
  v.stations=&stations;
  v.options.rotateSaved=1;
  assert(!v.favorites());
  assert(v.options.toggle("MISSING") && v.options.toggle("B") && v.options.toggle("A"));
  v.reindex();
  assert(v.favorites() && !strcmp(v.current()->id,"B"));
  v.advance();
  assert(!strcmp(v.current()->id,"A"));
  v.advance();
  assert(!strcmp(v.current()->id,"B") && v.metric==Waves);
  strcpy(v.options.pinned,"Z");
  assert(!v.favorites() && !strcmp(v.current()->id,"Z"));
  v.advance();
  assert(v.metric==Pressure && !strcmp(v.current()->id,"Z"));
  v.page=screen::Page::Station;
  strcpy(v.id,"A");
  assert(!strcmp(v.current()->id,"A"));
  v.page=screen::Page::Home;
  stations.clear();
  v.reindex();
  assert(!v.current());
  v.options.pinned[0]=0;
  v.reindex();
  v.advance();
  assert(!v.current());
  stations.rows[stations.count++]=reading("A");
  stations.indexRows();
  v.reindex();
  assert(!strcmp(v.current()->id,"A"));
  assert(v.options.toggle("B") && v.options.toggle("MISSING"));
  v.reindex();
  assert(v.favorite==0 && !strcmp(v.current()->id,"A"));
}

void preferences() {
  Options defaults;
  assert(defaults.valid() && defaults.version==7 && defaults.web && !defaults.audible);
  assert(defaults.volume==3 && defaults.intro && defaults.quietStart==22 && defaults.quietEnd==7);
  // Construct the historical v4 byte layout independently of Options.
  uint8_t v4[133]={4,1,4,3,2,2,0};
  memcpy(v4+7,"A1",3);
  memcpy(v4+19,"B2",3);
  v4[127]=2; v4[128]=Warm; v4[129]=1;
  v4[130]=1; v4[131]=8; v4[132]=1;
  Options o;
  o.region=3; o.levels[0]=2; o.homeSet=1;
  assert(o.restore(v4,sizeof(v4)) && o.valid() && o.version==7);
  assert(o.units && o.brightness==4 && o.refreshMinutes()==30 && !o.automatic);
  assert(o.slot("A1")==0 && o.slot("B2")==1 && o.windMode==2);
  assert(o.startMetric==Warm && o.reducedMotion && o.useUTC && o.zone==8 && o.hour12);
  assert(!o.region && !o.homeSet && !o.pinned[0] && !o.rotateSaved && !o.levels[0]);
  assert(o.dimStart==24 && o.dimEnd==7 && !o.sleepSeconds());
  assert(!o.restore(v4,132) && !o.restore(nullptr,133));
  v4[132]=2;
  assert(!o.restore(v4,133) && o.hour12==1);
  o.region=regionCount-1; o.theme=3; o.sleep=5; o.dimEnd=23; o.rotateSaved=1;
  o.homeSet=1; o.homeLat=-90; o.homeLon=180;
  strcpy(o.pinned,"A1");
  for(int i=0;i<4;++i) o.levels[i]=Options::maxLevel(i);
  assert(o.valid() && o.sleepSeconds()==1800);
  Options loaded;
  auto load=[&](const Options &candidate) {
    uint8_t bytes[sizeof(Options)];
    memcpy(bytes,&candidate,sizeof(bytes));
    return loaded.restore(bytes,sizeof(bytes));
  };
  assert(load(o) && loaded.homeLon==180 && loaded.theme==3 && loaded.levels[3]==43);
  uint8_t v5[164];
  memcpy(v5,&o,sizeof(v5));v5[0]=5;
  loaded.volume=0;loaded.intro=0;
  assert(loaded.restore(v5,sizeof(v5)) && !strcmp(loaded.pinned,"A1") && loaded.theme==3 &&
         loaded.homeLon==180 && loaded.volume==3 && loaded.intro==1);
  // The two spare bytes at the end of the old record must not populate
  // the new alert or web controls. Keep the user's volume and intro choice.
  uint8_t v6[168];
  memcpy(v6,v5,sizeof(v5)); v6[0]=6;
  v6[164]=8; v6[165]=0; v6[166]=0; v6[167]=0;
  loaded.audible=1; loaded.quietStart=24; loaded.quietEnd=0; loaded.web=0;
  assert(loaded.restore(v6,sizeof(v6)) && loaded.valid() && loaded.version==7);
  assert(!strcmp(loaded.pinned,"A1") && loaded.homeLon==180 && loaded.levels[3]==43);
  assert(loaded.volume==8 && !loaded.intro && !loaded.audible && loaded.web);
  assert(loaded.quietStart==22 && loaded.quietEnd==7);
  assert(!loaded.restore(v6,sizeof(v6)-1));
  v6[164]=11;
  assert(!loaded.restore(v6,sizeof(v6)) && loaded.volume==8);
  v6[164]=8; v6[0]=7;
  assert(!loaded.restore(v6,sizeof(v6)));
  o.volume=0;o.intro=0;
  assert(load(o) && !loaded.volume && !loaded.intro);
  o.audible=1; o.quietStart=24; o.quietEnd=23; o.web=0;
  assert(load(o) && loaded.audible && loaded.quietStart==24 && loaded.quietEnd==23 && !loaded.web);
  Options bad=o;
  bad.version=6;assert(!load(bad));
  bad=o;bad.version=8;assert(!load(bad));
  bad=o;bad.audible=2;assert(!load(bad));
  bad=o;bad.quietStart=25;assert(!load(bad));
  bad=o;bad.quietEnd=24;assert(!load(bad));
  bad=o;bad.web=2;assert(!load(bad));
  bad=o;
  bad.volume=11;assert(!load(bad));
  bad=o;bad.intro=2;assert(!load(bad));
  bad=o;bad.pinned[0]='!';
  assert(!load(bad));
  bad=o; memset(bad.pinned,'Z',sizeof(bad.pinned));
  assert(!load(bad));
  bad=o; bad.homeLat=NAN; assert(!load(bad));
  bad=o; bad.homeLon=-181; assert(!load(bad));
  bad=o; bad.region=regionCount; assert(!load(bad));
  bad=o; bad.rotateSaved=2; assert(!load(bad));
  bad=o; bad.theme=4; assert(!load(bad));
  bad=o; bad.dimStart=25; assert(!load(bad));
  bad=o; bad.dimEnd=24; assert(!load(bad));
  bad=o; bad.sleep=6; assert(!load(bad));
  for(int i=0;i<4;++i) { bad=o; ++bad.levels[i]; assert(!load(bad)); }
  assert(loaded.valid() && loaded.sleep==5 && !strcmp(loaded.pinned,"A1"));
  assert(loaded.audible && !loaded.web && loaded.quietStart==24 && loaded.quietEnd==23);
}

void quietHours() {
  Options o;
  for (int hour=0;hour<24;++hour)
    assert(AlertAudio::quiet(o,hour)==(hour>=22 || hour<7));
  o.quietStart=9; o.quietEnd=18;
  for (int hour=0;hour<24;++hour)
    assert(AlertAudio::quiet(o,hour)==(hour>=9 && hour<18));
  o.quietStart=o.quietEnd;
  for (int hour=0;hour<24;++hour) assert(AlertAudio::quiet(o,hour));
  o.quietStart=24;
  for (int hour=0;hour<24;++hour) assert(!AlertAudio::quiet(o,hour));
  assert(AlertAudio::quiet(o,-1) && AlertAudio::quiet(o,24));
}
} // namespace

int main() {
  checkRegions();
  rankings();
  stormSignals();
  alerts();
  favorites();
  preferences();
  quietHours();
  puts("Regions, rankings, signals, alerts, records, pins, v4/v5/v6 migration, v7 settings and quiet hours passed");
}
