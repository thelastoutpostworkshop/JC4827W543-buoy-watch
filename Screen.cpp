#include "Screen.h"
#include <stdio.h>
#include <algorithm>

namespace screen {
namespace {
#include "Assets.h"
using namespace buoy;
using Color = uint16_t;
Color *frame;
constexpr Color rgb(unsigned c) {
  return ((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 31);
}
constexpr Color navy = rgb(0x071a2b), blue = rgb(0x12334b), ink = rgb(0xeffbff),
  muted = rgb(0xa5c6d7), mint = rgb(0x70edd6), gold = rgb(0xffc460);
constexpr const char *nav[] = {"Waves", "Wind", "Pressure", "Cold", "Warm", "Rising"};
constexpr const char *titles[] = {"Highest waves", "Strongest wind", "Lowest pressure",
                                  "Coldest water", "Warmest water", "Fastest wave rise"};
constexpr const char *units[] = {"m", "m/s", "hPa", "C", "C", "m/h"};
constexpr Color accent[] = {mint, rgb(0xb6b3ff), gold, rgb(0x79ceff), rgb(0xff9976), mint};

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
void locator(const Reading &r, Color color) {
  constexpr int left = 244, top = 42;
  for (int y = 0; y < 112; ++y) {
    for (int x = 0; x < 224; ++x) {
      if (landMask[28*y + x/8] & (128 >> (x%8)))
        pixel(left+x, top+y, rgb(0x38617a));
      else if (!(x%28) || !(y%28)) pixel(left+x, top+y, rgb(0x143047));
    }
  }
  const int px = left + int((r.lon+180)*224/360);
  const int py = top + int((90-r.lat)*112/180);
  disc(px, py, 8, color);
  disc(px, py, 7, navy);
  disc(px, py, 4, color);
}
void stationDetail(const Reading &r) {
  char s[80];
  text(18,69,body,r.name,ink,462);
  snprintf(s,sizeof s,"%s    %.2f %c   %.2f %c",r.id,fabsf(r.lat),r.lat<0?'S':'N',
           fabsf(r.lon),r.lon<0?'W':'E');
  text(18,91,small,s,muted);
  const char *names[] = {"Wave height","Peak period","Water temp","Wind speed","Pressure","Wave time"};
  const char *suffix[] = {" m"," s"," C"," m/s"," hPa",""};
  const float values[] = {r.wave,r.period,r.water,r.wind,r.pressure,NAN};
  for (int i=0;i<6;++i) {
    int x=18+155*(i%3), y=117+54*(i/3);
    text(x,y,small,names[i],muted);
    if (i==5 && r.waveTimestamp) {
      snprintf(s,sizeof s,"%02u:%02u UTC",unsigned(r.waveTimestamp/3600%24),
               unsigned(r.waveTimestamp/60%60));
    } else if (isnan(values[i])) strcpy(s,"--");
    else snprintf(s,sizeof s,"%.1f%s",values[i],suffix[i]);
    text(x,y+24,body,s,i<2 || i==5 ? mint : ink);
  }
}
} // namespace

void begin(uint16_t *pixels) { frame = pixels; }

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
  rect(0,218,480,54,blue);
  text(18,250,small,hint,ink);
  text(370,251,body,"Cancel",mint);
}

void draw(const View &v) {
  const int m=v.metric;
  const Reading &r=v.feed.data.best[m];
  Color tint=accent[m];
  char s[64];
  rect(0,0,width,height,navy);
  logo();
  if (!v.online) snprintf(s,sizeof s,"%s",v.wifi);
  else if (v.feed.fault) strcpy(s,"Retrying");
  else snprintf(s,sizeof s,"%d buoys",v.feed.data.reporting);
  center(226,26,small,s,v.online && !v.feed.fault ? muted : gold);
  if (r.id[0]) {
    snprintf(s,sizeof s,"%02u:%02u UTC",unsigned(r.timestamp/3600%24),unsigned(r.timestamp/60%60));
    text(293,26,small,s,muted);
  }
  text(400,26,small,v.detail ? "BACK" : v.automatic ? "AUTO" : "HOLD",tint);
  rect(0,38,width,1,blue);
  if (!r.id[0]) {
    center(240,85,title,v.feed.data.reporting ? titles[m] : "BuoyWatch",ink);
    const char *status = !v.online ? v.wifi : v.feed.status;
    if (v.feed.data.reporting) status = m==Rising ? "No positive rise yet" : "No recent measurement";
    center(240,114,body,status,tint);
    const char *hint = !v.online ? "Tap here to set up Wi-Fi" :
      (m==Rising && v.feed.data.reporting) ? "Needs wave readings at least 20 minutes apart" :
      v.feed.fault ? "Retrying in one minute" : "NOAA National Data Buoy Center";
    center(240,139,small,hint,muted);
  } else if (v.detail) {
    stationDetail(r);
  } else {
    const float values[]={r.wave,r.wind,r.pressure,r.water,r.water,r.rise};
    text(16,63,body,titles[m],tint);
    snprintf(s,sizeof s,"%.1f",values[m]);
    const Glyph *face = measure(number,s) > 167 ? compact : number;
    const int end=text(13,117,face,s,ink);
    if (m==Cold || m==Warm) {
      disc(end+12,102,3,tint);
      disc(end+12,102,1,navy);
    }
    text(end+((m==Cold||m==Warm)?17:7),116,body,units[m],tint);
    const int label=text(16,143,small,r.id,tint);
    if (strcmp(r.name,r.id)) text(label+9,143,small,r.name,ink,234);
    else {
      snprintf(s,sizeof s,"%.1f%c  %.1f%c",fabsf(r.lat),r.lat<0?'S':'N',fabsf(r.lon),r.lon<0?'W':'E');
      text(label+9,143,small,s,ink);
    }
    locator(r,tint);
  }
  rect(0,seaBottom,width,height-seaBottom,blue);
  for (int i=0;i<Count;++i) {
    if (i==m) {
      rect(80*i,seaBottom,80,55,rgb(0x174459));
      rect(80*i,seaBottom,80,3,tint);
    }
    center(40+i*80,250,small,nav[i],i==m?tint:ink);
  }
}

// Move only the lower strip. Wave height controls the excursion in pixels.
void ocean(float seconds, float wave, float period) {
  const float a = isnan(wave) ? 3.f : std::min(11.f,2.f+1.3f*wave);
  const float phase = seconds*6.2831853f / (isnan(period) ? 8.f : std::max(3.f,period));
  auto surface = [=](int x) {return 193 + int(a*sinf(.044f*x - phase));};
  rect(0,seaTop,width,seaBottom-seaTop,navy);
  for (int x=0;x<width;++x) {
    int back=181+int(a*.64f*sinf(x*.031f-phase*.74f));
    rect(x,back,1,seaBottom-back,rgb(0x114360));
  }
  int x=363+int(3*sinf(phase)), y=surface(x);
  rect(x-1,y-21,3,19,gold);
  disc(x,y-22,3,rgb(0xff7958));
  rect(x-5,y-16,11,5,gold);
  rect(x-12,y-6,25,9,rgb(0xef9138));
  rect(x-14,y-7,29,4,rgb(0xffd971));
  for (int i=0;i<width;++i) {
    int front=206+int(a*.65f*sinf(i*.06f-phase*1.22f));
    int h=surface(i);
    rect(i,h,1,seaBottom-h,rgb(0x157991));
    rect(i,h,1,2,rgb(0x68dcea));
    rect(i,front,1,seaBottom-front,rgb(0x10516e));
  }
}
} // namespace screen
