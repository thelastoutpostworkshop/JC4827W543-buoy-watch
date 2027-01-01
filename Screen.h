#pragma once
#include "Feed.h"
#include "Stations.h"
#include "Options.h"
#include "Extras.h"
#include "StationTools.h"
#include "WatchData.h"
#include "Globe.h"
#include "Daily.h"

namespace screen {
#if BUOYWATCH_RESISTIVE
constexpr const char *touchController="XPT2046", *touchStatus="Initialized";
#else
constexpr const char *touchController="GT911", *touchStatus="Connected";
#endif
constexpr int width = 480, height = 272, seaTop = 139, seaBottom = 217;
constexpr int cardTop=38, cardPixels=width*(seaTop-cardTop);
constexpr int cancelLeft=284, cancelTop=208;
constexpr int targetX[]={47,432,240,47,432},targetY[]={76,76,151,228,228};
constexpr int gearLeft=432, settingsLeft=158, settingsRight=464, settingRowHeight=44;
inline int settingRow(int y) { return y>=seaBottom?4:(y-40)*4/(seaBottom-40); }
enum class Page { Home, Menu, Map, Top, Saved, Cams, Settings, Station, Scene, Trend, Photo,
  Search,Nearby,Location,Compare,Compass,StormWatch,Cyclones,StormDetail,Alerts,Events,Records,
  MoreSettings,Device,Network,ColorTest,TouchTest,About,Intro,
  Cinema,Globe,Daily,Web,AlertSound };
enum class SettingsTab { General, Display, Time, Sound };
constexpr uint32_t introDuration=3800;

struct View {
  Feed feed{};
  Options options{};
  const Stations *stations = nullptr;
  const extras::Result *extra = nullptr;
  const char *wifi="Offline";
  const char *firmware="Preview";
  bool online=false, savingError=false;
  SettingsTab settingsTab=SettingsTab::General;
  Page page=Page::Home, origin=Page::Home, parent=Page::Home;
  int metric=0, offset=0, graph=0, photoX=0;
  uint32_t utc=0;
  char id[12]{};
  buoy::Map map;
  StationTools tools{};
  Page alertOrigin=Page::Menu,settingsOrigin=Page::Home;
  Page introOrigin=Page::Home,aboutOrigin=Page::Menu;
  uint32_t introStart=0;
  bool speakerReady=true,playing=false;
  void startIntro(uint32_t now) {
    introOrigin=page;
    introStart=now;
    page=Page::Intro;
  }
  bool finishIntro(uint32_t now) {
    if(page!=Page::Intro || now-introStart<introDuration) return false;
    page=introOrigin;
    return true;
  }
  buoy::Area area{};
  const buoy::Logbook *log=nullptr;
  const buoy::Daily *daily=nullptr;
  buoy::Globe globe{};
  bool overlays=true;
  Page soundOrigin=Page::Settings;
  int cue=0;
  char dashboardUrl[36]{};
  const uint8_t *qr=nullptr;
  int qrSize=0;
  bool webError=false;
  uint32_t animMs=0,heap=0,psram=0,touchErrors=0;
  int rssi=0,moreTab=0,mapMetric=0,favorite=0,slideIndex=0,color=0;
  int tx=-1,ty=-1,target=0,miss=0;
  bool menuMore=false,slideShow=false,touchReady=false,asleep=false;
  char stormId[12]{};
  const buoy::Cyclone *storm() const {
    if(stations) for(int i=0;i<stations->cyclones.count;++i)
      if(!strcmp(stormId,stations->cyclones.rows[i].id)) return stations->cyclones.rows+i;
    return nullptr;
  }
  StationTools::NearList stormStations(const buoy::Cyclone &c) const {
    Options o;
    o.homeSet=1; o.homeLat=c.lat; o.homeLon=c.lon;
    return StationTools::NearList(stations,o);
  }
  const int *rank(int m) const {
    return options.region?area.top[m]:stations->top[m];
  }
  const buoy::Reading *leader(int m) const {
    if(!options.region) return feed.data.best+m;
    return stations && rank(m)[0]>=0?stations->rows+rank(m)[0]:nullptr;
  }
  // The persistent latch prevents duplicate events during a gap. Only
  // display alerts backed by current readings for the configured region.
  unsigned activeAlerts() const {
    if(!online || feed.fault || feed.cached || !log || options.region!=log->region) return 0;
    unsigned mask=0;
    for(int m=0;m<4;++m) {
      if(!(log->active&(1<<m)) || !options.levels[m] || options.levels[m]!=log->levels[m]) continue;
      int metric=m==buoy::Cold?buoy::Warm:m;
      const auto *r=leader(metric);
      if(!r || !r->id[0] || !buoy::detail::fresh(utc,buoy::metricTime(*r,metric))) continue;
      if(m==buoy::Pressure?r->pressure<=options.threshold(m):buoy::metricValue(*r,metric)>=options.threshold(m))
        mask|=1<<m;
    }
    return mask;
  }
  bool favorites() const {return options.rotateSaved && options.count && !options.pinned[0];}
  void reindex() {
    if(!stations) return;
    area.build(*stations,options.region);
    if(favorite>=options.count) favorite=0;
    if(favorites()) for(int j=0;j<options.count;++j) {
      if(stations->find(options.saved[favorite])) break;
      favorite=(favorite+1)%options.count;
    }
  }
  void advance() {
    if(favorites() && stations) {
      for(int j=0;j<options.count;++j) {
        favorite=(favorite+1)%options.count;
        if(stations->find(options.saved[favorite])) break;
      }
      return;
    }
    for(int j=1;j<=buoy::Count;++j) {
      int next=(metric+j)%buoy::Count;
      auto r=options.pinned[0]?current():leader(next);
      if(r && r->id[0] && isfinite(buoy::metricValue(*r,next))) {metric=next;break;}
    }
  }
  const buoy::Reading *selected() const {
    return stations && id[0] ? stations->find(id) : nullptr;
  }
  const buoy::Reading *current() const {
    if(page!=Page::Home && page!=Page::Cinema) return selected();
    if(options.pinned[0]) return stations?stations->find(options.pinned):nullptr;
    if(favorites()) return stations?stations->find(options.saved[favorite%options.count]):nullptr;
    return leader(metric);
  }
  bool loaded() const {
    return extra && !strcmp(extra->id,id) && extra->camera==(page==Page::Photo);
  }
  int listSize() const {
    if (page==Page::Saved) return options.count;
    if (!stations) return 0;
    if (page==Page::Cams) return stations->cameras.count;
    int n=0;
    while(n<10 && rank(metric)[n]>=0) ++n;
    return n;
  }
  const char *listId(int index) const {
    if (index<0 || index>=listSize()) return nullptr;
    if (page==Page::Saved) return options.saved[index];
    if (page==Page::Cams) return stations->cameras.ids[index];
    return stations->rows[rank(metric)[index]].id;
  }
};
void begin(uint16_t *pixels);
void clockLabel(char *out,uint32_t utc,const Options &o);
bool dimmed(uint32_t utc,const Options &o);
int localHour(uint32_t utc,const Options &o);
void draw(const View &v);
void slide(const uint16_t *previous, int distance);
void animate(const View &v, float seconds);
void setupPage(const char *ap, const char *password, const char *hint);
} // namespace screen
