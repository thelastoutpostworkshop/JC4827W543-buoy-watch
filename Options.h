#pragma once
#include <stdint.h>
#include <string.h>

// Store station IDs, never their changing rank or position within the feed.
struct Options {
  uint8_t version=1, units=0, brightness=3, refresh=0, rotation=2, count=0, automatic=1;
  char saved[10][12]{};
  unsigned refreshMinutes() const {
    constexpr unsigned mins[]={5,10,15,30,60};
    return mins[refresh];
  }
  unsigned rotateSeconds() const {
    constexpr unsigned secs[]={10,15,30,60,120};
    return secs[rotation];
  }
  bool valid() const {
    if (version!=1 || units>1 || brightness>4 || refresh>4 || rotation>4 || automatic>1 || count>10)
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
