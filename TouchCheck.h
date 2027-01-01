#pragma once
#include "Touch.h"
#if BUOYWATCH_RESISTIVE
#include "ResistiveTouch.h"
#endif
#include <new>
#ifdef ARDUINO
#include <Arduino.h>
#endif

// Exercise the real report decoder and RGB565 renderer without altering the
// user's current view, changing network credentials or cancelling setup.
struct TouchCheck {
  using Page = screen::Page;
  using Tab = screen::SettingsTab;
  Touch input;
#if BUOYWATCH_RESISTIVE
  Resistive::Input stylus;
#endif
  screen::View v;
  uint32_t now = 500;
  uint32_t globeRenderUs=0;
  unsigned checks = 0, failures = 0;
  bool live = false;

  void expect(bool condition) {
    ++checks;
    if (!condition) ++failures;
  }

  Touch::Result send(uint8_t status, int x=0, int y=0, bool portal=false) {
    uint8_t report[] = {status,0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8)};
#if BUOYWATCH_RESISTIVE
    // Generate nominal raw ADC readings, independent of the calibration
    // saved on the real panel. Leave malformed reports intact for the
    // decoder tests. Repeat a position to settle the median filter.
    if(status==0x81 && unsigned(x)<480 && unsigned(y)<272) {
      const Resistive::Pair raw{int16_t(3880-(3625*y+135)/271),
                                int16_t(3775-(3475*x+239)/479)};
      for(int i=0;i<3;++i) stylus.sample(raw,900,report);
    } else if(status==0x80) {
      stylus.sample({},0,report);
      stylus.sample({},0,report);
    } else if(status&0x80) stylus=Resistive::Input{};
#endif
    now += 18;
    return input.update(report,now,v,portal);
  }
  Touch::Result tap(int x,int y,bool portal=false) {
    auto press=send(0x81,x,y,portal);
    auto release=send(0x80,0,0,portal);
    return press==Touch::None ? release : press;
  }
  void swipe(int from,int to) {
    send(0x81,from,86);
    send(0); // No new report between samples, not a release.
    send(0x81,to,89);
    send(0x80);
  }
  void run(const screen::View &current, uint16_t *scratch) {
    checks=failures=0;
    globeRenderUs=0;
    input=Touch{};
#if BUOYWATCH_RESISTIVE
    stylus=Resistive::Input{};
#endif
    now=500;
    v=current;
    v.asleep=v.menuMore=v.slideShow=false;
    v.log=nullptr;
    v.page=Page::Home;
    v.settingsTab=Tab::General;
    v.options=Options{};
    v.extra=nullptr;
    v.offset=0;
    v.id[0]=0;
    v.metric=buoy::Rising;
    auto &sample=v.feed.data.best[buoy::Waves];
    live=sample.id[0]!=0 && !v.feed.cached;
    if (!scratch) { expect(false); return; }
    if (!live) {
      sample={"TEST","Touch fixture",21,-156,2,12,6,1010,24,0,1700000000,1700000000,
              240,10,{.6f,3,-2,0},{60,60,60,60}};
    }
    // Use the live directory whenever it can exercise both pages and cameras.
    // Otherwise build a small data set in external memory, retaining the real
    // wave winner if one was available. All test actions are intercepted.
    Stations *fixture=nullptr;
    if (!v.stations || !v.stations->find(sample.id) ||
        v.stations->top[buoy::Waves][9]<0 || !v.stations->cameras.count) {
      fixture=makeFixture(sample);
      if (!fixture) { expect(false); return; }
      v.stations=fixture;
      v.feed.data.reporting=fixture->count;
    }
    v.online=true;
    v.feed.status="Updated";
    screen::begin(scratch);
    home(scratch);
    details();
    map();
    lists();
    settings();
    invalid();
    sound();
    shortcuts(scratch);
    extensions();
    v.stations=nullptr;
    if (fixture) {
      fixture->~Stations();
      free(fixture);
    }
  }

