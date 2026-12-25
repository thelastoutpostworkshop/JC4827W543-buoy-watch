#include "Screen.h"
#include "Ocean.h"
#include "MakerQR.h"
#include "Portrait.h"
#include <stdio.h>
#include <time.h>
#include <algorithm>

namespace screen {
namespace {
#include "Assets.h"
#include "Land.h"
using namespace buoy;
using Color = uint16_t;
Color *frame;
constexpr Color rgb(unsigned c) {
  return ((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 31);
}
Color navy = rgb(0x071a2b), blue = rgb(0x12334b), ink = rgb(0xeffbff),
  muted = rgb(0xa5c6d7), mint = rgb(0x70edd6), gold = rgb(0xffc460);
constexpr const char *nav[] = {"Waves", "Wind", "Pressure", "Cold", "Warm", "Rising"};
constexpr const char *titles[] = {"Highest waves", "Strongest wind", "Lowest pressure",
                                  "Coldest water", "Warmest water", "Fastest wave rise"};
Color accent[] = {mint, rgb(0xb6b3ff), gold, rgb(0x79ceff), rgb(0xff9976), mint};

void palette(int theme) {
  constexpr unsigned colors[][6]={
    {0x071a2b,0x12334b,0xeffbff,0xa5c6d7,0x70edd6,0xffc460},
    {0x050817,0x1a2040,0xececff,0xaaaedf,0xb4a3ff,0x75e2ff},
    {0x1d1109,0x422811,0xfff1d7,0xeac299,0xffbf53,0xff9663},
    {0,0x232323,0xffffff,0xffffff,0xfff531,0x69fcff}
  };
  const auto &c=colors[theme];
  navy=rgb(c[0]);blue=rgb(c[1]);ink=rgb(c[2]);muted=rgb(c[3]);mint=rgb(c[4]);gold=rgb(c[5]);
  accent[0]=accent[5]=mint;accent[2]=gold;
  accent[1]=theme==0?rgb(0xb6b3ff):theme==2?ink:gold;
  accent[3]=theme==2?ink:rgb(0x79ceff);
  accent[4]=theme==3?ink:rgb(0xff9976);
}
void line(int x,int y,int u,int v,Color c);
void rect(int x,int y,int w,int h,Color c);
void arrow(int x,int y,const Reading &r,int m) {
  if(m==Warm) m=Cold;
  if(m<0 || m>Cold || !r.deltaMinutes[m] || !isfinite(r.delta[m])) return;
  int d=(r.delta[m]>0)-(r.delta[m]<0);
  Color color=d>0?gold:mint;
  if(!d) {rect(x-5,y,11,2,muted);return;}
  rect(x-1,y-6,2,13,color);
  line(x-5,y,x,y-d*6,color);
  line(x+5,y,x,y-d*6,color);
}
void age(char *out,uint32_t now,uint32_t at) {
  if(!at) {strcpy(out,"Waiting");return;}
  if(now<at) {time_t t=at;tm when{};gmtime_r(&t,&when);strftime(out,24,"%b %d",&when);return;}
  unsigned mins=(now-at)/60;
  if(mins<60) snprintf(out,24,"%u min",mins);
  else if(mins<1440) snprintf(out,24,"%u h",mins/60);
  else snprintf(out,24,"%u d",mins/1440);
}

inline void pixel(int x, int y, Color c) {
  if (unsigned(x) < width && unsigned(y) < height) frame[y * width + x] = c;
}
void rect(int x, int y, int w, int h, Color c) {
  if (w <= 0 || h <= 0 || x >= width || x+w <= 0) return;
  for (int j = std::max(y, 0); j < std::min(y+h, height); ++j)
    std::fill(frame + j*width + std::max(0,x), frame + j*width + std::min(width,x+w), c);
}
void disc(int x, int y, int radius, Color c) {
  for (int j = -radius; j <= radius; ++j) {
    int r = int(sqrtf(radius*radius-j*j));
    rect(x-r, y+j, 2*r+1, 1, c);
  }
}
Color blend(Color a, Color b, int k) {
  unsigned rb = ((((a >> 11) * (15-k) + (b >> 11) * k) / 15) << 11)
              | (((a & 31) * (15-k) + (b & 31) * k) / 15);
  unsigned g = (((a & 0x07e0) * (15-k) + (b & 0x07e0) * k) / 15) & 0x07e0;
  return rb | g;
}
const Glyph &glyph(const Glyph *font, char c) {
  if (font == number || font == compact) return font[c >= '+' && c <= '9' ? c-'+' : 0];
  return font[c >= 32 && c <= 126 ? c-32 : 31];
}
int measure(const Glyph *font, const char *str) {
  int w = 0;
  while (*str) w += glyph(font, *str++).step;
  return w;
}
int text(int x, int y, const Glyph *font, const char *str, Color color, int stop = width) {
  for (; *str; ++str) {
    const Glyph &g = glyph(font, *str);
    if (stop < width && x + g.step + 15 > stop && measure(font,str) + x > stop)
      return text(x, y, small, "...", color);
    for (int j = 0; j < g.h; ++j) {
      for (int i = 0; i < g.w; ++i) {
        const int n = j*g.w + i;
        uint8_t a = alpha[g.offset + n/2];
        a = n%2 ? a & 15 : a >> 4;
        int px = x+g.x+i, py = y+g.y+j;
        if (a && unsigned(px) < width && unsigned(py) < height) {
          Color &p = frame[py*width+px];
          p = a == 15 ? color : blend(p, color, a);
        }
      }
    }
    x += g.step;
  }
  return x;
}
void center(int x, int y, const Glyph *font, const char *s, Color c) {
  text(x - measure(font, s)/2, y, font, s, c);
}
void logo() {
  for (int x = 0; x < 25; ++x) {
    int y = int(17 - 3*sinf(x*.28f));
    rect(15+x,y,1,3,mint);
    rect(15+x,y+7,1,3,mint);
  }
  text(47, 28, body, "BuoyWatch", ink);
}

void valueStr(char *out,float x,int m,const Options &o) {
  if (!isfinite(x)) strcpy(out,"--");
  else snprintf(out,24,m==Pressure && o.units?"%.2f %s":"%.1f %s",
                o.displayValue(x,m),o.unit(m));
}
// Evaluate each report in local standard time. North American daylight time
// begins at 02:00 standard on the second Sunday in March and ends at 02:00
// daylight (01:00 standard) on the first Sunday in November.
bool daylightTime(const tm &standard) {
  const int month=standard.tm_mon+1;
  if (month!=3 && month!=11) return month>3 && month<11;
  const int firstSunday=1+(standard.tm_mday-1+7-standard.tm_wday)%7;
  const int hour=standard.tm_mday*24+standard.tm_hour;
  return month==3 ? hour>=(firstSunday+7)*24+2 : hour<firstSunday*24+1;
}

// UTC epochs stay untouched in the feed, charts and solar calculations.
void formatTime(char *out,uint32_t utc,const ClockZone *zone,bool hour12,char *date=nullptr) {
  if (date) *date=0;
  time_t seconds=static_cast<time_t>(utc);
  if (zone) seconds+=zone->minutes*60;
  tm at{};
  if (!utc || !gmtime_r(&seconds,&at)) {strcpy(out,"--");return;}
  const char *suffix=zone?zone->standard:"UTC";
  if (zone && zone->daylight && daylightTime(at)) {
    seconds+=3600;
    gmtime_r(&seconds,&at);
    suffix=zone->daylight;
  }
  if (hour12) {
    const int hour=(at.tm_hour+11)%12+1;
    snprintf(out,24,"%d:%02d %s %s",hour,at.tm_min,at.tm_hour<12?"AM":"PM",suffix);
  } else {
    snprintf(out,24,"%02d:%02d %s",at.tm_hour,at.tm_min,suffix);
  }
  if (date) strftime(date,24,"%a, %b %d",&at);
}
void header(const char *label,const char *action="") {
  rect(0,0,480,40,blue);
  center(43,26,small,"< Back",mint);
  center(238,27,body,label,ink);
  center(426,26,small,action,mint);
}
void banner(int y,const char *label,const char *hint) {
  center(240,y,body,label,mint);
  center(240,y+29,small,hint,muted);
}
void buttons(const char *const *labels,int count,int selected=-1,Color tint=mint) {
  const int w=480/count;
  rect(0,seaBottom,480,55,blue);
  for(int i=0;i<count;++i) {
    if(i==selected) {
      rect(i*w,seaBottom,w,55,blend(blue,mint,2));
      rect(i*w,seaBottom,w,3,tint);
    }
    center(i*w+w/2,250,small,labels[i],i==selected?tint:ink);
  }
}
void miniMap(const Reading &r,Color color) {
  constexpr int left=270,top=41;
  for(int y=0;y<94;++y) for(int x=0;x<188;++x) {
    int u=x*224/188, v=y*112/94;
    if(landMask[28*v+u/8] & (128>>(u%8))) pixel(left+x,top+y,rgb(0x416881));
    else if(!(x%31) || !(y%31)) pixel(left+x,top+y,rgb(0x17344a));
  }
  int x=left+int((r.lon+180)*188/360);
  int y=top+int((90-r.lat)*94/180);
  y=std::max(top+7,std::min(seaTop-8,y));
  disc(x,y,7,color);disc(x,y,6,navy);disc(x,y,3,color);
}
void gear(int cx,int cy) {
  for(int i=-11;i<=11;++i) for(int j=-11;j<=11;++j) {
    int a=abs(i), b=abs(j), rr=i*i+j*j;
    if (rr<=121 && rr>=16 && (rr<=69 || a<=2 || b<=2 || abs(a-b)<=3))
      pixel(cx+i,cy+j,mint);
  }
}
void home(const View &v) {
  int m=v.metric;
  const auto &o=v.options;
  const auto *reading=v.current();
  static const Reading empty{};
  const auto &r=reading?*reading:empty;
  char s[64];
  for(int i=0;i<3;++i) rect(14,13+i*6,21,2,mint);
  text(45,26,body,"BuoyWatch",ink);
  if(v.feed.cached) {
    char elapsed[24];age(elapsed,v.utc,v.feed.fetched);
    snprintf(s,sizeof s,"Cache %s",elapsed);
  } else if (!v.online) snprintf(s,sizeof s,"%s",v.wifi);
  else if (v.feed.fault) strcpy(s,"Retrying");
  else if(v.activeAlerts()) strcpy(s,"Alert !");
  else if(o.region) strcpy(s,regions[o.region]);
  else snprintf(s,sizeof s,"%d buoys",v.feed.data.reporting);
  center(208,25,small,s,v.online && !v.feed.fault && !v.feed.cached && !v.activeAlerts()?muted:gold);
  if(r.id[0]) {
    clockLabel(s,metricTime(r,m),v.options);
    center(o.hour12?317:311,25,small,s,muted);
  }
  center(400,25,small,o.automatic?"AUTO":"HOLD",mint);
  rect(gearLeft,8,1,22,blue);
  gear((gearLeft+width)/2,19);
  rect(0,37,480,1,blue);
  if(!r.id[0]) {
    auto status=v.online?v.feed.status:v.wifi;
    if(o.pinned[0] || v.favorites()) status="Station has no recent report";
    else if(v.feed.data.reporting) status=m==Rising?"No positive wave rise yet":"No recent measurement";
    banner(79,status?status:"Starting...",
           o.pinned[0]?"Unpin under Settings > More > Watch":
           v.favorites()?"Check your Favorites in Explore":
           !v.online?"Tap to set up Wi-Fi":m==Rising?"Needs wave readings at least 20 minutes apart":
           v.feed.fault?"Retrying in one minute":"NOAA National Data Buoy Center");
  } else {
    if(o.pinned[0] || v.favorites())
      snprintf(s,sizeof s,"%s   /   %s",o.pinned[0]?"Pinned":"Favorite",m==Cold||m==Warm?"Water":nav[m]);
    else strcpy(s,titles[m]);
    text(14,60,body,s,accent[m]);
    arrow(239,53,r,m);
    if(isfinite(metricValue(r,m)))
      snprintf(s,sizeof s,m==Pressure && o.units?"%.2f":"%.1f",o.displayValue(metricValue(r,m),m));
    else strcpy(s,"--");
    const char *suffix=o.unit(m);
    const Glyph *face=measure(number,s)+measure(body,suffix)>222?compact:number;
    int end=text(11,112,face,s,ink);
    bool temp=m==Cold || m==Warm;
    if(temp) {disc(end+11,98,3,accent[m]);disc(end+11,98,1,navy);}
    text(end+(temp?17:7),111,body,suffix,accent[m]);
    int label=text(15,132,small,r.id,accent[m]);
    snprintf(s,sizeof s,"%.1f%c  %.1f%c",fabsf(r.lat),r.lat<0?'S':'N',fabsf(r.lon),r.lon<0?'W':'E');
    text(label+8,132,small,strcmp(r.name,r.id)?r.name:s,ink,257);
    miniMap(r,accent[m]);
  }
  buttons(nav,6,m,accent[m]);
}
void menu(const View &v) {
  header(v.menuMore?"More tools":"Explore",v.menuMore?"Home":"About");
  if(!v.menuMore) {
    rect(0,0,96,40,blue);
    center(46,26,small,"< Home",mint);
  }
  const char *tools[]={"Search","Nearby","Storm Watch","Hurricanes","Alerts","Records"};
  const char *info[]={"Station ID or name","Distance from home","Changing conditions","NHC reports","Limits and history","Personal extremes"};
  const char *names[]={"World map","Top 10","Favorites","Buoy cameras","Settings","More tools"};
  char map[32],fav[32],cams[32];
  if(v.feed.cached) snprintf(map,sizeof map,"%d saved reports",v.feed.data.reporting);
  else if(v.options.region) snprintf(map,sizeof map,"%s  /  %d",regions[v.options.region],v.area.total);
  else snprintf(map,sizeof map,"%d reporting stations",v.feed.data.reporting);
  snprintf(fav,sizeof fav,"%d of 10 saved",v.options.count);
  snprintf(cams,sizeof cams,"%d camera stations",v.stations?v.stations->cameras.count:0);
  const char *sub[]={map,titles[v.metric],fav,cams,"Units, Wi-Fi, display","Search, storms, alerts"};
  for(int i=0;i<6;++i) {
    int step=v.menuMore?77:59;
    int x=(i%2)*240,y=40+(i/2)*step;
    rect(x+5,y+5,230,step-7,blend(navy,blue,11));
    rect(x+5,y+5,3,step-7,accent[i]);
    text(x+19,y+(v.menuMore?34:25),body,v.menuMore?tools[i]:names[i],ink);
    text(x+19,y+(v.menuMore?57:47),small,v.menuMore?info[i]:sub[i],muted);
    text(x+209,y+step/2+6,body,">",accent[i]);
  }
  if(!v.menuMore) {
    const char *tabs[]={"Cinematic","Globe","Daily","Web"};
    buttons(tabs,4);
  }
}
void mapScreen(const View &v) {
  char s[60];
  const char *modes[]={"Buoys","Waves","Wind","Water"};
  int m=v.mapMetric==1?Waves:v.mapMetric==2?Wind:Warm;
  snprintf(s,sizeof s,"%s   /   %dx    >",modes[v.mapMetric],1<<v.map.zoom);
  header(s,"Reset");
  // Convert each column once, then scan the compressed land edges in order.
  uint16_t lon[480];
  float a,b;
  for(int x=0;x<480;++x) {
    v.map.geo(x,40,a,b);
    lon[x]=uint16_t((b+180)*(4096.f/360.f))%4096;
  }
  for(int y=40;y<232;++y) {
    v.map.geo(0,y,a,b);
    int row=std::max(0,std::min(2047,int((90-a)*(2048.f/180.f))));
    const auto *start=edges+offsets[row], *last=edges+offsets[row+1];
    const auto *next=start;
    for(int x=0;x<480;++x) {
      if(x && lon[x]<lon[x-1]) next=start;
      while(next<last && *next<=lon[x]) ++next;
      if((next-start)&1) pixel(x,y,rgb(0x375b72));
      else if(x%60==0 || (y-40)%48==0) pixel(x,y,rgb(0x132e42));
    }
  }
  const auto *r=v.selected();
  int x,y;
  if (v.stations) for(int i=0;i<v.stations->count;++i) {
    const auto &p=v.stations->rows[i];
    if(!inRegion(p,v.options.region) || !v.map.project(p.lat,p.lon,x,y)) continue;
    Color c=v.options.slot(p.id)>=0?gold:mint;
    float value=metricValue(p,m);
    int level=!isfinite(value)?-1:value<(m==Wind?5:m==Warm?12:1)?0:value<(m==Wind?12:m==Warm?23:3)?1:2;
    if(v.mapMetric) c=level<0?rgb(0x60768a):level==0?rgb(0x64cbff):level==1?rgb(0xffdd77):rgb(0xff655d);
    int pulse=!v.options.reducedMotion && (v.animMs/650)%2 && (v.mapMetric?level==2:v.options.slot(p.id)>=0);
    disc(x,y,(v.map.zoom>1?4:2)+pulse,c);
  }
  if(r && v.map.project(r->lat,r->lon,x,y)) {
    disc(x,y,8+int(!v.options.reducedMotion && (v.animMs/650)%2),ink);disc(x,y,6,navy);disc(x,y,4,gold);
  }
  rect(0,232,480,40,blue);
  center(34,260,title,"-",mint);
  center(446,260,title,"+",mint);
  if(r) {
    int end=text(75,258,small,r->id,gold);
    if(v.mapMetric) valueStr(s,metricValue(*r,m),m,v.options);
    text(end+7,258,small,v.mapMetric?s:strcmp(r->name,r->id)?r->name:"Station",ink,339);
    text(352,258,small,"Open >",mint);
  } else if(v.mapMetric) {
    char lo[24],hi[24];
    valueStr(lo,m==Wind?5:m==Warm?12:1,m,v.options);
    valueStr(hi,m==Wind?12:m==Warm?23:3,m,v.options);
    snprintf(s,sizeof s,"< %s",lo);center(133,258,small,s,rgb(0x64cbff));
    center(238,258,small,"Mid",rgb(0xffdd77));
    snprintf(s,sizeof s,">= %s",hi);center(342,258,small,s,rgb(0xff655d));
  } else center(240,258,small,v.options.region?regions[v.options.region]:
                v.feed.data.reporting?"Tap title for layers or tap a buoy":"Waiting for buoy reports",muted);
}
void list(const View &v) {
  const bool rank=v.page==Page::Top,saved=v.page==Page::Saved;
  char s[80];
  snprintf(s,sizeof s,"%s   /   %s",v.options.region?regions[v.options.region]:"Top 10",nav[v.metric]);
  header(rank?s:saved?"Favorites":"Buoy cameras",rank?"Category >":!v.listSize()?"":saved?(v.options.rotateSaved?"Leaders":"Rotate"):"Play >");
  int length=v.listSize();
  if(!length) {
    if(rank) banner(130,"No rankings yet","Swipe to switch categories");
    else if(saved) banner(130,"No favorites yet","Open a station and tap Save");
    else banner(130,"No camera list yet",v.online?"Waiting for NOAA's camera directory":"Reconnect to Wi-Fi to load the directory");
    return;
  }
  for(int i=0;i<5;++i) {
    int index=v.offset+i;
    const char *id=v.listId(index);
    if(!id) break;
    int y=40+i*38;
    auto r=v.stations?v.stations->find(id):nullptr;
    if(i%2) rect(0,y,480,38,blend(navy,blue,7));
    snprintf(s,sizeof s,"%d",index+1);
    center(20,y+24,small,s,muted);
    int pos=text(40,y+24,small,id,v.options.slot(id)>=0?gold:mint);
    if(r && strcmp(id,r->name)) snprintf(s,sizeof s,"%s",r->name);
    else if(r) snprintf(s,sizeof s,"%.1f%c  %.1f%c",fabsf(r->lat),r->lat<0?'S':'N',fabsf(r->lon),r->lon<0?'W':'E');
    else strcpy(s,saved?"No recent report":"NOAA BuoyCAM");
    text(std::max(104,pos+9),y+24,small,s,ink,335);
    if(v.page==Page::Cams) strcpy(s,"Photo >");
    else if(r) valueStr(s,metricValue(*r,v.metric),v.metric,v.options);
    else strcpy(s,"--");
    text(465-measure(small,s),y+24,small,s,rank?accent[v.metric]:mint);
  }
  rect(0,230,480,42,blue);
  snprintf(s,sizeof s,"%d of %d",v.offset/5+1,(length+4)/5);
  center(240,257,small,s,muted);
  if(v.offset) text(14,257,small,"< Previous",mint);
  if(v.offset+5<length) text(409,257,small,"Next >",mint);
}
void settingButton(int x,int cy,int w,const char *label,bool selected=false) {
  Color bg=selected?mint:blue;
  rect(x+2,cy-17,w-4,34,bg);
  rect(x,cy-15,w,30,bg);
  center(x+w/2,cy+6,body,label,selected?navy:ink);
}
void choices(int cy,int active,const char *first,const char *second,const char *third=nullptr) {
  const char *labels[]={first,second,third};
  int count=third?3:2;
  int w=(settingsRight-settingsLeft)/count;
  for(int i=0;i<count;++i)
    settingButton(settingsLeft+i*w+2,cy,w-4,labels[i],i==active);
}
void settingArrows(int cy,const char *value) {
  settingButton(settingsLeft+2,cy,64,"<");
  center((settingsRight+settingsLeft)/2,cy+6,body,value,mint);
  settingButton(settingsRight-66,cy,64,">");
}
void timeSettings(const View &v) {
  const auto &o=v.options;
  text(16,68,body,"Show time",ink);
  choices(62,o.useUTC,"Local","UTC");
  rect(16,84,448,1,blue);
  text(16,112,body,"Local zone",ink);
  settingArrows(106,clockZones[o.zone].name);
  rect(16,128,448,1,blue);
  text(16,156,body,"Format",ink);
  choices(150,o.hour12?0:1,"12-hour","24-hour");
  if (v.utc<1704067200UL) {
    center(240,198,small,"Waiting for clock sync",muted);
    return;
  }
  // Preview both clocks, including the date when midnight differs.
  for (int i=0;i<2;++i) {
    char label[24],date[24];
    formatTime(label,v.utc,i?nullptr:&clockZones[o.zone],o.hour12,date);
    const int x=i?245:16;
    rect(x,173,219,41,blend(navy,blue,11));
    if (i==o.useUTC) rect(x,173,3,41,mint);
    center(x+109,190,body,label,i==o.useUTC?mint:ink);
    center(x+109,208,small,date,muted);
  }
}
void about() {
  header("About BuoyWatch","Replay");
  for(int y=0;y<portrait::size;++y) for(int x=0;x<portrait::size;++x) {
    int dx=std::max(0,abs(2*x-95)-73),dy=std::max(0,abs(2*y-95)-73);
    if(dx*dx+dy*dy<=22*22) {
      int i=y*portrait::size+x;
      int opacity=(portrait::opacity[i/2]>>(4*(i%2)))&15;
      pixel(14+x,53+y,blend(blend(blue,mint,4),portrait::pixels[i],opacity));
    }
  }
  text(123,77,body,"The Last",ink);
  text(123,104,title,"Outpost",mint);
  text(123,130,title,"Workshop",ink);
  const char *bio[]={"I started programming electronics",
    "to bring my Star Wars props to life.",
    "Now I share the tools and tutorials",
    "I create while building Arduino",
    "and ESP32 projects."};
  for(int i=0;i<5;++i) text(14,173+21*i,small,bio[i],ink);
  // Four entire quiet modules on each edge, independent of the UI theme.
  constexpr int scale=4,side=(makerQR::size+8)*scale;
  static_assert(side==180,"Check QR layout after regeneration");
  rect(286,53,side,side,0xffff);
  for(int y=0;y<makerQR::size;++y) for(int x=0;x<makerQR::size;++x)
    if(makerQR::dark(x,y)) rect(286+scale*(x+4),53+scale*(y+4),scale,scale,0);
  center(376,257,body,"Maker Tools",mint);
}
void soundSettings(const View &v) {
  const auto &o=v.options;
  char label[24];
  if(o.volume) snprintf(label,sizeof label,"Volume  %u%%",o.volume*10u);
  else strcpy(label,"Muted");
  text(16,68,body,label,ink);
  settingButton(160,62,64,"-");
  settingButton(398,62,64,"+");
  for(int i=0;i<10;++i) {
    int h=9+i*2;
    rect(232+i*16,75-h,12,h,i<o.volume?mint:blue);
  }
  rect(16,84,448,1,blue);
  text(16,112,body,"On startup",ink);
  choices(106,o.intro?0:1,"Play intro","Skip");
  rect(16,128,448,1,blue);
  if(!v.speakerReady || !o.volume) center(124,156,small,v.speakerReady?"Speaker muted":"Audio unavailable",muted);
  else settingButton(16,150,216,v.playing?"Stop sound":"Test sound",v.playing);
  settingButton(248,150,216,"Replay intro");
  settingButton(16,194,216,"Alert sounds   >");
  settingButton(248,194,216,"About   >");
}
void settings(const View &v) {
  const auto &o=v.options;
  header("Settings",v.savingError?"":"More >");
  if (v.savingError) center(426,26,small,"Save failed",gold);
  const char *general[]={"Units","Wind speed","Refresh","Wi-Fi setup"};
  const char *display[]={"Brightness","Auto rotate","Start on","Motion"};
  const char *tabs[]={"General","Display","Time","Sound"};
  buttons(tabs,4,static_cast<int>(v.settingsTab));
  if(v.settingsTab==SettingsTab::Sound) {soundSettings(v);return;}
  if (v.settingsTab==SettingsTab::Time) {
    timeSettings(v);
    return;
  }
  const bool showDisplay=v.settingsTab==SettingsTab::Display;
  for(int row=0;row<4;++row) {
    const int cy=40+settingRowHeight*row+settingRowHeight/2;
    if (row>0) rect(16,cy-settingRowHeight/2,448,1,blue);
    text(16,cy+6,body,showDisplay?display[row]:general[row],ink);
    char s[20];
    if (showDisplay) {
      switch(row) {
        case 0: snprintf(s,sizeof s,"%d%%",20*(o.brightness+1));settingArrows(cy,s);break;
        case 1:
          snprintf(s,sizeof s,"%u sec",o.rotateSeconds());
          settingArrows(cy,o.automatic?s:"Off");
          break;
        case 2: settingArrows(cy,nav[o.startMetric]);break;
        case 3: choices(cy,o.reducedMotion,"Full","Reduced");break;
      }
    } else {
      switch(row) {
        case 0: choices(cy,o.units,"Metric","Imperial");break;
        case 1: choices(cy,o.windMode,o.units?"mph":"m/s","km/h","kn");break;
        case 2: snprintf(s,sizeof s,"%u min",o.refreshMinutes());settingArrows(cy,s);break;
        case 3:
          center((settingsRight+settingsLeft)/2,cy+5,small,v.wifi,muted);
          center(settingsRight-20,cy+6,body,">",mint);
          break;
      }
    }
  }
}

void station(const View &v) {
  const auto *r=v.selected();
  char s[80];
  snprintf(s,sizeof s,"%s %s",v.feed.cached?"Cached":"Station",v.id);
  bool fav=v.options.slot(v.id)>=0;
  header(s,fav?"Remove":v.options.count==10?"List full":"Save +");
  if (!r) {
    banner(112,"No recent station report","Check the history or try again later");
  } else {
    text(16,61,body,r->name,ink,463);
    char t[24];
    clockLabel(t,r->timestamp,v.options);
    snprintf(s,sizeof s,"%.2f %c   %.2f %c       %s     /     %s",fabsf(r->lat),r->lat<0?'S':'N',
              fabsf(r->lon),r->lon<0?'W':'E',t,ocean::light(*r,v.utc));
    text(16,80,small,s,muted);
    const char *names[]={"Wave height","Peak period","Water temp","Wind speed","Pressure","Wave time"};
    int metrics[]={Waves,-1,Cold,Wind,Pressure,-1};
    for(int i=0;i<6;++i) {
      int x=16+(i%3)*155, y=100+46*(i/3);
      text(x,y,small,names[i],muted);
      if(i==5) clockLabel(s,r->waveTimestamp,v.options);
      else if(i==1) {
        if(isfinite(r->period)) snprintf(s,sizeof s,"%.1f s",r->period);
        else strcpy(s,"--");
      } else valueStr(s,metricValue(*r,metrics[i]),metrics[i],v.options);
      const auto *face=i==5 && measure(body,s)>140?small:body;
      text(x,y+21,face,s,i==0||i==1||i==5?mint:ink);
      arrow(x+131,y+14,*r,metrics[i]);
    }
  }
  settingButton(6,196,148,!strcmp(v.id,v.options.pinned)?"Unpin":"Pin");
  settingButton(166,196,148,"Compare");
  settingButton(326,196,148,"Compass");
  const char *labels[]={r?"Ocean":"--","24 hours",r?"Locate":"--","Camera"};
  buttons(labels,4);
}
bool extraReady(const View &v) {
  bool cam=v.page==Page::Photo;
  char s[48];
  snprintf(s,sizeof s,cam?"BuoyCAM   %s":"24 hours   %s",v.id);
  header(s,v.slideShow && cam?"Stop":"Refresh");
  if (!v.loaded() || v.extra->status==extras::Status::Loading) {
    banner(122,cam?"Loading panorama...":"Loading observations...","NOAA National Data Buoy Center");
    return false;
  }
  if(v.extra->status==extras::Status::Ready) return true;
  if (v.extra->status==extras::Status::Unavailable)
    banner(123,cam?"No recent camera image":"No station history",
           cam?"Try a station under Buoy cameras":"No usable reports in the last 24 hours");
  else banner(123,v.online?"Download failed":"Offline","Tap Refresh to try again");
  return false;
}
void photo(const View &v) {
  if (!extraReady(v)) return;
  const auto &p=*v.extra;
  if(!p.pixels || p.width<480 || p.height<192) return;
  int x=std::max(0,std::min(v.photoX,p.width-480));
  for(int y=0;y<192;++y) memcpy(frame+(y+40)*480,p.pixels+y*p.width+x,480*2);
  rect(0,232,480,40,blue);
  if(p.width>480) {
    rect(15,241,450,3,rgb(0x315675));
    rect(15+x*450/p.width,239,480*450/p.width,7,mint);
    center(240,265,small,"Drag panorama   /   Latest available NOAA image",ink);
  } else center(240,258,small,"Latest available NOAA image",ink);
}
void line(int x,int y,int u,int v,Color c) {
  int dx=abs(u-x),dy=-abs(v-y),sx=x<u?1:-1,sy=y<v?1:-1,error=dx+dy;
  for(;;) {
    pixel(x,y,c); pixel(x,y+1,c);
    if(x==u && y==v) break;
    int p=2*error;
    if(p>=dy) {error+=dy;x+=sx;}
    if(p<=dx) {error+=dx;y+=sy;}
  }
}
#include "StationToolsUI.h"
#include "IntroUI.h"
#include "WatchUI.h"
#include "DailyUI.h"
#include "GlobeUI.h"
#include "ModesUI.h"
void chart(const View &v) {
  const char *labels[]={"Waves","Wind","Water","Pressure"};
  constexpr int graphMetrics[]={Waves,Wind,Cold,Pressure};
  const int m=graphMetrics[v.graph];
  buttons(labels,4,v.graph,accent[m]);
  if (!extraReady(v)) return;
  const auto &h=v.extra->history;
  auto value=[&](const extras::Point &p) {
    return v.options.displayValue(v.graph==0?p.wave:v.graph==1?p.wind:v.graph==2?p.water:p.pressure,m);
  };
  unsigned now=v.utc;
  float lo=1e6f,hi=-1e6f,latest=NAN;
  uint32_t when=0;
  int usable=0;
  for(int i=0;i<h.count;++i) {
    float a=value(h.points[i]);
    if(!isfinite(a) || h.points[i].timestamp>now || now-h.points[i].timestamp>86400) continue;
    ++usable;lo=std::min(lo,a);hi=std::max(hi,a);latest=a;when=h.points[i].timestamp;
  }
  if (!usable) {banner(114,"No data for this metric","Try another measurement below");return;}
  char s[72],t[24];
  clockLabel(t,when,v.options);
  snprintf(s,sizeof s,"%s     %.*f %s",labels[v.graph],m==Pressure && v.options.units?2:1,
           latest,v.options.unit(m));
  text(14,65,body,s,accent[m]);
  text(width-16-measure(small,t),65,small,t,muted);
  if (lo==hi) {lo-=.5f;hi+=.5f;}
  for(int i=0;i<3;++i) {
    int y=84+i*49;
    rect(73,y,391,1,rgb(0x274358));
    snprintf(s,sizeof s,"%.*f",hi-lo<.2f?2:1,hi-(hi-lo)*i*.5f);
    text(65-measure(small,s),y+5,small,s,muted);
  }
  text(72,205,small,"24h ago",muted);
  center(268,205,small,"12h ago",muted);
  text(437,205,small,"Now",muted);
  int px=-1,py=0;
  uint32_t prior=0;
  for(int i=0;i<h.count;++i) {
    auto &p=h.points[i];
    float a=value(p);
    if(!isfinite(a) || p.timestamp>now || now-p.timestamp>86400) continue;
    int x=468-int((now-p.timestamp)*390UL/86400UL);
    int y=182-int((a-lo)*98.f/(hi-lo));
    if(px>=0 && p.timestamp-prior<=5400) line(px,py,x,y,accent[m]);
    disc(x,y,usable<36?2:1,accent[m]);
    px=x;py=y;prior=p.timestamp;
  }
  if(px>=0) disc(px,py,3,ink);
}
} // namespace

void clockLabel(char *out,uint32_t utc,const Options &o) {
  formatTime(out,utc,o.useUTC?nullptr:&clockZones[o.zone],o.hour12);
}

int localHour(uint32_t utc,const Options &o) {
  if(utc<1704067200UL) return -1;
  const auto &zone=clockZones[o.zone];
  time_t seconds=static_cast<time_t>(utc)+zone.minutes*60;
  tm at{};gmtime_r(&seconds,&at);
  return (at.tm_hour+(zone.daylight && daylightTime(at)))%24;
}

bool dimmed(uint32_t utc,const Options &o) {
  if(o.dimStart==24 || o.dimStart==o.dimEnd) return false;
  int hour=localHour(utc,o);
  if(hour<0) return false;
  return o.dimStart<o.dimEnd ? hour>=o.dimStart && hour<o.dimEnd : hour>=o.dimStart || hour<o.dimEnd;
}

void begin(uint16_t *pixels) {frame=pixels;}
void setupPage(const char *ap, const char *password, const char *hint) {
  rect(0,0,width,height,navy);
  logo();
  text(327,27,small,"WI-FI SETUP",mint);
  rect(16,40,448,1,blue);
  text(18,70,body,"1   Join this Wi-Fi on your phone",ink);
  text(48,99,small,"Network",muted);
  text(150,99,body,ap,mint);
  text(48,130,small,"Password",muted);
  text(150,131,title,password,gold);
  text(18,164,body,"2   Open this address in a browser",ink);
  text(48,198,title,"http://192.168.4.1",mint);
  rect(0,cancelTop,width,height-cancelTop,blue);
  text(16,245,small,hint,ink,cancelLeft-8);
  rect(cancelLeft+4,cancelTop+5,width-cancelLeft-10,height-cancelTop-10,mint);
  center((width+cancelLeft)/2,247,body,"Cancel",navy);
}


void draw(const View &v) {
  if(v.page==Page::Intro) {intro(v);return;}
  palette(v.options.theme);
  rect(0,0,width,height,navy);
  switch(v.page) {
    case Page::Home: home(v);break;
    case Page::Cinema: cinema(v);break;
    case Page::Daily: dailyReport(v);break;
    case Page::Globe: globeScreen(v);break;
    case Page::Web: webScreen(v);break;
    case Page::AlertSound: alertSound(v);break;
    case Page::Menu: menu(v);break;
    case Page::About: about();break;
    case Page::Map: mapScreen(v);break;
    case Page::Saved: case Page::Cams: case Page::Top: list(v);break;
    case Page::Station: station(v);break;
    case Page::Settings: settings(v);break;
    case Page::Trend: chart(v);break;
    case Page::Photo: photo(v);break;
    case Page::Search:case Page::Nearby:case Page::Location:case Page::Compare:case Page::Compass:
      stationTools(v);break;
    default: watchTools(v);break;
    case Page::Scene: {
      const auto *r=v.selected();
      char label[56];
      const char *light=r?ocean::light(*r,v.utc):"--";
      if(!strcmp(light,"NIGHT")) snprintf(label,sizeof label,"%s   /   %s",v.id,ocean::moonPhase(v.utc));
      else strcpy(label,v.id);
      header(label,light);
      if (!r) {banner(105,"No recent observation","Tap to go back");break;}
      char a[24],b[24],s[100];
      valueStr(a,r->wave,Waves,v.options);
      valueStr(b,r->wind,Wind,v.options);
      snprintf(s,sizeof s,"Waves %s     Wind %s",a,b);
      text(14,254,body,s,ink);
      text(385,253,small,v.parent==Page::Home?"Station >":"< Back",mint);
      break;
    }
  }
}
// Slide only the observation and map, leaving the controls and sea in place.
void slide(const uint16_t *previous,int distance) {
  int advance=abs(distance);
  if(advance>=width) return;
  const int remain=width-advance;
  for(int y=cardTop;y<seaTop;++y,previous+=width) {
    auto *p=frame+y*width;
    if(distance>=0) {
      memmove(p+remain,p,advance*sizeof(*p));
      memcpy(p,previous+advance,remain*sizeof(*p));
    } else {
      memmove(p,p+remain,advance*sizeof(*p));
      memcpy(p+advance,previous,remain*sizeof(*p));
    }
  }
}

void animate(const View &v,float seconds) {
  const auto *r=v.current();
  if(v.page==Page::Home || (v.page==Page::Scene && r)) {
    static const Reading idle={"","",NAN,NAN,NAN,NAN,NAN,NAN,NAN,NAN,0,0,NAN,NAN,{NAN,NAN,NAN,NAN},{}};
    ::ocean::draw(frame,v.page==Page::Home?seaTop:40,
                  v.page==Page::Home?seaBottom:220,v.options.reducedMotion?0.f:seconds,
                  r && r->id[0]?*r:idle,v.utc);
  }
}
} // namespace screen
