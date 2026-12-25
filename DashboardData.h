#pragma once
#include "Daily.h"
#include <stdio.h>
#include <stdarg.h>

namespace companion {
// A public subset of the feed. No saved IDs, location settings or network credentials.
struct Snapshot {
  uint32_t fetched;
  bool cached, fault;
  int count;
  uint8_t region,units,windMode;
  buoy::Daily::Summary daily;
  buoy::Reading rows[buoy::detail::capacity];

  void assign(const Stations &d,const Feed &feed,const Options &o,const buoy::Daily *day) {
    fetched=feed.fetched; cached=feed.cached; fault=feed.fault;
    region=o.region; units=o.units; windMode=o.windMode;
    daily=day?day->report:buoy::Daily::Summary{};
    count=0;
    for(int i=0;i<d.count;++i)
      if(buoy::inRegion(d.rows[i],region)) rows[count++]=d.rows[i];
  }
};

// Bounded JSON encoding. Inputs from the remote station catalogue are text.
struct Json {
  char *p;
  size_t left;
  bool ok=true;
  Json(char *out,size_t length):p(out),left(length){}
  void add(const char *fmt,...) {
    if(!ok) return;
    va_list args;
    va_start(args,fmt);
    int n=vsnprintf(p,left,fmt,args);
    va_end(args);
    if(n<0 || size_t(n)>=left) {ok=false;return;}
    p+=n;left-=n;
  }
  void string(const char *s) {
    add("\"");
    for(;*s && ok;++s) {
      unsigned char ch=*s;
      if(ch<32 || ch>=127) ch=' ';
      if(left<3) {ok=false;return;}
      if(ch=='"' || ch=='\\') {*p++='\\';--left;}
      *p++=ch;--left;
    }
    add("\"");
  }
  void number(float value) {
    if(isfinite(value)) add(",%.3f",value);
    else add(",null");
  }
  bool encode(const Snapshot &s) {
    add("{\"fetched\":%u,\"cached\":%s,\"fault\":%s,\"units\":%u,\"wind\":%u,\"region\":",
        unsigned(s.fetched),s.cached?"true":"false",s.fault?"true":"false",unsigned(s.units),unsigned(s.windMode));
    string(buoy::regions[s.region]);
    add(",\"since\":%u,\"records\":%u,\"daily\":[",unsigned(s.daily.first),s.daily.recordMask);
    for(int i=0;i<5;++i) {
      const auto &e=s.daily.rows[i];
      if(i) add(",");
      if(!*e.id) {add("null");continue;}
      add("[");string(e.id);number(e.value);add(",%u]",unsigned(e.time));
    }
    add("],\"stations\":[");
    for(int i=0;i<s.count && ok;++i) {
      const auto &r=s.rows[i];
      if(i) add(",");
      add("[");string(r.id);add(",");string(r.name);
      add(",%u,%u",unsigned(r.timestamp),unsigned(r.waveTimestamp));
      number(r.wave);number(r.wind);number(r.pressure);number(r.water);
      number(r.rise);number(r.period);number(r.gust);number(r.direction);
      number(r.lat);number(r.lon);add("]");
    }
    add("]}");
    return ok;
  }
};
} // namespace companion
