#pragma once
#include "Feed.h"
#include "WatchData.h"

namespace buoy {
// Main-loop owned. Construct once in PSRAM. NOAA reports have minute resolution.
// Keep the best station for each observation minute rather than just the leader
// at download time. A newer runner-up can then outlast an older leader.
struct Daily {
  struct Summary {
    uint32_t first, last; // refreshes with new observations, not polling attempts
    int updates;
    unsigned recordMask;  // wave, wind and pressure personal records surpassed
    Entry rows[5];        // m, m/s, hPa, m/h rise, hPa/h fall (negative)
  } report{};

  const char *stationAt(int y) const {
    if (y<70 || y>=270) return nullptr;
    const char *id=report.rows[(y-70)/40].id;
    return *id?id:nullptr;
  }

  // Call before Logbook::observe, so a new high/low can be compared against
  // the existing personal record. The very first value establishes a baseline.
  void observe(const Directory &d,const Feed &feed,const Logbook &log,uint32_t now) {
    if (!now) return;
    bool changed=false;
    if (!feed.cached && !feed.fault && feed.fetched>lastFetch && feed.fetched<=now &&
        detail::fresh(now,feed.fetched) && d.count) {
      lastFetch=feed.fetched;
      for (int i=0;i<d.count;++i) {
        const auto &r=d.rows[i];
        if (!r.id[0] || !detail::fresh(now,r.timestamp)) continue;
        unsigned key=stationKey(r.id,now);
        if (!key) continue;
        auto &seen=stations[key-1];
        if (r.timestamp>seen.time && (isfinite(r.wind) || isfinite(r.pressure))) {
          seen.time=r.timestamp;
          add(key,Wind,r.timestamp,r.wind);
          add(key,Pressure,r.timestamp,r.pressure);
          const float rate=hourly(r,Pressure);
          if (isfinite(r.pressure) && rate<0) add(key,4,r.timestamp,rate);
          changed=true;
        }
        if (detail::fresh(now,r.waveTimestamp) && r.waveTimestamp>seen.wave && isfinite(r.wave)) {
          seen.wave=r.waveTimestamp;
          add(key,Waves,r.waveTimestamp,r.wave);
          if (r.rise>0) add(key,3,r.waveTimestamp,r.rise);
          changed=true;
        }
      }
      if (changed) {
        for (int m=0;m<3;++m) {
          int winner=d.top[m][0];
          const Entry &prior=log.records[m];
          if (winner<0 || !prior.id[0]) continue;
          const auto &r=d.rows[winner];
          const uint32_t time=metricTime(r,m);
          auto &slot=minutes[index(time)];
          if (slot.time==time && slot.key[m] && better(m,slot.value[m],prior.value))
            slot.records|=1U<<m;
        }
        // Reconnects can trigger two downloads in one minute. Count that as
        // one update minute, using the actual time of the latest download.
        refreshed[index(feed.fetched)]=feed.fetched;
      }
    }
    if (changed || summarizedMinute!=now/60) summarize(now);
  }

private:
  static constexpr unsigned day=86400, size=1440, stationLimit=2048;
  struct Station { char id[12]; uint32_t time,wave; };
  struct Minute {
    uint32_t time;
    float value[5];
    uint16_t key[5]; // one-based indices into stations, zero means no sample
    uint8_t records;
  };
  Station stations[stationLimit]{};
  Minute minutes[size]{};
  uint32_t refreshed[size]{};
  uint32_t lastFetch=0,summarizedMinute=0;
  static unsigned index(uint32_t time) { return time/60%size; }
  static bool recent(uint32_t now,uint32_t at) { return at && at<=now && now-at<day; }
  static bool better(int row,float a,float b) {
    return row==Pressure || row==4 ? a<b : a>b;
  }
  unsigned stationKey(const char *id,uint32_t now) {
    unsigned i=detail::hashId(id),freeKey=0;
    for (unsigned n=0;n<stationLimit;++n) {
      const auto &s=stations[i];
      if (!s.id[0]) { if (!freeKey) freeKey=i+1; break; }
      if (!strcmp(s.id,id)) return i+1;
      if (!freeKey && !recent(now,s.time) && !recent(now,s.wave)) freeKey=i+1;
      i=(i+1)%stationLimit;
    }
    if (freeKey) {
      auto &s=stations[freeKey-1];
      s.time=s.wave=0;
      memcpy(s.id,id,sizeof(s.id));
    }
    return freeKey;
  }
  void add(unsigned key,int row,uint32_t time,float value) {
    if (!isfinite(value)) return;
    auto &slot=minutes[index(time)];
    if (slot.time!=time) {
      slot=Minute{};
      slot.time=time;
    }
    if (!slot.key[row] || better(row,value,slot.value[row])) {
      slot.key[row]=uint16_t(key);
      slot.value[row]=value;
      slot.records&=~(1U<<row);
    }
  }
  void summarize(uint32_t now) {
    report=Summary{};
    summarizedMinute=now/60;
    for (unsigned i=0;i<size;++i) {
      const uint32_t at=refreshed[i];
      if (recent(now,at)) {
        ++report.updates;
        if (!report.first || at<report.first) report.first=at;
        if (at>report.last) report.last=at;
      }
      const Minute &s=minutes[i];
      if (!recent(now,s.time)) continue;
      for (int m=0;m<5;++m) {
        if (!s.key[m]) continue;
        Entry &e=report.rows[m];
        const unsigned bit=1U<<m;
        if (e.time && !better(m,s.value[m],e.value)) {
          if (e.value!=s.value[m]) continue;
          // On ties, keep the exact station and time that broke the record.
          if ((report.recordMask&bit) || (!(s.records&bit) && e.time>=s.time)) continue;
        }
        memcpy(e.id,stations[s.key[m]-1].id,sizeof(e.id));
        e.time=s.time;
        e.value=s.value[m];
        e.metric=m==3?Rising:m==4?Pressure:m;
        report.recordMask=(report.recordMask&~bit)|(s.records&bit);
      }
    }
  }
};
static_assert(sizeof(Daily)<128U*1024U,"Keep daily observations within the PSRAM budget");
} // namespace buoy
