#include "Ocean.h"
#include <algorithm>
#include <math.h>

namespace ocean {
namespace {
using Color = uint16_t;
using std::min;
using std::max;
constexpr float tau = 6.28318531f, rad = tau / 360.f;
constexpr int width = 480;
constexpr Color rgb(unsigned c) {
  return ((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 31);
}
inline int nearest(float v) { return int(v + 512.5f) - 512; }
inline float clamp(float v, float lo, float hi) {
  return min(hi, max(lo, v));
}
Color mix(Color a, Color b, int k) {
  unsigned u = 32-k;
  return ((((a&0xf81f)*u + (b&0xf81f)*k) >> 5) & 0xf81f) |
         ((((a&0x07e0)*u + (b&0x07e0)*k) >> 5) & 0x07e0);
}
struct Sky {
  float altitude;
  const char *label;
  Color tone(unsigned dark, unsigned sunset, unsigned day) const {
    if (altitude <= 0.f)
      return mix(rgb(dark), rgb(sunset), int(clamp((altitude+11)*2.91f,0,32)));
    return mix(rgb(sunset), rgb(day), int(clamp(altitude*2,0,32)));
  }
};

// Approximate solar declination and equation of time, using a fractional
// year measured from 1 January 2000. No dependency on the device time zone.
Sky skyAt(const buoy::Reading &r, uint32_t utc) {
  if (!utc) utc = r.timestamp;
  if (utc < 946684800U || !(fabsf(r.lat)<=90 && fabsf(r.lon)<=180))
    return {24.f, "--"};
  float minute = (utc%86400U)/60.f;
  float g = tau * (int(utc/86400U)-10957 + minute/1440.f - .5f) / 365.2425f;
  float s = sinf(g), c = cosf(g), s2 = 2*s*c, c2 = 2*c*c-1;
  float eq = 229.18f * (.000075f + .001868f*c - .032077f*s - .014615f*c2 - .040849f*s2);
  float dec = .006918f - .399912f*c + .070257f*s - .006758f*c2 + .000907f*s2
              - .002697f*cosf(3*g) + .00148f*sinf(3*g);
  float angle = rad * (.25f*(minute+eq) + r.lon - 180);
  float lat = r.lat*rad;
  float altitude = asinf(clamp(sinf(lat)*sinf(dec) + cosf(lat)*cosf(dec)*cosf(angle),-1,1))/rad;
  return {altitude, altitude < -6 ? "NIGHT" : altitude > 6 ? "DAY" :
                    sinf(angle) < 0 ? "DAWN" : "DUSK"};
}

// All drawing coordinates are local to the strip.
struct Canvas {
  Color *pixels;
  int h;
  void span(int x, int y, int n, Color color) const {
    int end = min(width,x+n);
    x = max(0,x);
    if (unsigned(y) >= unsigned(h) || x >= end) return;
    std::fill(pixels+y*width+x,pixels+y*width+end,color);
  }
  void disc(int x, int y, int r, Color color) const {
    for (int j=-r; j<=r; ++j) {
      int half = nearest(sqrtf(float(r*r-j*j)));
      span(x-half,y+j,2*half+1,color);
    }
  }
};

// Compact, repeatable pattern for stars and specular highlights.
unsigned hash(unsigned x) {
  x = (x ^ (x>>16))*0x45d9f3bU;
  return x ^ (x>>16);
}

void cloud(const Canvas &p, int x, int y, int radius, int variant, Color hi, Color mid, Color low) {
  // Horizontal cumulus banks, with an illuminated top edge and a flat base.
  static const int lobes[][7] = {{19,39,72,100,43,48,16},{14,47,33,100,78,27,21},
                                {22,40,47,100,72,55,12}};
  for (int j=radius; j>=0; --j) {
    int left = 0, right = 0, lit = 0;
    for (int i=-3; i<=3; ++i) {
      int r = radius*lobes[variant][i+3]/100;
      if (r < j) continue;
      int d = nearest(1.3f*sqrtf(float(r*r-j*j)));
      left = min(left,i*radius-d); right = max(right,i*radius+d);
      if (r-j<max(1,radius/6)) lit = max(lit,i*radius+d);
    }
    p.span(x+left,y-j,1+right-left,hi);
    if (j*5 < radius*4) {
      int start = left+max(1,radius/5);
      p.span(x+start,y-j,right-start,mid);
      if (lit>radius) p.span(x+lit-radius/2,y-j,radius/2+1,hi);
    }
    if (j*4 < radius) p.span(x+left,y-j,1+right-left,low);
  }
  p.span(x-4*radius, y+1, radius*8, low);
  p.span(x-radius, y+3, radius*2, low);
  if (radius>=9) {
    p.span(x-3*radius,y+3,radius,mid);
    p.span(x+2*radius,y+5,radius*2,low);
    p.span(x+3*radius,y-4,radius,mid);
  }
}

void sky(const Canvas &p, const Sky &a, int sun, int horizon, float t, float wind) {
  Color top = a.tone(0x060f30,0x573d83,0x207cbb);
  Color mid = a.tone(0x132e5c,0xf47773,0x68c4e5);
  Color edge = a.tone(0x39597b,0xffcc78,0xfff2cb);
  for (int y=0; y<=horizon; ++y) {
    int k = y*52/horizon;
    p.span(0,y,width,k<32 ? mix(top,mid,k) : mix(mid,edge,(k-32)*8/5));
  }
  if (a.altitude < 0) {
    for (int i=0; i<64; ++i) {
      unsigned seed = hash(901+i);
      int x = seed%width, y = (seed>>10)%(horizon*4/5);
      int k = 4 + ((seed>>21)%20);
      if (i%9 == 0) k = 22 + int(9*sinf(t*1.6f+i));
      Color star = mix(top,a.tone(0xe4fbff,0x85629a,0x85629a),k);
      p.span(x,y,1,star);
      if (k>25) {
        p.span(x-1,y,3,star);
        p.span(x,y-1,1,star); p.span(x,y+1,1,star);
      }
    }
  }
  bool night = a.altitude < -5.f;
  int r = max(3,p.h/9);
  int orb = horizon - nearest(horizon*clamp(.16f + fabsf(a.altitude)*.021f,.16f,.60f));
  Color glow = a.tone(0xc5ebff,0xffce78,0xfff7c4);
  Color disk = night ? rgb(0xfff6d7) : rgb(0xfffee0);
  for (int y=0; y<horizon; ++y) {
    int dy = y-orb;
    Color base = p.pixels[y*width];
    for (int i=4; i>0; --i) {
      int radius = r + (r*i*i)/8;
      if (abs(dy)>radius) continue;
      int half = int(sqrtf(float(radius*radius-dy*dy)));
      p.span(sun-half,y,2*half+1,mix(base,glow,2+(4-i)*(night?2:4)));
    }
  }
  p.disc(sun,orb,r,disk);
  if (night) {
    p.disc(sun-r/3,orb+r/4,r/4,rgb(0xe6e5d5));
    p.disc(sun+r/3,orb-r/3,r/6,rgb(0xe6e5d5));
    p.disc(sun+r/3,orb+r/2,r/9,rgb(0xe6e5d5));
  }
  Color hi = a.tone(0x3f5879,0xffcca3,0xffffee);
  Color shade = a.tone(0x233c62,0xbb6579,0xa7d7e6);
  for (int i=0; i<7; ++i) {
    float speed = (.45f + wind*.18f)*(1.f+(i%3)*.3f);
    int x = int(fmodf(i*97.f + t*speed + 80.f,680.f))-80;
    int y = horizon*(i%3==0 ? 50 : i%3==1 ? 84 : 69)/100;
    int radius = max(2,horizon*(i%3==0 ? 27 : i%3==1 ? 8 : 13)/100);
    cloud(p,x,y,radius,(i/2)%3,hi,mix(hi,shade,15),shade);
  }
  // Three distant gulls. Their wingtips move independently.
  if (!night) for (int i=0; i<3; ++i) {
    int x = 350 + i*27 + int(10*sinf(t*.22f));
    int y = horizon*(i==0 ? 47 : i==1 ? 29 : 36)/100;
    int wing = 3 + (i==1 ? p.h/35 : p.h/70);
    float slope = .22f+.36f*sinf(t*2.7f+i*2);
    for (int j=-wing; j<=wing; ++j) {
      int dy = nearest(slope*abs(j)+(j==0 ? -1.f : abs(j)==wing ? -1.f : 0.f));
      p.span(x+j,y-dy,1,rgb(0x293b55));
    }
  }
}

// Advance a sine by one column via complex multiplication. Only the initial
// phase and increment need trigonometric functions.
struct Oscillator {
  float s,c,ds,dc;
  Oscillator(float phase, float step):
    s(sinf(phase)), c(cosf(phase)), ds(sinf(step)), dc(cosf(step)) {}
  float next() {
    float old = s;
    s = s*dc+c*ds; c = c*dc-old*ds;
    return old;
  }
};

// Buoy in its own local coordinates. Transform its frame, solar panel,
// beacon, and hull as a single rigid object about the waterline.
struct Buoy {
  const Canvas &p;
  int x, y;
  float c, s;
  int px(int u, int v) const { return x+nearest(u*c-v*s); }
  int py(int u, int v) const { return y+nearest(u*s+v*c); }
  void dot(int u, int v, int r, Color color) const {
    p.disc(px(u,v),py(u,v),max(1,nearest(r*c)),color);
  }
  void line(int u, int v, int a, int b, Color color, int thickness=1) const {
    int x0 = px(u,v), y0 = py(u,v), dx = px(a,b)-x0, dy = py(a,b)-y0;
    int n = max(1,max(abs(dx),abs(dy)));
    for (int i=0; i<=n; ++i) {
      int xx = x0+dx*i/n, yy = y0+dy*i/n;
      for (int j=0; j<thickness; ++j) p.span(xx,yy+j,thickness,color);
    }
  }
  void box(int u,int v,int a,int b,Color color) const {
    // Inverse transform a small bounding box, avoiding gaps along tilted edges.
    int left=min(px(u,v),px(u,b)), right=max(px(a,v),px(a,b));
    int first=min(py(u,v),py(a,v)), last=max(py(u,b),py(a,b));
    float inv = 1/(c*c+s*s);
    for (int j=first; j<=last; ++j) {
      int l=right+1, end=left-1;
      float uu=((left-x)*c+(j-y)*s)*inv, vv=((j-y)*c-(left-x)*s)*inv;
      for (int i=left; i<=right; ++i, uu+=c*inv, vv-=s*inv) {
        if (uu>=u-.5f && uu<=a+.5f && vv>=v-.5f && vv<=b+.5f) {
          l=min(l,i); end=i;
        }
      }
      p.span(l,j,end-l+1,color);
    }
  }
  void paint(float t) const {
    const Color outline=rgb(0x172739), amber=rgb(0xe77b14), gold=rgb(0xffc21e);
    const Color lit=rgb(0xfff289), steel=rgb(0x496075), white=rgb(0xfffbe8);
    // Aerial, instrument tower, and crossed braces.
    line(-5,-57,-5,-76,outline);
    line(5,-60,6,-72,outline);
    line(1,-72,11,-72,outline);
    dot(11,-72,2,steel); dot(1,-72,2,steel);
    int thick = c>.95f ? 2 : 1;
    for (int side : {-1,1}) {
      line(side*15,-13,side*6,-59,outline,thick+2);
      line(side*15,-13,side*6,-59,gold,thick);
      line(side*6,-56,-side*10,-37,amber,thick);
    }
    box(-11,-62,11,-56,outline); box(-10,-61,10,-58,gold);
    box(-6,-61,2,-59,lit);
    box(-5,-68,4,-62,outline); box(-3,-67,2,-63,rgb(0xfc4632));
    if (fmodf(t,3.f)<.38f) {
      dot(0,-66,6,rgb(0xff8622)); dot(0,-66,4,white);
    } else dot(-1,-66,1,white);
    // Gridded photovoltaic module.
    box(-16,-43,16,-21,outline);
    box(-14,-41,14,-23,gold);
    box(-12,-39,12,-25,rgb(0x254474));
    box(-11,-38,-6,-26,rgb(0x3864a0));
    for (int i=-6; i<=6; i+=6) line(i,-39,i,-25,rgb(0x75a6bf));
    line(-12,-32,12,-32,rgb(0x75a6bf));
    // Wide drum with a bright deck lip and dark rubbing strake.
    box(-27,-14,27,7,outline); box(-30,-16,30,-9,outline);
    box(-25,-10,25,3,amber); box(-22,-9,13,0,gold);
    box(-18,-9,-12,0,lit); box(-29,-15,28,-11,gold);
    box(-28,-15,16,-14,lit); box(-27,-10,27,-8,outline);
    box(-2,-7,5,-2,outline); box(0,-6,3,-4,white);
  }
};
} // namespace

const char *light(const buoy::Reading &r, uint32_t utc) {
  return skyAt(r,utc).label;
}

void draw(uint16_t *frame, int top, int bottom, float seconds,
          const buoy::Reading &r, uint32_t utc) {
  top = max(0,top); bottom = min(272,bottom);
  if (!frame || bottom<=top) return;
  if (!isfinite(seconds)) seconds=0;
  Canvas p{frame+top*width,bottom-top};
  if (p.h<6) {
    std::fill(p.pixels,p.pixels+p.h*width,rgb(0x126382));
    return;
  }
  const Sky a = skyAt(r,utc);
  float wind = isnan(r.wind) ? 5.f : clamp(r.wind,0,35);
  float height = isnan(r.wave) ? .65f+wind*.08f : clamp(r.wave,0,20);
  float period = isnan(r.period) ? 7.f : clamp(r.period,2,60);
  float phase = tau*seconds/period;
  float amplitude = p.h*(.016f+.096f*height/(height+3.2f));
  int horizon = p.h*46/100;
  const int sun = 104;
  sky(p,a,sun,horizon,seconds,wind);

  const Color colors[] = {
    a.tone(0x345681,0xc66b72,0x499eb8), a.tone(0x253f6b,0x955574,0x34839f),
    a.tone(0x18426b,0x634774,0x167591), a.tone(0x115075,0x2d5276,0x1392a4),
    a.tone(0x0b3959,0x203c5b,0x0a6682), a.tone(0x07243d,0x132945,0x0c4867)
  };
  const Color shine = a.tone(0xbee8ff,0xffda95,0xfffee0);
  const Color foam = a.tone(0x65bfd1,0xeebbb1,0xaff8ef);
  const int levels[] = {46,50,55,62,71,87};
  const float strength[] = {0.f,.16f,.32f,.55f,1.f,.84f};
  const float frequency[] = {.1f,.115f,.077f,.056f,.038f,.031f};
  int bx = 239+nearest(amplitude*.43f*cosf(phase));
  int by = 0;
  float tilt = 0;
  float scale = p.h*.0065f;
  int half = nearest(35*scale);
  // One previous crest per column. No additional frame buffer or heap use.
  static int16_t previous[width], surface[129]; // half <= 62 for h <= 272
  for (int layer=0; layer<6; ++layer) {
    float k = frequency[layer], speed = (layer==4 ? 1.f : 2.4f-.25f*layer);
    float theta = -phase*speed + 4.8f*layer;
    int foamOffset = 35-nearest(fmodf(phase*speed/k,35.f));
    Oscillator swell(theta,k), ripple(theta*1.67f,k*2.27f), chop(phase*1.8f,k*4.1f);
    float amp = amplitude*strength[layer];
    int base = levels[layer]*p.h/100;
    Color water = colors[layer];
    Color ridge = mix(water,foam,layer==4 ? 27 : layer>2 ? 14 : 8);
    Color deep = mix(water,rgb(0x001430),8);
    Color sheen = mix(water,foam,10);
    for (int x=0; x<width; ++x) {
      float slope = amp*k*(.78f*swell.c+.61f*ripple.c+.45f*chop.c);
      float dy = .78f*swell.next()+.27f*ripple.next()+.11f*chop.next();
      int y = base + nearest(amp*dy);
      if (layer) y = max(int(previous[x])+1,y);
      y = min(y,p.h-1);
      previous[x] = y;
      if (x==bx && layer==4) { by=y; tilt=clamp(slope,-.31f,.31f); }
      if (layer==4 && abs(x-bx)<=half) surface[x-bx+half]=y;
      int end = layer==5 ? p.h : min(p.h,(levels[layer+1]*p.h/100)+int(amplitude*1.25f)+3);
      Color *pixel = p.pixels+y*width+x;
      for (int j=y; j<end; ++j,pixel+=width) {
        int d = j-y;
        *pixel = d==0 ? ridge : d==1 && layer>=3 ? sheen : d>p.h/14 ? deep : water;
      }
      if (layer>=3 && dy<-.47f && ((x+foamOffset)/5+layer)%7<4) {
        p.span(x,y,1,foam);
        if (dy<-.63f && p.h>100) p.span(x,y+1,1,foam);
        if (height>2 && dy<-.78f) {
          p.span(x,y-1,1,foam);
          if ((x+layer)%7<3) p.span(x,y-2,1,ridge);
        }
      }
    }
  }
  // Broken bands of reflected light, lengthening towards the viewer.
  for (int y=horizon+1; y<p.h; ++y) {
    unsigned seed = hash(1537+y);
    int depth = y-horizon;
    int center = sun+nearest((4.f+depth*.24f)*sinf(seconds*1.9f+(seed%209)*.13f));
    int len = 2+int((seed>>12)%18)+(p.h-y)/6;
    if (seed%4 != 0) {
      Color base = p.pixels[y*width+center];
      p.span(center-len/2,y,len,mix(base,shine,6+(seed%19)));
    }
    for (int j=0; j<4; ++j) {
      seed = hash(seed+293U);
      int x = (seed%width)+nearest(4*sinf(seconds*.8f+(seed%157)));
      Color base = p.pixels[y*width+min(width-1,max(0,x))];
      p.span(x,y,1+int((seed>>9)%9),mix(base,foam,3+(seed%7)));
    }
    if (y>by && y<by+p.h/6 && seed%3) {
      int x = bx-8 + int(seed%13);
      p.span(x,y,3+int(seed%14),mix(p.pixels[y*width+bx],rgb(0xffae3a),9));
    }
  }
  // The drum bridges the shorter ripples. Average its port and starboard
  // water levels to keep its roll in line with the longer swell.
  int beam = max(1,nearest(19*scale));
  if (half>=beam) {
    int left = surface[half-beam], right = surface[half+beam];
    tilt = clamp(tilt*.28f + .72f*(right-left)/(2*beam),-.32f,.32f);
    by = (left+2*by+right+2)/4-nearest(2*scale);
  }
  Buoy buoy{p,bx,by,scale*cosf(tilt),scale*sinf(tilt)};
  buoy.paint(seconds);
  // A moving waterline, cut against the real crest with a thin wash of foam.
  Oscillator splash(phase*3,.27f), fleck(-phase*4,.81f);
  for (int dx=-half; dx<=half; ++dx) {
    int x = bx+dx, wave = surface[dx+half];
    float froth = splash.next()+.62f*fleck.next();
    int y = wave+nearest(scale*(1.4f+froth));
    int keel = by+nearest(dx*tilt+scale*8);
    for (int j=y; j<=keel && j<previous[x]; ++j) {
      Color color = j==y ? (froth<.7f ? foam : colors[3]) :
                    j-y < 3 && froth<0 ? colors[3] : colors[4];
      p.span(x,j,1,color);
    }
    if (froth<-1.3f && abs(dx)>18*scale) p.span(x,y-2,2,foam);
  }
}
} // namespace ocean
