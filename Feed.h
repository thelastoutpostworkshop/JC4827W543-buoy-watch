#pragma once
#include "BuoyData.h"
#include "Cyclones.h"

struct CameraList {
  char ids[160][12];
  int count;
  // Keep the last good directory if an update is incomplete or empty.
  bool update(const char *file) {
    if (!file || !strstr(file,"</kml>")) return false;
    int used=0;
    const char *p=file;
    while (used<160 && (p=strstr(p,"<Placemark>"))) {
      p+=11;
      const char *end=strstr(p,"</Placemark>");
      if (!end) break;
      const char *start=strstr(p,"<name>");
      p=end;
      if (!start || start>=end) continue;
      start+=6;
      const size_t n=strspn(start,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ");
      if (!n || n>=sizeof(ids[0]) || strncmp(start+n,"</name>",7)) continue;
      memcpy(ids[used],start,n);
      ids[used++][n]=0;
    }
    if (used) count=used;
    return used!=0;
  }
};
struct Stations : buoy::Directory {
  CameraList cameras{};
  buoy::Cyclones cyclones{};
};

struct Feed {
  buoy::Snapshot data;
  const char *status;
  uint32_t fetched;
  bool fault;
  bool cached;
};

bool startFeed();
bool readFeed(Feed &out, Stations &stations);
void setRefreshMinutes(unsigned minutes);
void setCacheFavorites(const char (*ids)[12],int count,const char *pinned=nullptr);

namespace buoy {
// The NVS blob contains only a small offline selection. Never feed these
// records back into History, where they could be mistaken for fresh samples.
struct ObservationCache {
  struct Row {
    char id[12], name[24];
    uint32_t timestamp, waveTimestamp;
    float lat, lon;
    int16_t values[12];
    uint8_t minutes[4];

    void encode(const Reading &r) {
      memcpy(id,r.id,sizeof(id));
      memcpy(name,r.name,sizeof(name)-1);
      name[sizeof(name)-1]=0;
      timestamp=r.timestamp;
      waveTimestamp=r.waveTimestamp;
      lat=r.lat; lon=r.lon;
      const float data[]={r.wave,r.period,r.wind,r.pressure,r.water,r.rise,
                          r.direction,r.gust,r.delta[0],r.delta[1],r.delta[2],r.delta[3]};
      for (int i=0;i<12;++i) {
        // Absolute pressure and wind direction need the wider range.
        float n=data[i]*((i==3 || i==6) ? 10.f : 100.f);
        values[i]=(n>=-32767 && n<=32767) ? int16_t(roundf(n)) : INT16_MIN;
      }
      for (int i=0;i<4;++i) minutes[i]=uint8_t(r.deltaMinutes[i]);
    }
    bool valid(uint32_t now) const {
      if (!id[0] || id[sizeof(id)-1] || name[sizeof(name)-1] ||
          strspn(id,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=strlen(id) ||
          !(lat>=-90 && lat<=90 && lon>=-180 && lon<=180) ||
          !detail::fresh(now,timestamp) ||
          (waveTimestamp && (!detail::fresh(now,waveTimestamp) || waveTimestamp>timestamp)))
        return false;
      return (values[0]!=INT16_MIN)==bool(waveTimestamp);
    }
    void decode(Reading &r) const {
      r={};
      strcpy(r.id,id);
      strcpy(r.name,name);
      r.timestamp=timestamp;
      r.waveTimestamp=waveTimestamp;
      r.lat=lat; r.lon=lon;
      float *data[]={&r.wave,&r.period,&r.wind,&r.pressure,&r.water,&r.rise,
                     &r.direction,&r.gust,&r.delta[0],&r.delta[1],&r.delta[2],&r.delta[3]};
      for (int i=0;i<12;++i)
        *data[i]=values[i]==INT16_MIN ? NAN : values[i]/((i==3 || i==6) ? 10.f : 100.f);
      for (int i=0;i<4;++i) r.deltaMinutes[i]=minutes[i];
    }
  };
  uint32_t version, fetched, count;
  static constexpr unsigned capacity=17; // pinned station, ten favorites, six winners
  Row rows[capacity];
  bool valid() const {
    if (version!=1 || !fetched || !count || count>capacity) return false;
    for (unsigned i=0;i<count;++i) {
      if (!rows[i].valid(fetched)) return false;
      for (unsigned j=0;j<i;++j) if (!strcmp(rows[i].id,rows[j].id)) return false;
    }
    return true;
  }
  void append(const Reading *r) {
    if (!r || count>=capacity) return;
    for (unsigned i=0;i<count;++i) if (!strcmp(r->id,rows[i].id)) return;
    rows[count++].encode(*r);
  }
  void capture(const Directory &d,uint32_t time,const char (*saved)[12],int favorites) {
    memset(this,0,sizeof(*this));
    version=1;
    fetched=time;
    for (int i=0;saved && i<favorites && i<11;++i) append(d.find(saved[i]));
    for (int rank=0;rank<10 && count<capacity;++rank)
      for (int m=0;m<Count;++m)
        if (d.top[m][rank]>=0) append(&d.rows[d.top[m][rank]]);
    for (int i=0;i<d.count && count<capacity;++i) append(&d.rows[i]);
  }
  bool restore(Directory &d,Snapshot &out) const {
    if (!valid()) return false;
    d.clear();
    memset(&out,0,sizeof(out));
    for (unsigned i=0;i<count;++i) {
      rows[i].decode(d.rows[d.count++]);
      if (rows[i].waveTimestamp) ++out.waveCount;
    }
    d.indexRows();
    out.reporting=d.count;
    for (int m=0;m<Count;++m) if (d.top[m][0]>=0) {
      out.best[m]=d.rows[d.top[m][0]];
      out.best[m].timestamp=metricTime(out.best[m],m);
    }
    return true;
  }
};
static_assert(sizeof(ObservationCache)<=1400,"Keep space for settings and personal records in NVS");
} // namespace buoy
