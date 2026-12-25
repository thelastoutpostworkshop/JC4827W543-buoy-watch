#pragma once
#include "BuoyData.h"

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
struct Stations : buoy::Directory { CameraList cameras{}; };

struct Feed {
  buoy::Snapshot data;
  const char *status;
  uint32_t fetched;
  bool fault;
};

bool startFeed();
bool readFeed(Feed &out, Stations &stations);
void setRefreshMinutes(unsigned minutes);
