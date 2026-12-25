// C++11. To include the JSON checks, define BUOY_TEST_CJSON and link cJSON.
// Optional arguments: paths to one active and one empty NHC JSON file.
#include "../Feed.h"
#include <assert.h>
#include <stdio.h>

using namespace buoy;
static Catalog catalog;
static History history;
static Directory dir,offline;
static Snapshot snapshot,restored;
static const uint32_t start=1798192800U; // 2026-12-25 10:00 UTC

static void trendTests() {
  assert(catalog.addLine("<station id='WAVE1' name='A station with a long name' type='buoy'/>"));
  const char *first="WAVE1 30 -125 2026 12 25 10 00 360 12 14 4 7 MM MM 1000 MM 9 13";
  assert(history.addLine(first,catalog,start));
  assert(history.addLine(first,catalog,start+300));
  history.summarize(start+300,snapshot,&dir);
  assert(dir.count==1);
  const auto &r=dir.rows[0];
  assert(r.direction==360 && r.gust==14);
  for (int i=0;i<4;++i) assert(isnan(r.delta[i]) && !r.deltaMinutes[i]);
  assert(history.addLine("WAVE1 30 -125 2026 12 25 10 10 0 10 15 MM MM MM MM MM MM 10 13",catalog,start+600));
  assert(history.addLine("WAVE1 30 -125 2026 12 25 10 30 30 16 24 3 9 MM MM 996 MM 10 13.5",catalog,start+1800));
  history.summarize(start+1800,snapshot,&dir);
  assert(r.direction==30 && r.gust==24);
  assert(r.delta[0]==-1 && r.deltaMinutes[0]==30 && r.rise==-2);
  assert(r.delta[1]==6 && r.deltaMinutes[1]==20);
  assert(r.delta[2]==-4 && r.deltaMinutes[2]==30);
  assert(r.delta[3]==.5f && r.deltaMinutes[3]==20);
  assert(!snapshot.best[Rising].id[0]);
  assert(history.addLine("WAVE1 30 -125 2026 12 25 10 40 MM MM MM MM MM MM MM 995 MM MM MM",catalog,start+2400));
  history.summarize(start+2400,snapshot,&dir);
  assert(isnan(r.gust) && isnan(r.direction) && isnan(r.delta[1]));
  assert(r.delta[0]==-1 && r.deltaMinutes[0]==30 && r.delta[2]==-5 && r.deltaMinutes[2]==40);
  ObservationCache cache{};
  cache.capture(dir,start+2400,nullptr,0);
  assert(cache.restore(offline,restored));
  const auto *saved=offline.find("wave1");
  assert(saved && saved->waveTimestamp==start+1800 && saved->timestamp==start+2400);
  assert(saved->delta[2]==-5 && saved->deltaMinutes[2]==40 && isnan(saved->wind));
  assert(restored.best[Waves].timestamp==start+1800 && restored.best[Pressure].timestamp==start+2400);
  history.summarize(start+7200,snapshot,&dir);
  assert(isnan(r.delta[0]) && !r.deltaMinutes[0] && isnan(r.rise));
}

static void cacheTests() {
  // Force the selection to choose between ordinary stations and favorites.
  char ids[11][12]{};
  char text[140];
  for (int i=0;i<40;++i) {
    snprintf(text,sizeof(text),"<station id='ST%02d' type='buoy'/>",i);
    assert(catalog.addLine(text));
    snprintf(text,sizeof(text),"ST%02d 0 179 2026 12 25 13 00 30 %d 42 %d 9 MM MM %d MM MM %d",
             i,i,39-i,i+990,i);
    assert(history.addLine(text,catalog,start+10800));
    if (i<11) snprintf(ids[i],sizeof(ids[i]),"ST%02u",unsigned(i+12)%100);
  }
  history.summarize(start+10800,snapshot,&dir);
  assert(dir.count==40);
  ObservationCache cache{};
  cache.capture(dir,start+10800,ids,11);
  assert(cache.count==17 && cache.valid());
  assert(cache.restore(offline,restored) && restored.reporting==17 && offline.count==17);
  for (const auto &id:ids) assert(offline.find(id));
  for (int i=0;i<Count;++i) assert(!strcmp(restored.best[i].id,snapshot.best[i].id));
  cache.version=99;
  assert(!cache.restore(offline,restored) && restored.reporting==17);
  cache.version=1;
  cache.rows[0].timestamp=cache.fetched+10;
  assert(!cache.valid());
  cache.rows[0].timestamp=cache.fetched;
  cache.rows[0]=cache.rows[1];
  assert(!cache.valid());
  cache.count=18;
  assert(!cache.valid());
  printf("Independent sensor trends and %zu-byte offline cache passed\n",sizeof(cache));
}

#if defined(BUOY_TEST_CJSON)
static void cycloneTests() {
  Cyclones list{};
  assert(!updateCyclones(list,nullptr,start) && list.fault && !list.fetched);
  const char *file=R"({"activeStorms":[
    {"id":"al012026","name":"Example","classification":"HU","intensity":"100",
     "latitudeNumeric":16.2,"longitudeNumeric":-56.5,"lastUpdate":"2026-12-25T10:00:00.000Z"},
    {"id":"ep032026","name":"Test","classification":"TS","intensity":40,
     "latitude":"16.2N","longitude":"115.3W"},
    {"id":"cp022026","classification":"TD","latitudeNumeric":0,"longitudeNumeric":-170}
  ]})";
  assert(updateCyclones(list,file,start) && list.fetched==start && !list.fault && list.count==3);
  assert(!strcmp(list.rows[0].category,"Hurricane Cat 3") && list.rows[0].timestamp==start);
  assert(fabsf(list.rows[0].wind-51.4444f)<.001f);
  assert(list.rows[1].lon==-115.3f && list.rows[1].lat==16.2f);
  assert(isnan(list.rows[2].wind) && !strcmp(list.rows[2].name,"CP022026"));
  const char *bad[]={"{}","[]","{\"activeStorms\":[]}junk","{\"activeStorms\":[",
                     "{\"activeStorms\":[{\"id\":\"al012026\"}]}","{\"activeStorms\":null}"};
  for (const char *s:bad) {
    assert(!updateCyclones(list,s,start+60));
    assert(list.fault && list.count==3 && list.fetched==start && !strcmp(list.rows[0].name,"Example"));
  }
  assert(updateCyclones(list,"{\"activeStorms\": []}",start+120));
  assert(!list.fault && !list.count && list.fetched==start+120);
  puts("NHC active, empty, and malformed feeds passed");
}
static void fixture(const char *path,bool active) {
  static char json[96*1024];
  FILE *file=fopen(path,"rb");
  assert(file);
  const size_t bytes=fread(json,1,sizeof(json)-1,file);
  assert(feof(file));
  fclose(file);
  json[bytes]=0;
  Cyclones list{};
  assert(updateCyclones(list,json,start));
  assert((list.count>0)==active);
  printf("%s: %d systems\n",path,list.count);
}
#endif

int main(int argc,char **argv) {
  trendTests();
  cacheTests();
#if defined(BUOY_TEST_CJSON)
  cycloneTests();
  if (argc==3) { fixture(argv[1],true); fixture(argv[2],false); }
#else
  (void)argc;
  (void)argv;
#endif
  return 0;
}
