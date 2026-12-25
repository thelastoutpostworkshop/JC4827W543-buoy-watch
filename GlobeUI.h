#pragma once
// Included by Screen.cpp after the font, geometry and Natural Earth data.
namespace globeArt {
constexpr int R=Globe::radius;
constexpr int X=Globe::cx, Y=Globe::cy;

// Each scan line is one parallel. A small shared lookup table maps its
// normalized x coordinate to longitude and depth on the sphere. No trig
// or searches through the coastline database in the inner pixel loop.
struct Projection {
  struct Row {
    int scale;
    uint16_t latitude;
    uint8_t half;
  };
  Row rows[2*R+1];
  uint16_t angle[513];
  uint8_t depth[513];
  Projection() {
    constexpr float units=4096.f/6.28318531f;
    for (int i=0;i<=512;++i) {
      float u=i/512.f;
      angle[i]=uint16_t(asinf(u)*units+.5f);
      depth[i]=uint8_t(sqrtf(1-u*u)*255+.5f);
    }
    for (int y=-R;y<=R;++y) {
      Row &row=rows[y+R];
      float half=sqrtf(float(R*R-y*y));
      row.scale=half>0 ? int(131072.f/half+.5f) : 0;
      row.half=uint8_t(half);
      row.latitude=std::min(2047,int(1024+asinf(float(y)/R)*units));
    }
  }
};

void earth(float lon) {
  static const Projection projection;
  // Directional lighting from the upper left. Retain a blue-green outline
  // on the shadow side to keep nearby markers readable.
  Color water[31],land[31],grid[31];
  for (int i=0;i<=30;++i) {
    water[i]=i<=15 ? blend(rgb(0x071936),rgb(0x12477c),i)
                   : blend(rgb(0x12477c),rgb(0x2989ac),i-15);
    land[i]=i<=15 ? blend(rgb(0x153a45),rgb(0x388c84),i)
                  : blend(rgb(0x388c84),rgb(0x9dd7ad),i-15);
    grid[i]=blend(water[i],rgb(0xbadcf9),2);
  }
  const int middle=int((lon+180.f)*(4096.f/360.f)+.5f);
  for (int dy=-R;dy<=R;++dy) {
    const auto &row=projection.rows[R+dy];
    int half=row.half;
    const auto *first=edges+offsets[row.latitude];
    const auto *last=edges+offsets[row.latitude+1];
    const auto *cursor=first;
    int previous=-1;
    bool parallel=dy>-R && (row.latitude>>8)!=(projection.rows[R+dy-1].latitude>>8);
    Color *out=frame+(Y+dy)*width+X-half;
    for (int dx=-half;dx<=half;++dx) {
      int fraction=(abs(dx)*row.scale+128)>>8;
      int angle=projection.angle[fraction];
      int u=(middle+(dx<0?-angle:angle))&4095;
      if (u<previous) cursor=first; // crossed the antimeridian
      while (cursor!=last && *cursor<=u) ++cursor;
      int z=(projection.depth[fraction]*half)>>8;
      int level=std::min(30,std::max(0,8+(73*z-45*dx-50*dy)/400));
      bool meridian=previous>=0 && (u>>9)!=(previous>>9);
      Color c=((cursor-first)&1) ? land[level] : (meridian || parallel ? grid[level] : water[level]);
      if (z<20) c=blend(c,rgb(0x89dffc),(20-z)/2);
      *out++=c;
      previous=u;
    }
  }
}

void stars() {
  for(int i=0;i<77;++i) {
    unsigned seed=unsigned(i+951)*2654435761U;
    int x=4+int((seed>>11)%228), y=45+int((seed>>21)%197);
    Color tint=blend(navy,muted,3+i%11);
    if(i%13==0) {rect(x-1,y,3,1,tint);rect(x,y-1,1,3,tint);}
    else pixel(x,y,tint);
  }
  // Draw only the outer atmosphere. The planet fills the interior.
  for(int y=-R-6;y<=R+6;++y) {
    int inside=abs(y)>R ? 0 : int(sqrtf(float(R*R-y*y)));
    int outside=int(sqrtf(float((R+6)*(R+6)-y*y)));
    for(int x=inside;x<=outside;++x) {
      int k=std::max(0,10-(x*x+y*y-R*R)/113);
      Color c=blend(navy,rgb(0x358ac3),k);
      pixel(X-x,Y+y,c);
      pixel(X+x,Y+y,c);
    }
  }
}

void markers(const View &v) {
  if (!v.stations) return;
  const uint32_t clock=v.options.reducedMotion ? 0 : v.globe.elapsed;
  for (int i=0;i<v.stations->count;++i) {
    const auto &r=v.stations->rows[i];
    int x,y;
    if (!inRegion(r,v.options.region) || !v.globe.project(r,x,y)) continue;
    bool signal=clock && (clock/140+i*7)%14<2;
    Color c=v.feed.cached ? rgb(0xcdd9e8) : signal ? rgb(0xffffff) : rgb(0x58ffe1);
    pixel(x-1,y,rgb(0x06334a)); pixel(x,y-1,rgb(0x06334a));
    rect(x,y,2,2,c);
  }
}

void leaders(const View &v) {
  static const char *const label[]={"High waves","High wind","Low pressure",
                                    "Cold water","Warm water","Wave rise"};
  rect(Globe::split,40,1,232,blue);
  for(int m=0;m<Count;++m) {
    int y=Globe::rowTop(m);
    const auto *r=v.leader(m);
    bool available=r && r->id[0] && isfinite(metricValue(*r,m));
    if(m) rect(251,y,217,1,blue);
    disc(253,y+14,3,available ? accent[m] : muted);
    text(263,y+17,small,label[m],available ? accent[m] : muted);
    text(263,y+33,small,available ? r->id : "No data",muted);
    if(!available) continue;
    char value[24];
    valueStr(value,metricValue(*r,m),m,v.options);
    auto face=measure(body,value)<=99 ? body : small;
    text(457-measure(face,value),y+25,face,value,ink);
    line(465,y+15,469,y+19,muted);
    line(469,y+19,465,y+23,muted);
    int x,py;
    if (!v.globe.project(*r,x,py)) continue;
    unsigned wave=v.options.reducedMotion ? 0 : (v.globe.elapsed/160+m*3)%10;
    int size=wave<5 ? 5+wave : 15-wave;
    // Keep the center visible when two or more categories share a buoy.
    if (size>5) {
      for(int j=-size;j<=size;++j) {
        int d=int(sqrtf(float(size*size-j*j))+.5f);
        pixel(x+d,py+j,accent[m]);pixel(x-d,py+j,accent[m]);
        pixel(x+j,py+d,accent[m]);pixel(x+j,py-d,accent[m]);
      }
    }
    disc(x,py,5,rgb(0x04162a));
    disc(x,py,4,accent[m]);
    disc(x,py,2,rgb(0x112b41));
  }
}
} // namespace globeArt

void globeScreen(const View &v) {
  char titleText[48];
  int count=v.options.region ? v.area.total : v.stations ? v.stations->count : 0;
  const char *name=v.feed.cached ? "Cached" : v.options.region ? regions[v.options.region] : "Globe";
  snprintf(titleText,sizeof(titleText),"%s   /   %d %s",name,count,count==1?"buoy":"buoys");
  header(titleText,v.options.reducedMotion?"Reset":v.globe.paused?"Spin >":"Pause");
  globeArt::stars();
  globeArt::earth(v.globe.lon);
  globeArt::markers(v);
  globeArt::leaders(v);
  center(Globe::cx,263,small,count ? "Drag to spin   /   Tap a buoy" : "Drag to spin",muted);
}
