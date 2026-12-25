#pragma once
#include "Feed.h"
#include "Options.h"
#include <stdio.h>

// The directory is refreshed on the main thread. Keep IDs, not pointers to
// its rows, between frames. Each search only retains the two visible hits.
struct StationTools {
  struct Query {
    char term[23]{};
    int page=0;
  };
  Query search{}, picker{};
  char second[12]{};
  int nearbyPage=0;

  static float distanceKm(float latA,float lonA,float latB,float lonB) {
    constexpr float rad=0.01745329252f;
    const float a=sinf((latB-latA)*rad*.5f), b=sinf((lonB-lonA)*rad*.5f);
    const float h=a*a+cosf(latA*rad)*cosf(latB*rad)*b*b;
    return 12742.f*asinf(sqrtf(fminf(1.f,fmaxf(0.f,h))));
  }
  static void distanceLabel(char *out,float km,bool imperial) {
    float d=imperial ? km*.62137119f : km;
    snprintf(out,24,d<10?"%.1f %s":"%.0f %s",d,imperial?"mi":"km");
  }
  struct NearList {
    struct Entry { int index; float km; };
    Entry rows[12]{};
    int count=0;
    NearList(const Stations *stations,const Options &o) {
      if (!stations || !o.homeSet) return;
      for (int i=0;i<stations->count;++i) {
        const auto &r=stations->rows[i];
        const float d=distanceKm(o.homeLat,o.homeLon,r.lat,r.lon);
        int j=count;
        while (j>0 && d<rows[j-1].km) {
          if (j<12) rows[j]=rows[j-1];
          --j;
        }
        if (j<12) {
          rows[j]={i,d};
          if (count<12) ++count;
        }
      }
    }
    int page(int requested) const {return requested*4<count ? requested:0;}
  };

  void beginCompare() {
    second[0]=0;
    picker=Query{};
  }
  static bool matches(const buoy::Reading &r,const char *term) {
    if (!*term || strstr(r.id,term)) return true;
    char name[sizeof r.name];
    strcpy(name,r.name);
    buoy::detail::normalize(name);
    return strstr(name,term)!=nullptr;
  }
  struct Results {
    const buoy::Reading *rows[2]{};
    int count=0, page=0;
    Results(const Stations *stations,const Query &q,const char *exclude) {
      if (!stations) return;
      // Preserve the first page if a changing station list loses the
      // requested page. IDs are already sorted by the directory.
      const buoy::Reading *first[2]{};
      for (int i=0;i<stations->count;++i) {
        const auto &r=stations->rows[i];
        if ((exclude && !strcmp(r.id,exclude)) || !matches(r,q.term)) continue;
        if (count<2) first[count]=&r;
        if (count/2==q.page) rows[count%2]=&r;
        ++count;
      }
      if (rows[0]) page=q.page;
      else {rows[0]=first[0]; rows[1]=first[1];}
    }
  };
  static char key(int row,int col) {
    const char *layout[]={"1234567890","QWERTYUIOP","ASDFGHJKL-","ZXCVBNM <<"};
    return layout[row][col];
  }
  static void type(Query &q,char c) {
    size_t n=strlen(q.term);
    if (c=='<') {
      if (n) q.term[n-1]=0;
    } else if (n+1<sizeof(q.term) && !(c==' ' && (!n || q.term[n-1]==' '))) {
      q.term[n]=c;
      q.term[n+1]=0;
    }
    q.page=0;
  }

