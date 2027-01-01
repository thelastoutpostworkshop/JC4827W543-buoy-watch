// Standalone host test. Includes the same raw sample and UI handlers as the R board.
#include "../ResistiveTouch.h"
#include "../Touch.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

namespace {
using Resistive::Calibration;
using Resistive::Pair;
using screen::Page;

Pair landscape(int x,int y) {
  return {int16_t(3880-(3625*y+135)/271),int16_t(3775-(3475*x+239)/479)};
}

void calibration() {
  Calibration model;
  assert(model.valid());
  assert(model.map({4095,0}).x==479 && model.map({4095,0}).y==0);
  assert(model.map({0,4095}).x==0 && model.map({0,4095}).y==271);
  for(int y=0;y<272;++y) for(int x=0;x<480;++x) {
    Pair hit=model.map(landscape(x,y));
    assert(hit.x==x && hit.y==y);
  }
  // Both axis orders, both electrode directions and a non-default span.
  for(int orientation=0;orientation<8;++orientation) {
    auto raw=[orientation](int x,int y) {
      int16_t a=int16_t(300+x*7),b=int16_t(280+y*13);
      if(orientation&1) a=4095-a;
      if(orientation&2) b=4095-b;
      return orientation&4?Pair{b,a}:Pair{a,b};
    };
    Pair corners[4];
    for(int i=0;i<4;++i) corners[i]=raw(Resistive::Targets[i].x,Resistive::Targets[i].y);
    Calibration fit;
    assert(fit.fit(corners) && fit.valid());
    Pair repeated[4]={corners[0],corners[0],corners[0],corners[0]};
    assert(!fit.fit(repeated));
    corners[2]=raw(320,180);
    assert(!fit.fit(corners));
    // Failed calibration must preserve the working map.
    for(int y=0;y<272;y+=9) for(int x=0;x<480;x+=11) {
      Pair hit=fit.map(raw(x,y));
      assert(std::abs(hit.x-x)<=1 && std::abs(hit.y-y)<=1);
    }
  }
}

void noise() {
  Resistive::Contact contact;
  const Pair raw=landscape(225,146);
  assert(!contact.sample(raw,399));
  assert(!contact.sample(raw,399));
  assert(!contact.sample({0,4095},1000));
  assert(!contact.sample(landscape(30,244),800));
  assert(!contact.sample(raw,800)); // Unrelated first sample
  assert(contact.sample({int16_t(raw.x+5),int16_t(raw.y-6)},810));
  assert(contact.sample(landscape(450,250),800));
  const Pair hit=Calibration{}.map(contact.point);
  assert(std::abs(hit.x-225)<=1 && std::abs(hit.y-146)<=1);
  assert(contact.sample({},0));
  assert(contact.sample(raw,800));
  assert(contact.sample({},0));
  assert(!contact.sample({},0));
}

static screen::View view;
void gestures() {
  Resistive::Input input;
  // The final touch of calibration must never select a dashboard control.
  uint8_t report[6]{};
  input.finger.sample(landscape(25,245),800);
  input.finger.sample(landscape(25,245),800);
  input.waitForLift=true;
  input.sample(landscape(25,245),800,report);
  assert(report[0]==0x80 && input.waitForLift);
  input.sample({},0,report);
  input.sample({},0,report);
  assert(report[0]==0x80 && !input.waitForLift);
  Touch touch;
  uint32_t now=0;
  auto poll=[&](Pair raw,int pressure,bool setup=false) {
    uint8_t report[6]={};
    input.sample(raw,pressure,report);
    assert(report[0]==0x80 || report[0]==0x81);
    now+=5;
    return touch.update(report,now,view,setup);
  };
  auto press=[&](int x,int y,bool setup=false) {
    const Pair p=landscape(x,y);
    assert(poll(p,900,setup)==Touch::None);
    return poll(p,900,setup);
  };
  auto lift=[&]() {
    assert(poll({},0)==Touch::None);
    const auto action=poll({},0);
    assert(!touch.down);
    return action;
  };
  auto tap=[&](int x,int y) {
    const auto action=press(x,y);
    assert(lift()==Touch::None);
    return action;
  };

  view.online=true;
  view.asleep=true;
  assert(tap(120,244)==Touch::Repaint && !view.asleep && view.metric==buoy::Waves);
  assert(press(120,244)==Touch::Repaint && view.metric==buoy::Wind);
  assert(poll({},0)==Touch::None && touch.down);
  assert(poll(landscape(281,244),900)==Touch::None);
  assert(lift()==Touch::None && view.metric==buoy::Wind);
  assert(press(345,90)==Touch::None);
  for(int x=340;x>=75;x-=5) assert(poll(landscape(x,90),800)==Touch::None);
  assert(lift()==Touch::Repaint && view.metric==buoy::Pressure);
  assert(press(220,18)==Touch::None);
  for(int i=0;i<250;++i) assert(poll(landscape(220+i%2,18),900)==Touch::None);
  assert(lift()==Touch::Setup);
  assert(press(479,271,true)==Touch::Cancel);
  assert(lift()==Touch::None && view.metric==buoy::Pressure);

  assert(tap(25,20)==Touch::Repaint && view.page==Page::Menu);
  assert(tap(180,248)==Touch::Repaint && view.page==Page::Globe);
  assert(press(70,140)==Touch::None);
  for(int x=75;x<170;x+=5) poll(landscape(x,140),800);
  assert(view.globe.paused);
  poll({},0);
  assert(poll({},0)==Touch::Repaint && view.page==Page::Globe);
  assert(tap(30,24)==Touch::Repaint && view.page==Page::Menu);
  assert(tap(30,24)==Touch::Repaint && view.page==Page::Home);
  assert(tap(455,20)==Touch::Repaint && view.page==Page::Settings);
  assert(tap(420,245)==Touch::Repaint && view.settingsTab==screen::SettingsTab::Sound);
  assert(tap(90,194)==Touch::Repaint && view.page==Page::AlertSound);
}
} // namespace

int main() {
  calibration();
  noise();
  gestures();
  std::puts("Resistive mapping, 8 orientations, noise, taps, swipe, hold, setup, wake and navigation passed");
}
