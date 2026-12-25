// Host check with no Arduino or network dependency.
#include "../StationTools.h"
#include <cassert>

namespace {
struct View {
  enum class Page { Search, Nearby, Location, Compare, Compass };
  Page page=Page::Search;
  Options options{};
  StationTools tools{};
  char id[12]{};
  const Stations *stations=nullptr;
};
using Page=View::Page;
Stations stations;
View v;

int tap(int x,int y) { return toolsTap(v,x,y,0,0); }

void search() {
  assert(!tap(50,54)); // No reports yet.
  v.stations=&stations;
  tap(98,171);  // E
  tap(20,208);  // A
  tap(70,208);  // S
  tap(210,171); // T
  assert(!strcmp(v.tools.search.term,"EAST"));
  assert(tap(42,57)==2 && !strcmp(v.id,"40003"));
  tap(458,252);
  assert(!strcmp(v.tools.search.term,"EAS"));
  tap(438,16);
  assert(!v.tools.search.term[0]);
  tap(455,93);
  assert(tap(60,93)==2 && !strcmp(v.id,"40003"));
  v.page=Page::Compare;
  v.tools.beginCompare();
  tap(35,55);
  assert(!strcmp(v.tools.second,"40000") && !strcmp(v.id,"40003"));
  tap(430,22);
  assert(!v.tools.second[0]);
  tap(162,130); // 4
  for (int i=0;i<3;++i) tap(459,130); // 0
  tap(118,130); // 3
  tap(65,57);
  assert(!v.tools.second[0]);  // Cannot compare a station with itself.
  tap(458,252);
  tap(65,130); // 2
  tap(65,57);
  assert(!strcmp(v.tools.second,"40002"));
  assert(!v.tools.search.term[0] && v.tools.search.page==1);
}

void nearby() {
  assert(fabsf(StationTools::distanceKm(0,179,0,-179)-222.39f)<.1f);
  assert(fabsf(StationTools::distanceKm(0,0,0,180)-20015.f)<1.f);
  assert(StationTools::distanceKm(40,40,40,40)==0);
  char label[24];
  StationTools::distanceLabel(label,1.609344f,true);
  assert(!strcmp(label,"1.0 mi"));
  v.page=Page::Nearby;
  tap(240,180);
  assert(v.page==Page::Location && !v.options.homeSet);
  tap(280,70); // Latitude 1 N
  tap(70,140);
  tap(364,70); // Longitude 2 W
  assert(tap(119,245)==1 && v.options.homeSet && v.page==Page::Nearby);
  assert(v.options.homeLat==1.f && v.options.homeLon==-2.f);
  StationTools::NearList list(v.stations,v.options);
  assert(list.count==12);
  for (int i=1;i<12;++i) assert(list.rows[i-1].km<=list.rows[i].km);
  assert(tap(100,90)==2 && !strcmp(v.id,"40007"));
  tap(405,251);
  assert(v.tools.nearbyPage==1);
  tap(420,19); // Edit home
  tap(441,182);tap(441,182); // 99 invalid latitude
  assert(!tap(119,245) && v.page==Page::Location);
  tap(441,240);tap(200,80); // 9 S
  assert(tap(119,245)==1 && v.options.homeLat==-9.f);
  tap(420,19);tap(423,17);
  assert(v.tools.confirmClear && v.options.homeSet);
  assert(tap(430,18)==1 && !v.options.homeSet);
  assert(v.options.valid());
}
}

int main() {
  for(int i=0;i<15;++i) {
    auto &r=stations.rows[i];
    snprintf(r.id,sizeof r.id,"%05d",40000+i);
    strcpy(r.name,i==3?"Lower East Harbor":"Test");
    r.lat=1; r.lon=i-9;
  }
  stations.count=15;
  search();
  nearby();
  puts("Station tools checks passed");
}
