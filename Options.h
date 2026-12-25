#pragma once
#include "BuoyData.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// These indices are persisted. Append new presets without reordering them.
struct ClockZone {
  const char *name, *standard, *daylight;
  int minutes;
};
constexpr ClockZone clockZones[]={
  {"Eastern",      "EST","EDT",-300},
  {"Central",      "CST","CDT",-360},
  {"Mountain",     "MST","MDT",-420},
  {"Pacific",      "PST","PDT",-480},
  {"Alaska",       "AKST","AKDT",-540},
  {"Hawaii",       "HST",nullptr,-600},
  {"Arizona",      "MST",nullptr,-420},
  {"Saskatchewan", "CST",nullptr,-360},
  {"Newfoundland", "NST","NDT",-210},
  {"Atlantic",     "AST","ADT",-240}
};
constexpr int zoneCount=sizeof(clockZones)/sizeof(clockZones[0]);

// Store station IDs, never their changing rank or position within the feed.
struct Options {
  uint8_t version=7, units=0, brightness=3, refresh=0, rotation=2, count=0, automatic=1;
  char saved[10][12]{};
  // Older records end before windMode (v1), useUTC (v2) or hour12 (v3).
  uint8_t windMode=0, startMetric=buoy::Waves, reducedMotion=0;
  uint8_t useUTC=0, zone=0;
  uint8_t hour12=0;
  uint8_t region=0, rotateSaved=0, theme=0, dimStart=24, dimEnd=7, sleep=0, homeSet=0;
  char pinned[12]{};
  uint8_t levels[4]{};
  float homeLat=0,homeLon=0;
  uint8_t volume=3, intro=1, reserved[2]{};
  uint8_t audible=0, quietStart=22, quietEnd=7, web=1;

  unsigned sleepSeconds() const {
    constexpr unsigned delays[]={0,30,60,300,600,1800};
    return delays[sleep];
  }
  // Stored as steps in the original units so switching units never moves a limit.
  float threshold(int m) const {
    constexpr float start[]={0,0,1055,-3}, step[]={.5f,1,-5,1};
    return start[m]+step[m]*levels[m];
  }
  static int maxLevel(int m) {
    constexpr int maxes[]={40,60,31,43};
    return maxes[m];
  }

  bool restore(const uint8_t *bytes,size_t size) {
    static_assert(offsetof(Options,windMode)==127,"Unexpected v1 layout");
    static_assert(offsetof(Options,useUTC)==130,"Unexpected v2 layout");
    static_assert(offsetof(Options,hour12)==132,"Unexpected v3 layout");
    static_assert(offsetof(Options,region)==133,"Unexpected v4 layout");
    static_assert(offsetof(Options,volume)==164,"Unexpected v5 layout");
    static_assert(offsetof(Options,audible)==168,"Unexpected v6 layout");
    if (!bytes || !size) return false;
    if (!(bytes[0]==1 && size==offsetof(Options,windMode)) &&
        !(bytes[0]==2 && size==offsetof(Options,useUTC)) &&
        !(bytes[0]==3 && size==offsetof(Options,hour12)) &&
        !(bytes[0]==4 && size==offsetof(Options,region)) &&
        !(bytes[0]==5 && size==offsetof(Options,volume)) &&
        !(bytes[0]==6 && size==offsetof(Options,audible)) &&
        !(bytes[0]==7 && size==sizeof(Options))) return false;
    Options candidate;
    memcpy(&candidate,bytes,size);
    candidate.version=7;
    if (!candidate.valid()) return false;
    *this=candidate;
    return true;
  }

  // Keep raw observations in NOAA units. Apply preferences only for display.
  float displayValue(float value,int metric) const {
    if (metric==buoy::Wind) {
      if (windMode==1) return value*3.6f;
      if (windMode==2) return value*(3600.f/1852.f);
      return units ? value*2.236936f : value;
    }
    if (!units) return value;
    switch (metric) {
      case buoy::Waves: case buoy::Rising: return value*3.28084f;
      case buoy::Pressure: return value*.029529983f;
      case buoy::Cold: case buoy::Warm: return value*1.8f+32;
      default: return value;
    }
  }
  const char *unit(int metric) const {
    constexpr const char *si[]={"m","m/s","hPa","C","C","m/h"};
    constexpr const char *us[]={"ft","mph","inHg","F","F","ft/h"};
    if (metric==buoy::Wind && windMode) return windMode==1?"km/h":"kn";
    return units?us[metric]:si[metric];
  }
  unsigned refreshMinutes() const {
    constexpr unsigned mins[]={5,10,15,30,60};
    return mins[refresh];
  }
  unsigned rotateSeconds() const {
    constexpr unsigned secs[]={10,15,30,60,120};
    return secs[rotation];
  }
  bool valid() const {
    if (version!=7 || audible>1 || quietStart>24 || quietEnd>23 || web>1 ||
        volume>10 || intro>1 || units>1 || brightness>4 || refresh>4 || rotation>4 || automatic>1 ||
        count>10 || windMode>2 || startMetric>=buoy::Count || reducedMotion>1 ||
        useUTC>1 || zone>=zoneCount || hour12>1 || region>=8 || rotateSaved>1 ||
        theme>3 || dimStart>24 || dimEnd>23 || sleep>5 || homeSet>1 ||
        !(fabsf(homeLat)<=90 && fabsf(homeLon)<=180) || pinned[11] ||
        strspn(pinned,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=strlen(pinned))
      return false;
    for (int m=0;m<4;++m) if (levels[m]>maxLevel(m)) return false;
    for (int i=0;i<count;++i)
      if (!saved[i][0] || saved[i][11] || strspn(saved[i],"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=strlen(saved[i]))
        return false;
    return true;
  }
  int slot(const char *id) const {
    for(int i=0;i<count;++i) if(!strcmp(id,saved[i])) return i;
    return -1;
  }
  bool toggle(const char *id) {
    int i=slot(id);
    if (i>=0) {
      if (i+1<count) memmove(saved[i],saved[i+1],(count-i-1)*sizeof(saved[0]));
      memset(saved[--count],0,sizeof(saved[0]));
    } else {
      if(count==10 || !id[0] || strlen(id)>=sizeof(saved[0])) return false;
      strcpy(saved[count++],id);
    }
    return true;
  }
};