  // Home coordinates are magnitudes in decimal degrees. Hemisphere buttons
  // supply the sign independently, so zero is a valid value in either field.
  char coord[2][10]{};
  bool negative[2]{false,true};
  int field=0;
  bool replace=false, confirmClear=false;
  void editHome(const Options &o) {
    field=0; replace=true; confirmClear=false;
    for (int i=0;i<2;++i) {
      float value=i?o.homeLon:o.homeLat;
      negative[i]=o.homeSet ? value<0 : i==1;
      coord[i][0]=0;
      if (o.homeSet) snprintf(coord[i],sizeof(coord[i]),"%.4f",fabsf(value));
    }
  }
  bool validCoord(int i) const {
    return coord[i][0] && strtof(coord[i],nullptr)<=(i?180.f:90.f);
  }
  float signedCoord(int i) const {
    return strtof(coord[i],nullptr)*(negative[i]?-1.f:1.f);
  }
  void digit(char c) {
    char *s=coord[field];
    if (replace && c!='<') s[0]=0;
    replace=false;
    size_t len=strlen(s);
    if (c=='<') { if (len) s[len-1]=0; return; }
    const char *dot=strchr(s,'.');
    if (c=='.') {
      if (dot) return;
      if (!len) s[len++]='0';
    } else if (dot ? strlen(dot)>4 : len>=3) return;
    s[len]=c; s[len+1]=0;
  }
};

// Return 0 to repaint, 1 to persist options, 2 to open the selected station,
// or 3 to go back. The caller handles the left header button.
template<class V>
inline int toolsTap(V &v,int x,int y,int dx,int dy) {
  using P=decltype(v.page);
  if (x<0 || x>=480 || y<0 || y>=272) return 0;
  auto &t=v.tools;
  auto &o=v.options;
  if (v.page==P::Location) {
    if (y<40 && x>=370 && o.homeSet) {
      if (!t.confirmClear) { t.confirmClear=true; return 0; }
      o.homeSet=0; o.homeLat=o.homeLon=0;
      v.page=P::Nearby; t.nearbyPage=0;
      return 1;
    }
    t.confirmClear=false;
    if (y<40) return 0;
    if (x>=246) t.digit("123456789.0<"[(y-40)/58*3+(x-246)/78]);
    else if (y<172) {
      t.field=(y-40)/66;
      if (x>=171) t.negative[t.field]=!t.negative[t.field];
      else t.replace=true;
    } else if (y>=219 && t.validCoord(0) && t.validCoord(1)) {
      o.homeLat=t.signedCoord(0); o.homeLon=t.signedCoord(1); o.homeSet=1;
      v.page=P::Nearby; t.nearbyPage=0;
      return 1;
    }
    return 0;
  }
  if (v.page==P::Nearby) {
    if ((y<40 && x>=370) || (!o.homeSet && y>=40)) {
      t.editHome(o);
      v.page=P::Location;
      return 0;
    }
    if (y<40 || !v.stations) return 0;
    StationTools::NearList list(v.stations,o);
    t.nearbyPage=list.page(t.nearbyPage);
    if (y>=230 || abs(dy)>30 || abs(dx)>44) {
      int next=t.nearbyPage+(abs(dy)>30?(dy<0?1:-1):abs(dx)>44?(dx<0?1:-1):x<240?-1:1);
      if (next>=0 && next*4<list.count) t.nearbyPage=next;
    } else if (y>=70) {
      int index=t.nearbyPage*4+(y-70)/40;
      if (index<list.count) {
        strcpy(v.id,v.stations->rows[list.rows[index].index].id);
        return 2;
      }
    }
    return 0;
  }
  if (v.page!=P::Search && v.page!=P::Compare) return 0;
  bool compare=v.page==P::Compare;
  if (compare && t.second[0]) {
    if (y<40 && x>=370) t.beginCompare();
    return 0;
  }
  auto &q=compare?t.picker:t.search;
  if (y<40) {
    if (x>=370) q=StationTools::Query{};
  } else if (y>=112) {
    StationTools::type(q,StationTools::key((y-112)/40,x/48));
  } else {
    StationTools::Results list(v.stations,q,compare?v.id:nullptr);
    int row=(y-40)/36;
    if (x>=408 || abs(dy)>22 || abs(dx)>44) {
      int next=list.page+(abs(dy)>22?(dy<0?1:-1):abs(dx)>44?(dx<0?1:-1):row?1:-1);
      if (next>=0 && next*2<list.count) q.page=next;
    } else if (list.rows[row]) {
      strcpy(compare?t.second:v.id,list.rows[row]->id);
      return compare?0:2;
    }
  }
  return 0;
}
