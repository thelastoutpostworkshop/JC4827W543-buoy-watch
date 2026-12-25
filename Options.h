#pragma once
#include "BuoyData.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Store station IDs, never their changing rank or position within the feed.
struct Options {
  uint8_t version=2, units=0, brightness=3, refresh=0, rotation=2, count=0, automatic=1;
  char saved[10][12]{};
  // The previous settings record ends here. Append new fields after the IDs.
  uint8_t windMode=0, startMetric=buoy::Waves, reducedMotion=0;

  bool restore(const uint8_t *bytes,size_t size) {
    static_assert(offsetof(Options,windMode)==127,"Unexpected v1 layout");
    if (!bytes) return false;
    const bool legacy=size==offsetof(Options,windMode) && bytes[0]==1;
    if (!legacy && (size!=sizeof(Options) || bytes[0]!=2)) return false;
    Options candidate;
    memcpy(&candidate,bytes,size);
    candidate.version=2;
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
    if (version!=2 || units>1 || brightness>4 || refresh>4 || rotation>4 || automatic>1 ||
        count>10 || windMode>2 || startMetric>=buoy::Count || reducedMotion>1)
      return false;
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
