#pragma once
#include "Feed.h"
#include "Stations.h"
#include "Options.h"
#include "Extras.h"

namespace screen {
constexpr int width = 480, height = 272, seaTop = 139, seaBottom = 217;
constexpr int cardTop=38, cardPixels=width*(seaTop-cardTop);
constexpr int cancelLeft=284, cancelTop=208;
constexpr int gearLeft=432, settingsLeft=158, settingsRight=464, settingRowHeight=44;
inline int settingRow(int y) { return y>=seaBottom?4:(y-40)*4/(seaBottom-40); }
enum class Page { Home, Menu, Map, Top, Saved, Cams, Settings, Station, Scene, Trend, Photo };
enum class SettingsTab { General, Display, Time };

struct View {
  Feed feed{};
  Options options{};
  const Stations *stations = nullptr;
  const extras::Result *extra = nullptr;
  const char *wifi="Offline";
  bool online=false, savingError=false;
  SettingsTab settingsTab=SettingsTab::General;
  Page page=Page::Home, origin=Page::Home, parent=Page::Home;
  int metric=0, offset=0, graph=0, photoX=0;
  uint32_t utc=0;
  char id[12]{};
  buoy::Map map;
  const buoy::Reading *selected() const {
    return stations && id[0] ? stations->find(id) : nullptr;
  }
  const buoy::Reading *current() const {
    return page==Page::Home ? &feed.data.best[metric] : selected();
  }
  bool loaded() const {
    return extra && !strcmp(extra->id,id) && extra->camera==(page==Page::Photo);
  }
  int listSize() const {
    if (page==Page::Saved) return options.count;
    if (!stations) return 0;
    if (page==Page::Cams) return stations->cameras.count;
    int n=0;
    while(n<10 && stations->top[metric][n]>=0) ++n;
    return n;
  }
  const char *listId(int index) const {
    if (index<0 || index>=listSize()) return nullptr;
    if (page==Page::Saved) return options.saved[index];
    if (page==Page::Cams) return stations->cameras.ids[index];
    return stations->rows[stations->top[metric][index]].id;
  }
};
void begin(uint16_t *pixels);
void clockLabel(char *out,uint32_t utc,const Options &o);
void draw(const View &v);
void slide(const uint16_t *previous, int distance);
void animate(const View &v, float seconds);
void setupPage(const char *ap, const char *password, const char *hint);
} // namespace screen
