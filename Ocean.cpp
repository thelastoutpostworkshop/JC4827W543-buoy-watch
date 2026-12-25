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
  if (utc < 946684800U) utc = r.timestamp;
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

// The leading periodic terms from Meeus, Astronomical Algorithms, ch. 48.
// Return elongation in degrees, increasing from new through full to new.
// These terms include the varying speeds of the Moon and Earth in orbit.
float elongation(uint32_t utc) {
  if (utc < 946684800U) return NAN;
  float d = int(utc/86400U)-10957 + (utc%86400U)/86400.f - .5f;
  float D = fmodf(297.85019f + d*12.190749f,360.f);
  float M = (357.52911f + d*.9856003f)*rad;
  float m = (134.96340f + d*13.064993f)*rad;
  float v = D*rad;
  float E = D + 6.289f*sinf(m) - 2.100f*sinf(M) + 1.274f*sinf(2*v-m)
              + .658f*sinf(2*v) + .214f*sinf(2*m) + .110f*sinf(v);
  return fmodf(E+360.f,360.f);
}

// Visual cues inferred from the observation. Cloud cover and spray are
// illustrative, not measurements. Short, steep waves break more readily.
struct Weather {
  float wind, height, period, clouds, rough, spray;
  explicit Weather(const buoy::Reading &r) {
    wind = isfinite(r.wind) ? clamp(r.wind,0,35) : 5.f;
    height = isfinite(r.wave) ? clamp(r.wave,0,20) : .25f+wind*.15f;
    period = isfinite(r.period) && r.period>0 ? clamp(r.period,2,60) : 7.f;
    float breeze = clamp((wind-3)/17,0,1);
    float low = r.pressure>=800 && r.pressure<=1100 ?
                clamp((1015-r.pressure)/24,-.4f,1.f) : 0;
    clouds = clamp(.18f+.58f*breeze+.49f*low,0,1);
    float steep = clamp(14*height/(period*period),0,1);
    rough = clamp(.45f*breeze+.3f*steep+.25f*clamp(height/6,0,1),0,1);
    spray = clamp((rough-.29f)*1.6f,0,1);
  }
};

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

// The terminator is an ellipse projected onto the disk. Render the lit
// fraction of each horizontal chord, leaving earthshine on the dark side.
// This is a phase symbol, not a prediction of local moonrise or position.
void moon(const Canvas &p, int x, int y, int r, float lit, bool right) {
  const Color dark = rgb(0x253961), silver = rgb(0xfff7dc), rock = rgb(0xe1dfcf);
  const int craters[][3] = {{-r/3,r/4,r/4},{r/3,-r/3,r/6},{r/3,r/2,r/9}};
  p.disc(x,y,r+1,rgb(0x536789));
  p.disc(x,y,r,dark);
  for (int j=-r; j<=r; ++j) {
    int half = nearest(sqrtf(float(r*r-j*j)));
    int n = nearest((2*half+1)*lit);
    int left = right ? half-n+1 : -half;
    p.span(x+left,y+j,n,silver);
    if (r<7 || !n) continue;
    for (auto &spot : craters) {
      int dy = j-spot[1];
      if (abs(dy)>spot[2]) continue;
      int dx = int(sqrtf(float(spot[2]*spot[2]-dy*dy)));
      int start = max(left,spot[0]-dx);
      p.span(x+start,y+j,min(left+n,spot[0]+dx+1)-start,rock);
    }
  }
}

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

