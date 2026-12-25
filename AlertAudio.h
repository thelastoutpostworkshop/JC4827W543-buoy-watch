#pragma once
#include "Feed.h"
#include "WatchData.h"

// Call after updating the logbook. A bitmask allows simultaneous threshold
// crossings to share one playback request, even when the event log is full.
struct AlertAudio {
  enum Cue { Waves=1, Wind=2, Pressure=4, Water=8, Hurricane=16 };

  static bool quiet(const Options &o,int hour) {
    if (hour<0 || hour>23) return true;
    if (o.quietStart==24) return false;
    return o.quietStart<o.quietEnd ? hour>=o.quietStart && hour<o.quietEnd
                                   : hour>=o.quietStart || hour<o.quietEnd;
  }

  // Set a silent baseline immediately after the user changes limits or
  // region. A real crossing in the very next download must still sound.
  void sync(const buoy::Logbook &log) {
    region=log.region;
    memcpy(levels,log.levels,sizeof(levels));
    active=log.active;
  }

  uint8_t update(const Feed &feed,const Stations &stations,const buoy::Area &area,
                 const buoy::Logbook &log,const Options &o,uint32_t now,int hour) {
    if (now<1704067200UL) return 0;
    uint8_t cues=0;
    // Camera updates and summary refreshes can republish the same observations.
    // Compare only distinct, successful downloads. Prime both feeds silently.
    if (!feed.cached && !feed.fault && feed.fetched>lastFeed &&
        buoy::detail::fresh(now,feed.fetched)) {
      if (lastFeed && region==o.region && log.region==o.region) {
        for (int m=0;m<4;++m) {
          const int bit=1<<m;
          if (!(log.active&bit) || (active&bit) || !o.levels[m] ||
              o.levels[m]!=levels[m] || o.levels[m]!=log.levels[m]) continue;
          const int metric=m==buoy::Cold?buoy::Warm:m;
          const int i=(o.region?area.top:stations.top)[metric][0];
          if (i<0 || i>=stations.count) continue;
          const auto &r=stations.rows[i];
          if (!buoy::detail::fresh(now,buoy::metricTime(r,metric))) continue;
          float value=buoy::metricValue(r,metric);
          if (m==buoy::Pressure ? value<=o.threshold(m) : value>=o.threshold(m)) cues|=bit;
        }
      }
      lastFeed=feed.fetched;
      sync(log);
    }
    // NHC has an independent refresh schedule. Keep storm IDs across brief
    // disappearances, downgrades and later advisories for the same system.
    const auto &nhc=stations.cyclones;
    if (!nhc.fault && nhc.fetched>lastNHC && buoy::detail::fresh(now,nhc.fetched)) {
      for (int i=0;i<nhc.count;++i) {
        const auto &r=nhc.rows[i];
        if (!r.id[0] || strncmp(r.category,"Hurricane",9) || !r.timestamp ||
            r.timestamp>now || now-r.timestamp>8*3600U) continue;
        bool seen=false;
        for (const auto &id : storms) if (!strcmp(id,r.id)) { seen=true; break; }
        if (seen) continue;
        memcpy(storms[next],r.id,sizeof(r.id));
        next=(next+1)%16;
        if (lastNHC) cues|=Hurricane;
      }
      lastNHC=nhc.fetched;
    }
    // Consume muted events too, so daylight or unmuting never replays them.
    return o.audible && o.volume && !quiet(o,hour) ? cues : 0;
  }

private:
  uint32_t lastFeed=0,lastNHC=0;
  uint8_t levels[4]{},active=0,region=0,next=0;
  char storms[16][12]{};
};