private:
  static Stations *makeFixture(const buoy::Reading &sample) {
#ifdef ARDUINO
    void *raw=ps_malloc(sizeof(Stations));
#else
    void *raw=malloc(sizeof(Stations));
#endif
    if (!raw) return nullptr;
    auto *s=new(raw) Stations;
    // Nine test IDs plus the sample, kept in ID order for binary lookup.
    for (int i=0;i<9;++i) {
      auto &r=s->rows[i];
      r=sample;
      strcpy(r.id,"MOCK0");
      r.id[4]+=i;
      if (!strcmp(r.id,sample.id)) r.id[5]='X';
      r.lon=-160.f+35.f*i;
      r.lat=30.f;
      r.wave=sample.wave*(9-i)*0.1f;
    }
    int slot=9;
    while (slot && strcmp(sample.id,s->rows[slot-1].id)<0) {
      s->rows[slot]=s->rows[slot-1];
      --slot;
    }
    s->rows[slot]=sample;
    s->count=10;
    s->top[buoy::Waves][0]=slot;
    for (int i=0;i<9;++i) s->top[buoy::Waves][i+1]=i<slot?i:i+1;
    s->cameras.count=1;
    strcpy(s->cameras.ids[0],sample.id);
    s->cyclones.count=1;
    s->cyclones.fetched=sample.timestamp;
    s->cyclones.rows[0]={"TEST1","Fixture","Test system",21,-156,30,sample.timestamp};
    return s;
  }

  void back(Page destination) {
    expect(tap(40,20)==Touch::Repaint && v.page==destination);
  }
  void home(uint16_t *scratch) {
    for (int i=0; i<buoy::Count; ++i) {
      expect(tap(40+80*i,246)==Touch::Repaint && v.metric==i && v.page==Page::Home);
      screen::draw(v);
      for (int j=0;j<buoy::Count;++j) {
        int x=40+80*j;
        bool highlighted=scratch[screen::seaBottom*screen::width+x]!=
                         scratch[(screen::seaBottom+4)*screen::width+x];
        expect(highlighted==(i==j));
      }
    }
    swipe(345,80);
    expect(v.metric==buoy::Waves);
    swipe(80,345);
    expect(v.metric==buoy::Rising);
    expect(tap(40,244)==Touch::Repaint && v.metric==buoy::Waves);
    expect(tap(400,20)==Touch::Save && !v.options.automatic);
    expect(tap(400,20)==Touch::Save && v.options.automatic);
    expect(tap(320,91)==Touch::Repaint && v.page==Page::Map && v.selected());
    back(Page::Menu);
    back(Page::Home);
  }
  void details() {
    expect(tap(170,90)==Touch::Repaint && v.page==Page::Station && v.selected());
    expect(tap(60,244)==Touch::Repaint && v.page==Page::Scene);
    back(Page::Station);
    expect(tap(180,244)==Touch::Load && v.page==Page::Trend && v.graph==0);
    for (int i=0;i<4;++i)
      expect(tap(i*120+60,250)==Touch::Repaint && v.graph==i);
    swipe(345,80);
    expect(v.graph==0);
    expect(tap(435,20)==Touch::Load && v.page==Page::Trend);
    back(Page::Station);
    expect(tap(420,244)==Touch::Load && v.page==Page::Photo);
    expect(tap(435,20)==Touch::Load && v.page==Page::Photo);
    back(Page::Station);
    back(Page::Home);
    expect(tap(240,180)==Touch::Repaint && v.page==Page::Scene);
    expect(tap(240,248)==Touch::Repaint && v.page==Page::Station);
    back(Page::Home);
  }
  void map() {
    expect(tap(65,20)==Touch::Repaint && v.page==Page::Menu);
    expect(tap(110,80)==Touch::Repaint && v.page==Page::Map && !v.selected());
    expect(tap(450,250)==Touch::Repaint && v.map.zoom==1);
    send(0x81,180,110);
    expect(send(0x81,232,132)==Touch::Repaint && v.map.lon<0 && v.map.lat>0);
    expect(send(0x80)==Touch::Repaint && !v.selected());
    expect(tap(30,250)==Touch::Repaint && v.map.zoom==0);
    expect(tap(420,20)==Touch::Repaint && v.map.lon==0 && v.map.lat==0);
    const auto &r=v.feed.data.best[buoy::Waves];
    int x=0,y=0;
    expect(v.map.project(r.lat,r.lon,x,y));
    // Nearby or coincident buoys may share the winner's pixel.
    expect(tap(x,y)==Touch::Repaint && v.selected());
    expect(tap(220,250)==Touch::Repaint && v.page==Page::Station && v.selected());
    back(Page::Map);
    back(Page::Menu);
  }
  void lists() {
    expect(tap(360,80)==Touch::Repaint && v.page==Page::Top && v.listSize()==10);
    expect(tap(428,20)==Touch::Repaint && v.metric==buoy::Wind);
    swipe(80,345);
    expect(v.metric==buoy::Waves && v.offset==0);
    expect(tap(345,248)==Touch::Repaint && v.offset==5);
    expect(tap(345,248)==Touch::Repaint && v.offset==5);
    const char *sixth=v.listId(5);
    expect(tap(200,58)==Touch::Repaint && v.page==Page::Station &&
           sixth && !strcmp(v.id,sixth) && v.selected());
    expect(tap(420,20)==Touch::Save && v.options.slot(v.id)==0);
    back(Page::Top);
    expect(tap(100,248)==Touch::Repaint && v.offset==0);
    back(Page::Menu);
    expect(tap(105,155)==Touch::Repaint && v.page==Page::Saved && v.listSize()==1);
    expect(tap(200,58)==Touch::Repaint && v.page==Page::Station && sixth && !strcmp(v.id,sixth));
    expect(tap(420,20)==Touch::Save && v.options.slot(v.id)==-1);
    back(Page::Saved);
    expect(!v.listSize() && tap(200,58)==Touch::Repaint && v.page==Page::Saved);
    // Removing the only station on page two should return to page one.
    for(int i=0;i<6;++i) v.options.toggle(v.stations->rows[i].id);
    expect(tap(350,250)==Touch::Repaint && v.offset==5);
    expect(tap(180,60)==Touch::Repaint && v.page==Page::Station);
    expect(tap(420,20)==Touch::Save && v.options.count==5);
    back(Page::Saved);
    expect(v.offset==0 && v.listId(0));
    v.options=Options{};
    back(Page::Menu);
    expect(tap(360,155)==Touch::Repaint && v.page==Page::Cams);
    const char *camera=v.listId(0);
    expect(tap(200,58)==Touch::Load && v.page==Page::Photo && camera && !strcmp(v.id,camera));
    back(Page::Cams);
    back(Page::Menu);
  }
  // A single contact must not activate a control again on the next page.
  void oneAction(int x,int y,Touch::Result expected) {
    const auto press=send(0x81,x,y);
    const auto release=send(0x80);
    expect((press==expected && release==Touch::None) ||
           (press==Touch::None && release==expected));
  }
  void timeSettings() {
    const auto &o=v.options;
    constexpr uint32_t winter=1798201800U; // 2026-12-25 12:30 UTC
    constexpr uint32_t summer=1782923400U; // 2026-07-01 16:30 UTC
    char out[24]{};
    expect(tap(300,246)==Touch::Repaint && v.settingsTab==Tab::Time);
    expect(o.useUTC==0 && o.zone==0 && o.hour12==0);
    screen::clockLabel(out,winter,o);
    expect(!strcmp(out,"07:30 EST"));
    screen::clockLabel(out,summer,o);
    expect(!strcmp(out,"12:30 EDT"));
    expect(tap(235,150)==Touch::Save && o.hour12==1);
    expect(tap(235,150)==Touch::Repaint && o.hour12==1);
    screen::clockLabel(out,winter,o);
    expect(!strcmp(out,"7:30 AM EST"));
    expect(tap(390,62)==Touch::Save && o.useUTC==1);
    expect(tap(390,62)==Touch::Repaint && o.useUTC==1);
    screen::clockLabel(out,winter,o);
    expect(!strcmp(out,"12:30 PM UTC"));
    constexpr uint32_t midnight=winter-winter%86400U;
    screen::clockLabel(out,midnight,o);
    expect(!strcmp(out,"12:00 AM UTC"));
    screen::clockLabel(out,midnight+12U*3600U,o);
    expect(!strcmp(out,"12:00 PM UTC"));
    expect(tap(390,150)==Touch::Save && o.hour12==0);
    expect(tap(390,150)==Touch::Repaint && o.hour12==0);
    // Editing the preferred zone must leave an active UTC clock unchanged.
    expect(tap(430,106)==Touch::Save && o.zone==1 && o.useUTC==1);
    screen::clockLabel(out,winter,o);
    expect(!strcmp(out,"12:30 UTC"));
    expect(tap(235,62)==Touch::Save && o.useUTC==0 && o.zone==1);
    expect(tap(235,62)==Touch::Repaint && o.useUTC==0 && o.zone==1);
    expect(tap(200,106)==Touch::Save && o.zone==0 && o.useUTC==0);
    screen::clockLabel(out,winter,o);
    expect(!strcmp(out,"07:30 EST"));
  }
  void settings() {
    v.options=Options{};
    const auto &o=v.options;
    expect(tap(110,186)==Touch::Repaint && v.page==Page::Settings && v.settingsTab==Tab::General);
    expect(tap(390,62)==Touch::Save && o.units==1);
    expect(tap(390,62)==Touch::Repaint && o.units==1);
    expect(tap(235,62)==Touch::Save && o.units==0);
    expect(tap(310,106)==Touch::Save && o.windMode==1);
    expect(tap(420,106)==Touch::Save && o.windMode==2);
    expect(tap(420,106)==Touch::Repaint && o.windMode==2);
    expect(tap(205,106)==Touch::Save && o.windMode==0);
    oneAction(430,150,Touch::Save);
    expect(o.refreshMinutes()==10);
    expect(tap(200,150)==Touch::Save && o.refreshMinutes()==5);
    expect(send(0x81,380,195)==Touch::None);
    expect(send(0x80)==Touch::Setup && v.page==Page::Settings);
    expect(tap(180,246)==Touch::Repaint && v.settingsTab==Tab::Display);
    expect(tap(430,62)==Touch::Save && o.brightness==4);
    expect(tap(200,62)==Touch::Save && o.brightness==3);
    expect(tap(430,106)==Touch::Save && o.automatic && o.rotateSeconds()==60);
    expect(tap(200,106)==Touch::Save && o.automatic && o.rotateSeconds()==30);
    expect(tap(200,150)==Touch::Save && o.startMetric==buoy::Rising);
    expect(tap(430,150)==Touch::Save && o.startMetric==buoy::Waves);
    expect(tap(390,195)==Touch::Save && o.reducedMotion==1);
    expect(tap(390,195)==Touch::Repaint && o.reducedMotion==1);
    expect(tap(235,195)==Touch::Save && o.reducedMotion==0);
    timeSettings();
    expect(tap(80,246)==Touch::Repaint && v.settingsTab==Tab::General);
    back(Page::Menu);
    expect(tap(430,20)==Touch::Repaint && v.page==Page::About);
    screen::draw(v);
    back(Page::Menu);
    back(Page::Home);
    oneAction(455,20,Touch::Repaint);
    expect(v.page==Page::Settings && v.settingsTab==Tab::General && o.automatic);
    expect(tap(180,246)==Touch::Repaint && v.settingsTab==Tab::Display);
    expect(tap(430,150)==Touch::Save && o.startMetric==buoy::Wind);
    back(Page::Home);
    expect(v.metric==buoy::Waves && o.startMetric==buoy::Wind);
  }
  void sound() {
    v.options=Options{};
    v.playing=false;v.speakerReady=true;
    expect(tap(455,20)==Touch::Repaint && v.page==Page::Settings);
    expect(tap(420,245)==Touch::Repaint && v.settingsTab==Tab::Sound);
    expect(v.options.volume==3 && v.options.intro==1);
    expect(tap(430,62)==Touch::Save && v.options.volume==4);
    expect(tap(140,150)==Touch::TestSound);
    v.playing=true;
    expect(tap(140,150)==Touch::Silence);
    v.playing=false;
    for(int i=0;i<4;++i) tap(180,62);
    expect(tap(180,62)==Touch::Repaint && !v.options.volume);
    expect(tap(140,150)==Touch::Repaint);
    expect(tap(388,62)==Touch::Save && v.options.volume==10);
    expect(tap(430,62)==Touch::Repaint && v.options.volume==10);
    expect(tap(380,106)==Touch::Save && !v.options.intro);
    expect(tap(330,150)==Touch::Replay && v.page==Page::Intro);
    v.animMs=v.introStart+1200;screen::draw(v);
    expect(send(0x81,40,20)==Touch::Silence && v.page==Page::Settings);
    expect(send(0x80)==Touch::None && v.page==Page::Settings);
    expect(tap(120,194)==Touch::Repaint && v.page==Page::AlertSound);
    alertSounds();
    back(Page::Settings);
    expect(v.settingsTab==Tab::Sound);
    expect(tap(340,194)==Touch::Repaint && v.page==Page::About);
    expect(tap(425,20)==Touch::Replay && v.page==Page::Intro);
    expect(!v.finishIntro(v.introStart+screen::introDuration-1));
    expect(v.finishIntro(v.introStart+screen::introDuration) && v.page==Page::About);
    back(Page::Settings);
    expect(tap(190,106)==Touch::Save && v.options.intro==1);
    back(Page::Home);
    v.startIntro(0xffffff00U);
    expect(v.finishIntro(0xffffff00U+screen::introDuration) && v.page==Page::Home);
  }
  void alertSounds() {
    const auto &o=v.options;
    expect(!o.audible && o.quietStart==22 && o.quietEnd==7);
    expect(tap(210,62)==Touch::Save && o.audible);
    expect(tap(210,62)==Touch::Repaint && o.audible);
    expect(tap(420,106)==Touch::Save && o.quietStart==23);
    expect(tap(420,106)==Touch::Save && o.quietStart==24);
    expect(tap(420,106)==Touch::Save && !o.quietStart);
    expect(tap(190,106)==Touch::Save && o.quietStart==24);
    expect(tap(190,150)==Touch::Save && o.quietEnd==6);
    v.cue=0;
    for(int i=0;i<5;++i) {
      screen::draw(v);
      expect(tap(240,245)==Touch::TestAlert && v.cue==i);
      expect(tap(432,194)==Touch::Repaint && v.cue==(i+1)%5);
    }
    v.playing=true;
    expect(tap(240,245)==Touch::Silence);
    v.playing=false;
    v.speakerReady=false;
    expect(tap(240,245)==Touch::Repaint);
    v.speakerReady=true;
    expect(tap(395,62)==Touch::Save && !o.audible);
  }
  void shortcuts(const uint16_t *scratch) {
    v.options=Options{};
    v.metric=buoy::Waves;
    expect(tap(40,20)==Touch::Repaint && v.page==Page::Menu && !v.menuMore);
    expect(tap(60,245)==Touch::Repaint && v.page==Page::Cinema && v.overlays);
    screen::draw(v);
    expect(tap(200,140)==Touch::Repaint && !v.overlays);
    screen::draw(v);
    expect(tap(40,20)==Touch::Repaint && v.page==Page::Cinema && v.overlays);
    expect(tap(422,20)==Touch::Save && !v.options.automatic);
    expect(tap(422,20)==Touch::Save && v.options.automatic);
    swipe(345,80);
    expect(v.metric==buoy::Wind && v.overlays);
    swipe(80,345);
    expect(v.metric==buoy::Waves && v.current() && v.current()->id[0]);
    back(Page::Menu);

    expect(tap(180,245)==Touch::Repaint && v.page==Page::Globe && !v.globe.paused);
    screen::draw(v); // Warm up projection tables before timing the next frame.
    v.globe.advance(now);
    v.globe.advance(now+100);
#ifdef ARDUINO
    const uint32_t started=micros();
#endif
    screen::draw(v);
#ifdef ARDUINO
    globeRenderUs=micros()-started;
#endif
    expect(tap(425,20)==Touch::Repaint && v.globe.paused);
    expect(tap(425,20)==Touch::Repaint && !v.globe.paused);
    float lon=v.globe.lon;
    send(0x81,80,140);
    expect(send(0x81,142,140)==Touch::Repaint && v.globe.paused && v.globe.lon!=lon);
    expect(send(0x80)==Touch::Repaint && v.page==Page::Globe);
    const auto &wave=v.feed.data.best[buoy::Waves];
    v.globe.lon=wave.lon;
    int x=0,y=0;
    expect(v.globe.project(wave,x,y));
    screen::draw(v);
    expect(tap(x,y)==Touch::Repaint && v.page==Page::Station && v.id[0]);
    back(Page::Globe);
    expect(tap(370,57)==Touch::Repaint && v.page==Page::Station && !strcmp(v.id,wave.id));
    back(Page::Globe);
    back(Page::Menu);

    expect(tap(300,245)==Touch::Repaint && v.page==Page::Daily);
    daily();
    back(Page::Menu);
    expect(tap(420,245)==Touch::Repaint && v.page==Page::Web && v.options.web);
    screen::draw(v);
    if(v.dashboardUrl[0]) {
      // Compare every module of the board-generated code in the real
      // framebuffer, including four white modules around all four edges.
      bool matches=v.qr && v.qrSize>=21 && v.qrSize<=37;
      if(matches) {
        int side=v.qrSize+8,k=166/side;
        int left=378-side*k/2,top=128-side*k/2;
        for(int j=0;j<side;++j) for(int i=0;i<side;++i) {
          bool dark=i>=4 && i<side-4 && j>=4 && j<side-4 && v.qr[(j-4)*v.qrSize+i-4];
          if(scratch[(top+j*k+k/2)*480+left+i*k+k/2]!=(dark?0:0xffff)) matches=false;
        }
      }
      expect(matches);
    }
    expect(tap(380,245)==Touch::Save && !v.options.web);
    expect(tap(380,245)==Touch::Repaint && !v.options.web);
    screen::draw(v);
    expect(tap(204,245)==Touch::Save && v.options.web);
    back(Page::Menu);
    back(Page::Home);
  }
  void daily() {
    // Daily is too large for the task stack. Use a private PSRAM fixture if
    // the device has not collected a daily observation yet.
    auto *original=v.daily;
    buoy::Daily *fixture=nullptr;
    if(!original || !original->stationAt(90)) {
#ifdef ARDUINO
      void *raw=ps_malloc(sizeof(buoy::Daily));
#else
      void *raw=malloc(sizeof(buoy::Daily));
#endif
      if(!raw) {expect(false);return;}
      fixture=new(raw) buoy::Daily;
      fixture->report.rows[0].assign(v.feed.data.best[buoy::Waves],buoy::Waves,0);
      fixture->report.first=fixture->report.last=fixture->report.rows[0].time;
      fixture->report.updates=1;
      v.daily=fixture;
    }
    screen::draw(v);
    expect(tap(195,55)==Touch::Repaint && v.page==Page::Daily);
    expect(tap(195,90)==Touch::Repaint && v.page==Page::Station &&
           !strcmp(v.id,v.daily->stationAt(90)));
    back(Page::Daily);
    v.daily=original;
    if(fixture) {
      fixture->~Daily();
      free(fixture);
    }
  }
  void extensions() {
    v.options=Options{};
    v.reindex();
    v.asleep=true;
    expect(tap(455,20)==Touch::Repaint && !v.asleep && v.page==Page::Home);
    expect(tap(455,20)==Touch::Repaint && v.page==Page::Settings);
    expect(tap(430,20)==Touch::Repaint && v.page==Page::MoreSettings);
    expect(tap(430,62)==Touch::Save && v.options.region==1);
    expect(tap(184,62)==Touch::Save && !v.options.region);
    expect(tap(350,195)==Touch::Repaint && v.page==Page::Alerts);
    expect(tap(240,245)==Touch::Repaint && v.page==Page::AlertSound);
    back(Page::Alerts);
    for(int i=0;i<4;++i) {
      expect(tap(433,62+i*44)==Touch::Save && v.options.levels[i]==1);
      expect(tap(183,62+i*44)==Touch::Save && !v.options.levels[i]);
    }
    expect(tap(430,20)==Touch::Repaint && v.page==Page::Events);
    // A station opened via Settings > Alerts must not overwrite the
    // destination of the Settings back button.
    buoy::Logbook log{};
    log.count=1;
    log.events[0].assign(v.stations->rows[0],buoy::Waves,0);
    v.log=&log;
    screen::draw(v);
    expect(tap(150,90)==Touch::Repaint && v.page==Page::Station && v.selected());
    back(Page::Events);
    back(Page::Alerts);back(Page::MoreSettings);
    v.log=nullptr;
    expect(tap(240,246)==Touch::Repaint && v.moreTab==1);
    for(int i=1;i<=4;++i) {
      expect(tap(430,62)==Touch::Save && v.options.theme==i%4);
      screen::draw(v);
    }
    expect(tap(184,106)==Touch::Save && v.options.dimStart==23);
    expect(tap(430,150)==Touch::Save && v.options.dimEnd==8);
    expect(screen::dimmed(1798201800U,v.options) && !screen::dimmed(1782923400U,v.options));
    expect(tap(430,194)==Touch::Save && v.options.sleepSeconds()==30);
    expect(tap(400,246)==Touch::Repaint && v.moreTab==2);
    constexpr Page pages[]={Page::Device,Page::Network,Page::TouchTest,Page::ColorTest};
    for(int i=0;i<4;++i) {
      expect(tap(260,62+i*44)==Touch::Repaint && v.page==pages[i]);
      if(i==2) expect(tap(47,76)==Touch::Repaint && v.target==1 && !v.miss);
      if(i==3) expect(tap(300,170)==Touch::Repaint && v.color==1);
      screen::draw(v);
      back(Page::MoreSettings);
    }
    back(Page::Settings);back(Page::Home);
    expect(tap(40,20)==Touch::Repaint && v.page==Page::Menu);
    expect(tap(360,186)==Touch::Repaint && v.menuMore);
    expect(tap(120,80)==Touch::Repaint && v.page==Page::Search);
    expect(tap(168,132)==Touch::Repaint && !strcmp(v.tools.search.term,"4"));
    expect(tap(430,20)==Touch::Repaint && !v.tools.search.term[0]);
    expect(tap(150,58)==Touch::Repaint && v.page==Page::Station && v.selected());
    expect(tap(240,196)==Touch::Repaint && v.page==Page::Compare);
    expect(tap(150,58)==Touch::Repaint && v.tools.second[0] && strcmp(v.tools.second,v.id));
    screen::draw(v);
    expect(tap(430,20)==Touch::Repaint && !v.tools.second[0]);
    back(Page::Station);
    expect(tap(400,196)==Touch::Repaint && v.page==Page::Compass);
    screen::draw(v);
    back(Page::Station);back(Page::Search);back(Page::Menu);
    expect(tap(360,80)==Touch::Repaint && v.page==Page::Nearby);
    expect(tap(240,188)==Touch::Repaint && v.page==Page::Location);
    tap(284,70); tap(70,140); tap(364,70);
    expect(tap(119,246)==Touch::Save && v.page==Page::Nearby && v.options.homeSet &&
           v.options.homeLat==1 && v.options.homeLon==-2);
    expect(tap(220,90)==Touch::Repaint && v.page==Page::Station && v.selected());
    back(Page::Nearby);back(Page::Menu);
    constexpr Page tools[]={Page::StormWatch,Page::Cyclones,Page::Alerts,Page::Records};
    for(int i=0;i<4;++i) {
      expect(tap(i%2?360:120,i<2?155:235)==Touch::Repaint && v.page==tools[i]);
      screen::draw(v);
      if(i==1 && v.stations->cyclones.count) {
        expect(tap(180,90)==Touch::Repaint && v.page==Page::StormDetail && v.storm());
        screen::draw(v);
        expect(tap(180,160)==Touch::Repaint && v.page==Page::Station && v.selected());
        back(Page::StormDetail);back(Page::Cyclones);
      }
      back(Page::Menu);
    }
    back(Page::Menu);
    expect(!v.menuMore);
    expect(tap(360,155)==Touch::Repaint && v.page==Page::Cams);
    expect(tap(430,20)==Touch::Load && v.page==Page::Photo && v.slideShow);
    expect(tap(430,20)==Touch::Repaint && !v.slideShow);
    back(Page::Cams);back(Page::Menu);
    v.mapMetric=0;
    expect(tap(120,80)==Touch::Repaint && v.page==Page::Map);
    for(int i=1;i<=4;++i) expect(tap(240,20)==Touch::Repaint && v.mapMetric==i%4);
    back(Page::Menu);back(Page::Home);
    expect(tap(160,97)==Touch::Repaint && v.page==Page::Station);
    expect(tap(430,20)==Touch::Save && v.options.count==1);
    expect(tap(70,196)==Touch::Save && v.page==Page::Home && v.options.pinned[0]);
    v.advance();
    expect(v.current() && !strcmp(v.options.pinned,v.current()->id));
    tap(35,20);tap(120,155);
    expect(tap(430,20)==Touch::Save && v.page==Page::Home && v.favorites());
    v.advance();
    expect(v.current() && !strcmp(v.options.saved[0],v.current()->id));
    v.offset=16;
    v.origin=Page::StormWatch;v.page=Page::Station;
    back(Page::StormWatch);
    expect(!v.offset);
    v.offset=16;v.page=Page::StormDetail;
    back(Page::Cyclones);
    expect(!v.offset);
  }
  void invalid() {
    expect(send(0x81,75,20)==Touch::Repaint && v.page==Page::Menu);
    expect(send(0x81,360,80)==Touch::None && v.page==Page::Menu);
    expect(send(0x80)==Touch::None && v.page==Page::Menu);
    back(Page::Home);
    expect(send(0x81,115,246)==Touch::Repaint && v.metric==buoy::Wind);
    expect(send(0x80)==Touch::None && v.metric==buoy::Wind);
    expect(tap(40,246)==Touch::Repaint && v.metric==buoy::Waves);
    send(0x81,220,20);
    now+=1300;
    expect(send(0x80)==Touch::Setup);
    expect(tap(95,240,true)==Touch::None);
    expect(send(0x81,409,240,true)==Touch::Cancel);
    expect(send(0x81,424,250,false)==Touch::None);
    expect(send(0x80)==Touch::None && v.metric==buoy::Waves && v.page==Page::Home);
    expect(tap(290,213,true)==Touch::Cancel);
    expect(tap(479,271,true)==Touch::Cancel);
    expect(tap(180,140,true)==Touch::None);
    expect(tap(480,240)==Touch::None && v.metric==buoy::Waves);
    expect(tap(240,272)==Touch::None && v.metric==buoy::Waves);
    send(0x81,125,100);
    send(0x82);
    expect(send(0x80)==Touch::None && v.metric==buoy::Waves);
  }
};
