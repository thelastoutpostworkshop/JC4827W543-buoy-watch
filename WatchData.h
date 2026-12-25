#pragma once
#include "Options.h"
#include "Stations.h"

namespace buoy {
inline float hourly(const Reading &r,int m) {
  if(m==Warm) m=Cold;
  if(m<0 || m>Cold) return NAN;
  return r.deltaMinutes[m] ? r.delta[m]*60.f/r.deltaMinutes[m] : NAN;
}
// Observed changes only. Each qualifying signal adds one point.
inline int signals(const Reading &r) {
  return (hourly(r,Pressure)<=-2)+(hourly(r,Waves)>=.5f)+(hourly(r,Wind)>=3);
}
struct Area {
  int top[Count][10],watch[10],total=0,watchCount=0;
  void build(const Directory &d,int region) {
    total=watchCount=0;
    for(auto &list:top) for(int &i:list) i=-1;
    for(int i=0;i<d.count;++i) {
      const auto &r=d.rows[i];
      if(!inRegion(r,region)) continue;
      ++total;
      if(region) for(int m=0;m<Count;++m) {
        int *list=top[m];
        for(int j=0;j<10;++j) {
          if(!detail::ranksBefore(r,list[j]>=0?&d.rows[list[j]]:nullptr,m)) continue;
          for(int k=9;k>j;--k) list[k]=list[k-1];
          list[j]=i;
          break;
        }
      }
      int score=signals(r);
      if(!score) continue;
      int j=0;
      while(j<watchCount && score<=signals(d.rows[watch[j]])) ++j;
      if(j>=10) continue;
      if(watchCount<10) ++watchCount;
      for(int k=watchCount-1;k>j;--k) watch[k]=watch[k-1];
      watch[j]=i;
    }
  }
};
struct Entry {
  char id[12];
  uint32_t time;
  float value;
  uint8_t metric,region;
  bool valid() const {
    return id[0] && !id[11] && metric<Count && region<regionCount && isfinite(value);
  }
  void assign(const Reading &r,int m,int area) {
    memcpy(id,r.id,sizeof id);
    time=metricTime(r,m);
    value=metricValue(r,m);
    metric=m;
    region=area;
  }
};
struct Logbook {
  Entry records[3]{},events[16]{};
  uint8_t count=0,active=0,region=0,levels[4]{};
  bool valid() const {
    if(count>16 || region>=regionCount || active>15) return false;
    for(auto &r:records) if(r.id[0] && !r.valid()) return false;
    for(int i=0;i<count;++i) if(!events[i].valid()) return false;
    return true;
  }
  // Personal extremes are global. An alert is latched once across the
  // selected region until its extreme returns inside the limit.
  bool observe(const Directory &d,const Area &area,const Options &o,uint32_t now) {
    bool changed=false;
    if(region!=o.region) {region=o.region;active=0;changed=true;}
    for(int m=0;m<4;++m) {
      if(m<3 && d.top[m][0]>=0) {
        const auto &r=d.rows[d.top[m][0]];
        auto &e=records[m];
        if(!e.id[0] || (m==Pressure ? r.pressure<e.value : metricValue(r,m)>e.value)) {
          e.assign(r,m,0);
          changed=true;
        }
      }
      uint8_t bit=1<<m;
      if(o.levels[m]!=levels[m]) {
        levels[m]=o.levels[m];
        active&=~bit;
        changed=true;
      }
      int metric=m==Cold?Warm:m;
      int i=(region?area.top:d.top)[metric][0];
      if(!levels[m] || i<0) continue;
      const auto &r=d.rows[i];
      if(!detail::fresh(now,metricTime(r,metric))) continue;
      bool hit=m==Pressure ? r.pressure<=o.threshold(m) : metricValue(r,metric)>=o.threshold(m);
      if(hit==bool(active&bit)) continue;
      changed=true;
      active^=bit;
      if(hit) {
        if(count<16) ++count;
        memmove(events+1,events,(count-1)*sizeof(Entry));
        events[0].assign(r,metric,region);
      }
    }
    return changed;
  }
};
} // namespace buoy
