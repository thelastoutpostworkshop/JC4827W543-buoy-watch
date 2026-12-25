// Build with a C++11 compiler. To generate an optional browser fixture, run
// test_dashboard stations.xml latest.txt UNIX_SECONDS fixture.json
#include "../DashboardData.h"
#include <assert.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace {
constexpr size_t capacity=384U*1024U; // Dashboard.cpp response allocation
static char json[capacity];
static Stations stations;
static companion::Snapshot snapshot;
static buoy::Daily day;
static Feed feed{};

size_t encode() {
  companion::Json writer(json,sizeof(json));
  assert(writer.encode(snapshot));
  const size_t length=writer.p-json;
  assert(writer.ok && writer.left==capacity-length && strlen(json)==length);
  return length;
}

void empty() {
  snapshot.assign(stations,feed,Options{},nullptr);
  encode();
  assert(!strcmp(json,R"({"fetched":0,"cached":false,"fault":false,"units":0,"wind":0,"region":"Worldwide","since":0,"records":0,"daily":[null,null,null,null,null],"stations":[]})"));
}

void populated() {
  auto &first=stations.rows[0];
  first={};
  strcpy(first.id,"51001");
  strcpy(first.name,"Bay \"A\"\\West\n\t\x7f\x80");
  first.timestamp=1798192800;
  first.waveTimestamp=1798191000;
  first.wave=4.25f;
  first.wind=15;
  first.pressure=1002.5f;
  first.water=-.75f;
  first.rise=NAN;
  first.period=INFINITY;
  first.gust=-INFINITY;
  first.direction=355;
  first.lat=21.5f;
  first.lon=-157.25f;
  auto &second=stations.rows[1];
  second=first;
  strcpy(second.id,"45001");
  strcpy(second.name,"Great Lakes station");
  second.lat=45;
  second.lon=-84;
  stations.count=2;
  feed.fetched=1798193000;
  feed.cached=true;
  feed.fault=true;
  feed.status="PRIVATE_STATUS";
  Options o;
  o.units=1;
  o.windMode=2;
  o.region=2;
  o.homeSet=1;
  o.homeLat=36.875f;
  o.homeLon=-15.125f;
  strcpy(o.pinned,"PRIVPIN");
  assert(o.toggle("PRIVSAVED"));
  // Daily entries remain global while the directory is region-filtered.
  static buoy::Daily sample;
  sample.report.first=1798190000;
  sample.report.recordMask=2;
  sample.report.rows[1].assign(second,buoy::Wind,0);
  sample.report.rows[4].assign(first,buoy::Pressure,0);
  sample.report.rows[4].value=-2.5f;
  snapshot.assign(stations,feed,o,&sample);
  assert(snapshot.count==1 && !strcmp(snapshot.rows[0].id,"51001"));
  // Ensure the network snapshot is independent of subsequent UI writes.
  first.wind=88;
  sample.report.recordMask=0;
  encode();
  const std::string expected=R"({"fetched":1798193000,"cached":true,"fault":true,"units":1,"wind":2,"region":"Hawaii","since":1798190000,"records":2,"daily":[null,["45001",15.000,1798192800],null,null,["51001",-2.500,1798192800]],"stations":[["51001","Bay \"A\"\\West    ",1798192800,1798191000,4.250,15.000,1002.500,-0.750,null,null,null,355.000,21.500,-157.250]]})";
  assert(expected==json);
  for (const char *privateValue:{"PRIVPIN","PRIVSAVED","36.875","-15.125","PRIVATE_STATUS","Great Lakes station"})
    assert(!strstr(json,privateValue));

  // Exercise truncation in every field, including escaped characters. All
  // sizes short of the terminating NUL must fail without touching the guards.
  for (size_t n=0;n<=expected.size()+1;++n) {
    std::vector<char> bytes(n+2,'#');
    companion::Json writer(bytes.data()+1,n);
    const bool ok=writer.encode(snapshot);
    assert(ok==(n==expected.size()+1));
    assert(bytes.front()=='#' && bytes.back()=='#');
    if (ok) assert(expected==bytes.data()+1);
  }
  o.region=1;
  snapshot.assign(stations,feed,o,nullptr);
  encode();
  assert(snapshot.count==1 && strstr(json,"Great Lakes station") && !strstr(json,"51001"));
  assert(strstr(json,"\"daily\":[null,null,null,null,null]"));
  o.region=0;
  snapshot.assign(stations,feed,o,nullptr);
  assert(snapshot.count==2);
}

void fullDirectory() {
  stations.count=buoy::detail::capacity;
  for (int i=0;i<stations.count;++i) {
    auto &r=stations.rows[i];
    r=stations.rows[0];
    snprintf(r.id,sizeof r.id,"%011u",unsigned(i));
    memset(r.name,'"',sizeof r.name-1);
    r.name[sizeof r.name-1]=0;
    r.wave=40; r.wind=120; r.pressure=1100; r.water=45;
    r.rise=-120; r.period=60; r.gust=150; r.direction=360;
    r.lat=-90; r.lon=-180;
  }
  snapshot.assign(stations,feed,Options{},nullptr);
  assert(snapshot.count==int(buoy::detail::capacity));
  const size_t length=encode();
  assert(strstr(json,stations.rows[stations.count-1].id));
  printf("%d rows with fully escaped names: %zu of %zu bytes\n",snapshot.count,length,capacity);
  stations.clear();
  feed={};
  empty();
}

void fixture(const char *xml,const char *txt,uint32_t now,const char *output) {
  static buoy::Catalog catalog;
  static buoy::History history;
  char line[1024];
  FILE *f=fopen(xml,"rb");
  assert(f);
  while (fgets(line,sizeof(line),f)) catalog.addLine(line);
  fclose(f);
  f=fopen(txt,"rb");
  assert(f);
  while (fgets(line,sizeof(line),f)) history.addLine(line,catalog,now);
  fclose(f);
  feed.fetched=now;
  history.summarize(now,feed.data,&stations);
  assert(stations.count>0);
  day.observe(stations,feed,buoy::Logbook{},now);
  snapshot.assign(stations,feed,Options{},&day);
  const size_t length=encode();
  f=fopen(output,"wb");
  assert(f);
  assert(fwrite(json,1,length,f)==length);
  assert(fclose(f)==0);
  printf("%s: %d real stations, %zu bytes\n",output,snapshot.count,length);
}
} // namespace

int main(int argc,char **argv) {
  empty();
  populated();
  fullDirectory();
  if (argc==5) fixture(argv[1],argv[2],uint32_t(strtoul(argv[3],nullptr,10)),argv[4]);
  puts("Dashboard serialization, regional filtering, privacy and buffer limits passed");
  return 0;
}