float sky(const Canvas &p, const Sky &a, int sun, int horizon, float t,
          const Weather &w, uint32_t utc, bool south) {
  int cover = nearest(w.clouds*27);
  Color top = mix(a.tone(0x060f30,0x573d83,0x207cbb),a.tone(0x081329,0x393756,0x34526b),cover);
  Color mid = mix(a.tone(0x132e5c,0xf47773,0x68c4e5),a.tone(0x1b2a49,0x916182,0x738da2),cover);
  Color edge = mix(a.tone(0x39597b,0xffcc78,0xfff2cb),a.tone(0x32405b,0xd9a37c,0xb9c7ca),cover);
  for (int y=0; y<=horizon; ++y) {
    int k = y*52/horizon;
    p.span(0,y,width,k<32 ? mix(top,mid,k) : mix(mid,edge,(k-32)*8/5));
  }
  if (a.altitude < 0) {
    for (int i=0; i<64-cover*2; ++i) {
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
  bool night = a.altitude < -6.f;
  float phase = night ? elongation(utc) : 180.f;
  float lit = .5f-.5f*cosf(phase*rad);
  int r = max(3,p.h/9);
  int orb = horizon - nearest(horizon*clamp(.16f + fabsf(a.altitude)*.021f,.16f,.60f));
  Color glow = a.tone(0xc5ebff,0xffce78,0xfff7c4);
  for (int y=0; y<horizon; ++y) {
    int dy = y-orb;
    Color base = p.pixels[y*width];
    for (int i=4; i>0; --i) {
      int radius = r + (r*i*i)/8;
      if (abs(dy)>radius) continue;
      int half = int(sqrtf(float(radius*radius-dy*dy)));
      int k = nearest((2+(4-i)*(night?2:4))*(.2f+.8f*lit)*(1-.7f*w.clouds));
      p.span(sun-half,y,2*half+1,mix(base,glow,k));
    }
  }
  if (!night) p.disc(sun,orb,r,mix(rgb(0xfffee0),edge,cover/2));
  // Drifting cloud decks. Low pressure and stronger winds bring
  // more banks into view, darken their bases and build taller clouds.
  Color hi = mix(a.tone(0x3f5879,0xffcca3,0xffffee),a.tone(0x32466a,0xeaab97,0xb5cfda),cover);
  Color shade = mix(a.tone(0x233c62,0xbb6579,0xa7d7e6),a.tone(0x121f3d,0x564367,0x425f78),cover);
  for (int i=0; i<4+nearest(10*w.clouds); ++i) {
    unsigned seed = hash(256+i);
    float speed = (.45f + w.wind*.28f)*(1.f+(i%3)*.3f+.025f*(seed&7));
    int x = int(fmodf(i*177.f + int(seed%47) + t*speed + 235.f,950.f))-235;
    int level = i%3==0 ? 44 : i%3==1 ? 82 : 66;
    int y = horizon*(level+int((seed>>9)%15)-7)/100;
    float size = i%3==0 ? .21f : i%3==1 ? .08f : .12f;
    int radius = max(2,nearest(horizon*size*(.72f+1.24f*w.clouds+.017f*((seed>>19)&15))));
    cloud(p,x,y,radius,i%3==0 ? (i/3)%3 : (i/2)%3,hi,mix(hi,shade,14+i%5),shade);
  }
  if (night) moon(p,sun,orb,r,lit,(phase<180.f)!=south);
  // Three distant gulls. Their wingtips move independently.
  if (!night && w.rough<.8f) for (int i=0; i<3; ++i) {
    int x = 350 + i*27 + int(10*sinf(t*.22f));
    int y = horizon*(i==0 ? 47 : i==1 ? 29 : 36)/100;
    int wing = 3 + (i==1 ? p.h/35 : p.h/70);
    float slope = .22f+.36f*sinf(t*2.7f+i*2);
    for (int j=-wing; j<=wing; ++j) {
      int dy = nearest(slope*abs(j)+(j==0 ? -1.f : abs(j)==wing ? -1.f : 0.f));
      p.span(x+j,y-dy,1,rgb(0x293b55));
    }
  }
  return lit*(1.f-.81f*w.clouds);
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

// Tiny ballistic arcs starting at a breaking crest. Use the animation clock
// directly so a still frame needs no simulation step or particle storage.
void spindrift(const Canvas &p, int x, int y, float t, float intensity,
               unsigned seed, Color white, Color mist) {
  int count = nearest(intensity*14);
  float extent = p.h*(.035f+.075f*intensity);
  for (int i=0; i<count; ++i) {
    seed = hash(seed+193U);
    float age = t*(1.15f+(seed&7)*.07f)+((seed>>4)&255)/256.f;
    age -= floorf(age);
    float lift = extent*(.35f+((seed>>12)&63)*.012f);
    float distance = extent*(.3f+((seed>>18)&63)*.023f);
    int dx = nearest(distance*age + int((seed>>24)&7)-4);
    int dy = nearest(4*lift*age*(1-age));
    p.span(x+dx,y-dy,(i%4==0 && p.h>110) ? 2 : 1,age<.55f ? white : mist);
  }
}

// Periodic, smooth interpolation for highlights. Avoid hundreds of trig
// calls per frame in the reflection path.
float drift(float cycle, unsigned seed) {
  float v = cycle+(seed&255)/256.f;
  v = 4*fabsf(v-floorf(v)-.5f)-1;
  return v*(1.5f-.5f*v*v);
}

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

float moonFraction(uint32_t utc) {
  return .5f-.5f*cosf(elongation(utc)*rad);
}

const char *moonPhase(uint32_t utc) {
  float phase = elongation(utc);
  if (!isfinite(phase)) return "--";
  // Give each principal phase roughly one calendar day, and name the
  // crescents and gibbous phases on the intervening days.
  if (phase<6 || phase>=354) return "New moon";
  if (phase<84) return "Waxing crescent";
  if (phase<96) return "First quarter";
  if (phase<174) return "Waxing gibbous";
  if (phase<186) return "Full moon";
  if (phase<264) return "Waning gibbous";
  if (phase<276) return "Last quarter";
  return "Waning crescent";
}

void draw(uint16_t *frame, int top, int bottom, float seconds,
          const buoy::Reading &r, uint32_t utc) {
  top = max(0,top); bottom = min(272,bottom);
  if (!frame || bottom<=top) return;
  if (!isfinite(seconds) || seconds<0 || seconds>5.e6f) seconds=0;
  Canvas p{frame+top*width,bottom-top};
  if (p.h<6) {
    std::fill(p.pixels,p.pixels+p.h*width,rgb(0x126382));
    return;
  }
  const Sky a = skyAt(r,utc);
  const Weather w(r);
  float phase = tau*seconds/w.period;
  float amplitude = p.h*(.012f+.095f*w.height/(w.height+3.2f)+.022f*w.rough);
  int horizon = p.h*46/100;
  const int sun = 104;
  float reflection = sky(p,a,sun,horizon,seconds,w,utc<946684800U ? r.timestamp : utc,r.lat<0);

  Color colors[] = {
    a.tone(0x345681,0xc66b72,0x499eb8), a.tone(0x253f6b,0x955574,0x34839f),
    a.tone(0x18426b,0x634774,0x167591), a.tone(0x115075,0x2d5276,0x1392a4),
    a.tone(0x0b3959,0x203c5b,0x0a6682), a.tone(0x07243d,0x132945,0x0c4867)
  };
  for (Color &water : colors) water=mix(water,rgb(0x142f4a),nearest(w.clouds*9));
  const Color shine = a.tone(0xbee8ff,0xffda95,0xfffee0);
  const Color foam = a.tone(0x65bfd1,0xeebbb1,0xaff8ef);
  const Color white = a.tone(0xc2e2fa,0xffefda,0xf0ffff);
  const Color mist = mix(white,colors[3],12);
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
  Color deep = colors[0];
  float swellWeight = .82f-.09f*w.rough;
  float rippleWeight = .13f+.19f*w.rough;
  float chopWeight = .026f+.15f*w.rough;
  for (int layer=0; layer<6; ++layer) {
    float k = frequency[layer], speed = (layer==4 ? 1.f : 2.4f-.25f*layer);
    float theta = -phase*speed + 4.8f*layer;
    int foamOffset = 512-nearest(fmodf(phase*speed/k,512.f));
    Oscillator swell(theta,k), ripple(theta*1.67f,k*2.27f),
               chop(phase*1.8f+seconds*w.wind*.04f,k*4.1f);
    float amp = amplitude*strength[layer];
    int base = levels[layer]*p.h/100;
    Color water = colors[layer];
    Color ridge = mix(water,foam,layer==4 ? 27 : layer>2 ? 14 : 8);
    Color shadow = mix(water,rgb(0x001430),8);
    Color sheen = mix(water,foam,10);
    float breaking = .99f-.61f*w.rough+.06f*(4-layer);
    int lastBreak = -40;
    // Draw droplets after the complete wave face, so that the adjacent
    // columns being filled cannot erase the downwind part of the arc.
    int16_t peaks[20];
    int peakCount = 0;
    float prevDy=0, before=0;
    for (int x=0; x<width; ++x) {
      if (x==bx && layer==4) {
        float slope = amp*k*(swellWeight*swell.c+2.27f*rippleWeight*ripple.c+4.1f*chopWeight*chop.c);
        tilt=clamp(slope,-.31f,.31f);
      }
      float dy = swellWeight*swell.next()+rippleWeight*ripple.next()+chopWeight*chop.next();
      int y = base + nearest(amp*dy);
      if (layer) y = max(int(previous[x])+1,y);
      y = min(y,p.h-1);
      // Fill the previous band only once its lower edge is known. This
      // avoids overdrawing the entire wave excursion on every PSRAM pass.
      if (layer) {
        int from = previous[x];
        for (int j=from+3; j<y; ++j)
          p.pixels[j*width+x] = j-from>p.h/14 ? deep : colors[layer-1];
      }
      previous[x] = y;
      if (x==bx && layer==4) by=y;
      if (layer==4 && abs(x-bx)<=half) surface[x-bx+half]=y;
      p.pixels[y*width+x] = ridge;
      if (y+1<p.h) p.pixels[(y+1)*width+x] = layer>=3 ? sheen : water;
      if (y+2<p.h) p.pixels[(y+2)*width+x] = water;
      if (layer==5) for (int j=y+3; j<p.h; ++j)
        p.pixels[j*width+x] = j-y>p.h/14 ? shadow : water;
      if (layer>=2 && w.rough>.12f && dy < -breaking) {
        unsigned seed = hash(((x+foamOffset)&511)/3+143*layer);
        float curl = (-dy-breaking)*w.rough*(layer==2 ? .4f : 1.f);
        int crest = nearest(curl*p.h*.044f);
        int lip = crest + (seed%6==0);
        for (int j=-lip; j<=min(2,crest); ++j)
          p.span(x,y+j,1,j<=0 ? ((seed&7)==0 ? foam : white) : mist);
        if (crest && seed%3==0) p.span(x,y-lip-2,1,foam);
        if (layer>=3 && w.spray>0 && prevDy<before && prevDy<=dy && x-lastBreak>24) {
          lastBreak=x;
          peaks[peakCount++]=x; // 25-pixel separation gives at most 20 peaks.
        }
      }
      before=prevDy;
      prevDy=dy;
    }
    for (int i=0; i<peakCount; ++i) {
      int x=peaks[i], y=previous[x]-nearest(w.spray*p.h*.012f);
      spindrift(p,x,y,seconds,w.spray*(layer==3 ? .5f : 1.f),
                layer*17u+hash((x+foamOffset)&480),white,mist);
    }
    deep = shadow;
  }
  // Broken bands of reflected light, lengthening towards the viewer.
  for (int y=horizon+1; y<p.h; ++y) {
    unsigned seed = hash(1537+y);
    int depth = y-horizon;
    int center = sun+nearest((4.f+depth*.24f)*drift(seconds*.3f,seed));
    int len = 2+int((seed>>12)%18)+(p.h-y)/6;
    if (seed%4 != 0 && reflection>.01f) {
      Color base = p.pixels[y*width+center];
      p.span(center-len/2,y,len,mix(base,shine,nearest(reflection*(6+(seed%19)))));
    }
    for (int j=0; j<4; ++j) {
      seed = hash(seed+293U);
      int x = (seed%width)+nearest(4*drift(seconds*.13f,seed));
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
  if (w.spray>0) {
    int side = nearest(26*scale);
    for (int dx : {-side,side}) {
      int y = surface[dx+half];
      spindrift(p,bx+dx,y,seconds,w.spray,dx<0 ? 149 : 371,white,mist);
      p.span(bx+dx-3,y,7,white);
    }
  }
}
} // namespace ocean
