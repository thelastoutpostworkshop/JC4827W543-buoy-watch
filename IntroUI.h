#pragma once
// This scene uses elapsed time, never frame counts or a network clock.
// All coordinates are in the native 480 x 272 framebuffer.
namespace sunrise {
constexpr int horizon=165,sunX=370;
float ramp(float t) {
  t=std::max(0.f,std::min(t,1.f));
  return t*t*(3-2*t);
}
Color gradient(unsigned lo,unsigned hi,int num,int den) {
  unsigned c=0;
  for(int shift=0;shift<=16;shift+=8) {
    int a=(lo>>shift)&255,b=(hi>>shift)&255;
    c|=unsigned(a+(b-a)*num/den)<<shift;
  }
  return rgb(c);
}
void sky(float t) {
  int sunY=horizon+13-int(29*ramp(t*.65f));
  for(int y=0;y<horizon;++y) {
    Color c=y<98?gradient(0x031127,0x104b68,y,98):
            y<137?gradient(0x104b68,0xcb7073,y-98,39):
                  gradient(0xcb7073,0xffb26e,y-137,28);
    rect(0,y,width,1,c);
    int dy=y-sunY;
    // A soft halo behind the sun and horizontal flecks at the horizon.
    for(int r=58;r>=22;r-=4) if(abs(dy)<r) {
      int half=int(sqrtf(r*r-dy*dy));
      rect(sunX-half,y,2*half,1,blend(c,rgb(0xffb066),1+(58-r)/4));
    }
    if(abs(dy)<21) {
      int half=int(sqrtf(441-dy*dy));
      rect(sunX-half,y,2*half,1,gradient(0xfffdd7,0xffbd68,dy+21,42));
    }
  }
  for(int i=0;i<65;++i) {
    int x=(73*i+3*i*i+19)%480, y=(97*i+13*i*i+5)%92;
    if(x>145 && y>49) continue;
    int light=6+int(3*sinf(2*t+i));
    pixel(x,y,blend(rgb(0x11334c),rgb(0xc1faff),light));
    if(i%14==0) {rect(x-2,y,5,1,rgb(0x92b8cd));rect(x,y-2,1,5,rgb(0x92b8cd));}
  }
  for(int i=0;i<28;++i) {
    int x=(107*i+int(t*(3+i%3)))%550-48,y=129+(i*13)%35;
    rect(x,y,15+(53*i)%63,i%4?1:2,blend(frame[y*width+std::max(0,std::min(479,x))],rgb(0xffd6ac),6));
  }
  // Headlands recede in successive silhouettes.
  for(int x=0;x<width;++x) {
    int d=std::min(x,width-x);
    int h=int(17-d*.12f+3*sinf(x*.073f)+1.5f*sinf(x*.19f)+sinf(x*.47f));
    if(h>0) rect(x,horizon-h,1,h,rgb(0x755979));
    h=int(13-d*.17f+2*sinf(x*.15f)+sinf(x*.42f));
    if(h>0) rect(x,horizon-h,1,h,rgb(0x173a56));
  }
  for(int i=0;i<3;++i) {
    int x=209+i*22+int(t*10), y=141-(i%2)*7;
    int lift=2+int(2*sinf(4*t+i));
    line(x-5,y-lift,x,y,rgb(0x112d45));line(x,y,x+5,y-lift,rgb(0x112d45));
  }
}
void water(float t) {
  for(int y=horizon;y<height;++y) {
    int depth=y-horizon;
    Color base=depth<16?gradient(0x4695a2,0x10536f,depth,16):
                         gradient(0x10536f,0x041428,depth-16,91);
    rect(0,y,width,1,base);
    for(int i=0;i<14;++i) {
      unsigned n=unsigned(y*199+i*1021)*2654435761u;
      int x=int((n>>8)%514)-26+int((i%2?4:-4)*t), w=3+(n%15)+depth/8;
      bool shine=abs(x-sunX)<8+int((n>>19)%32)+depth/6;
      Color c=shine?blend(rgb(0xffcd82),rgb(0xfff8cb),int(n%14)):
                   blend(base,rgb(0x7be4df),int(n%6));
      rect(x,y,w,1,blend(c,base,depth/9));
    }
  }
}
void swell(float t,int band,int baseline,int amplitude,Color c,Color rim) {
  float phase=t*(1.6f-.1f*band)+band*2.8f;
  float dx=.054f-band*.006f;
  float a=sinf(phase),b=cosf(phase),sn=sinf(dx),cs=cosf(dx);
  float u=sinf(phase*1.6f),v=cosf(phase*1.6f),s=sinf(2.2f*dx),k=cosf(2.2f*dx);
  for(int x=0;x<width;++x) {
    int y=baseline+int(amplitude*(a+.37f*u));
    constexpr int limits[]={198,215,239,259,272};
    int bottom=limits[band];
    rect(x,y,1,bottom-y,c);
    if(a+.4f*u<.6f) {
      rect(x,y,1,band>1?2:1,rim);
      if(a<-.4f) pixel(x,y+4+int(2*v),blend(c,rim,6));
    }
    // Broken highlights under the sun follow each crest.
    if(abs(x-sunX)<38 && band<4) {
      int d=abs(x-sunX);
      if(d<19+int(12*v) && b>-.6f) pixel(x,y,rgb(0xffdda0));
      if(d<27+int(7*a) && u<.68f) pixel(x,y+3,blend(c,rgb(0xffb469),10-band*2));
      if(d<12+int(9*b)) pixel(x,y+6,blend(c,rgb(0xffecd1),9-band*2));
    }
    float tmp=a*cs+b*sn;b=b*cs-a*sn;a=tmp;
    tmp=u*k+v*s;v=v*k-u*s;u=tmp;
  }
}
// A lighted navigation buoy. The tower and lantern roll about the waterline.
void beacon(float t) {
  int x=89+int(6*sinf(1.3f*t)), y=195+int(5*sinf(2.8f+1.5f*t));
  float roll=.086f*sinf(2.1f*t+.5f);
  auto mid=[&](int z){return x+int(roll*z);};
  auto bar=[&](int z,int half,int h,Color c){rect(mid(z)-half,y-z,2*half+1,h,c);};
  auto strut=[&](int left,int z1,int right,int z2,Color c){
    line(mid(z1)+left,y-z1,mid(z2)+right,y-z2,c);
  };
  const Color dark=rgb(0x06192d),steel=rgb(0x234560),lit=rgb(0xffdda0);
  const Color red=rgb(0xfa5433),white=rgb(0xfff4d1);
  for(int i=0;i<12;++i) {
    int half=52-i*2;
    rect(x-half,y+6+i,2*half,1,blend(dark,rgb(0x117187),i));
  }
  // Steel bracing and a gold right-hand rim catch the sunrise.
  for(int i=0;i<3;++i) {
    int z=33+i*21,r=23-i*4;
    strut(-r,z,r-4,z+21,steel);strut(r,z,4-r,z+21,dark);
    bar(z+21,r-1,3,dark);
    bar(z+21,r-1,1,lit);
  }
  for(int i=-2;i<=2;++i) {
    strut(24+i,33,11+i,99,i==2?lit:dark);
    strut(-24+i,33,-11+i,99,i==2?red:dark);
    strut(i,33,i,99,dark);
  }
  for(int i=-28;i<=28;i+=14) strut(i,25,i,43,dark);
  bar(44,28,2,dark);bar(36,28,1,dark);
  bar(28,37,6,dark);bar(28,37,2,lit);
  bar(24,33,6,red);
  for(int z=19;z>=-11;--z) {
    int r=std::min(41,43-abs(z-9)/2);
    Color hull=z<0?dark:z<7?white:red;
    bar(z,r,1,dark);
    bar(z,r-2,1,blend(hull,dark,5));
    rect(mid(z)-8,y-z,r+4,1,hull);
    rect(mid(z)+r-7,y-z,3,1,lit);
    if(z>0) rect(mid(z)-r+6,y-z,3,1,blend(hull,dark,9));
  }
  bar(19,43,4,dark); bar(19,43,1,white);
  for(int i=-2;i<=2;++i) disc(mid(12)+i*13,y-12,2,dark);
  bar(103,16,6,dark);bar(103,16,2,white);
  bar(110,7,8,red);bar(121,11,12,dark);
  bar(119,8,8,white);bar(125,14,5,dark);bar(128,8,4,red);
  int px=mid(115),py=y-115;
  // Four expanding wavefronts follow the four attacks of the chime.
  constexpr float pulses[]={.08f,.40f,.66f,.86f};
  for(float start:pulses) {
    float dt=t-start;
    if(dt<0 || dt>1.45f) continue;
    int radius=15+int(dt*42);
    Color color=blend(rgb(0x0b354c),rgb(0x8cfff1),14-int(9*dt));
    for(int i=-radius;i<=radius;++i) {
      int j=int(sqrtf(radius*radius-i*i));
      for(int side:{-1,1}) {
        pixel(px+i,py+side*j,color);pixel(px+side*j,py+i,color);
      }
    }
  }
  float flash=.5f+.5f*cosf(6.28f*(t-.1f)/(t<.92f?.27f:1.55f));
  int size=10+int(flash*17);
  for(int j=-size;j<=size;++j) for(int i=-size;i<=size;++i) {
    int power=14-(i*i+j*j)*14/(size*size);
    if(power>0) {
      auto &p=frame[(py+j)*width+px+i];
      p=blend(p,rgb(0xffb13d),power*power/16);
    }
  }
  rect(px-size,py,2*size,1,lit);
  disc(px,py,6,lit);disc(px,py,4,0xffff);
}
void wordmark(float t) {
  // Bilinear sampling doubles the existing bold glyphs without a second font.
  int x=307-measure(title,"BuoyWatch");
  int y=91+int(14*(1-ramp(t*1.5f)));
  int index=0;
  for(const char *p="BuoyWatch";*p;++p,++index) {
    const auto &g=glyph(title,*p);
    auto mask=[&](int i,int j) {
      if(i<0 || j<0 || i>=g.w || j>=g.h) return 0;
      int pos=j*g.w+i;
      auto a=alpha[g.offset+pos/2];
      return pos%2?a&15:a>>4;
    };
    int opacity=int(15*ramp((t-.04f*index)*3));
    Color color=index<4?rgb(0xfffcf1):rgb(0x68f7e4);
    for(int j=0;j<2*g.h;++j) for(int i=0;i<2*g.w;++i) {
      int u=i/2,v=j/2;
      int a=(mask(u,v)+mask(u+(i&1),v)+mask(u,v+(j&1))+mask(u+(i&1),v+(j&1))+2)/4;
      a=std::max(0,std::min(15,(a*3-7)/2));
      if(!a) continue;
      int dx=x+2*g.x+i,dy=y+2*g.y+j;
      if(unsigned(dx)>=width || unsigned(dy)>=height) continue;
      Color &dst=frame[dy*width+dx];
      dst=blend(dst,color,a*opacity/15);
    }
    x+=g.step*2;
  }
  if(t>.56f) {
    int a=int(15*ramp((t-.56f)*2.7f));
    center(307,119,small,"THE LAST OUTPOST WORKSHOP",blend(rgb(0x815f73),0xffff,a));
  }
}
} // namespace sunrise
void intro(const View &v) {
  using namespace sunrise;
  float t=v.options.reducedMotion?2.25f:std::min(v.animMs-v.introStart,introDuration)*.001f;
  sky(t);
  water(t);
  swell(t,0,177,3,rgb(0x196785),rgb(0xa7e2d6));
  swell(t,1,188,6,rgb(0x125070),rgb(0x71cbd3));
  beacon(t);
  swell(t,2,204,6,rgb(0x0a3e5d),rgb(0x8ce5df));
  swell(t,3,223,10,rgb(0x082b48),rgb(0x37a2b7));
  swell(t,4,245,9,rgb(0x041427),rgb(0x10798f));
  wordmark(t);
  rect(194,244,92,21,rgb(0x041427));
  disc(194,254,10,rgb(0x041427));disc(286,254,10,rgb(0x041427));
  center(240,260,small,"Tap to skip",rgb(0xd1e5ea));
  if(!v.options.reducedMotion) rect(0,270,int(t*width/3.8f),2,rgb(0x68f7e4));
  // The next screen can be either the live dashboard or the setup portal.
  // Let a foreground wave cover the view as the last note dies away.
  if(!v.options.reducedMotion && t>3.30f) {
    float cover=ramp((t-3.30f)*2);
    for(int x=0;x<width;++x) {
      int top=int(305-339*cover+14*sinf(.021f*x-t*5)+6*sinf(.042f*x-t*6));
      rect(x,top,1,height-top,rgb(0x071a2b));
      rect(x,top,1,3,rgb(0x76efde));
      rect(x,top+6,1,1,rgb(0x23758c));
    }
  }
}
