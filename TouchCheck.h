#pragma once
#include "Touch.h"

// Exercise the real report decoder and RGB565 renderer without altering the
// user's current view, changing network credentials or cancelling setup.
struct TouchCheck {
  Touch input;
  screen::View v;
  uint32_t now = 500;
  unsigned checks = 0, failures = 0;
  bool live = false;

  void expect(bool condition) {
    ++checks;
    if (!condition) ++failures;
  }

  Touch::Result send(uint8_t status, int x=0, int y=0, bool portal=false) {
    uint8_t report[] = {status,0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8)};
    now += 18;
    return input.update(report,now,v,portal);
  }
  Touch::Result tap(int x,int y,bool portal=false) {
    send(0x81,x,y,portal);
    return send(0x80,0,0,portal);
  }
  void swipe(int from,int to) {
    send(0x81,from,86);
    send(0); // No new report between samples, not a release.
    send(0x81,to,89);
    send(0x80);
  }
  void run(const screen::View &current, uint16_t *scratch) {
    v=current;
    v.detail=false;
    v.automatic=true;
    v.metric=buoy::Rising;
    auto &sample=v.feed.data.best[buoy::Waves];
    live=sample.id[0]!=0;
    if (!live) {
      // A synthetic view is used only in this test, never on the panel.
      v.feed.data.reporting=1;
      sample={"TEST","Touch fixture",21,-156,2,12,6,1010,24,0,1700000000,1700000000};
    }
    screen::begin(scratch);
    for (int i=0; i<buoy::Count; ++i) {
      expect(tap(40+80*i,246)==Touch::Repaint && v.metric==i && !v.detail);
      screen::draw(v);
      for (int j=0;j<buoy::Count;++j) {
        int x=40+80*j;
        bool highlighted=scratch[screen::seaBottom*480+x]!=scratch[(screen::seaBottom+4)*480+x];
        expect(highlighted==(i==j));
      }
    }
    swipe(345,80);
    expect(v.metric==buoy::Waves);
    swipe(80,345);
    expect(v.metric==buoy::Rising);
    tap(40,244);
    screen::draw(v);
    const auto mapPixel=scratch[42*480+244];
    expect(tap(320,91)==Touch::Repaint && v.detail);
    screen::draw(v);
    expect(scratch[42*480+244]!=mapPixel);
    tap(430,20);
    expect(!v.detail && v.automatic);
    tap(430,20);
    expect(!v.automatic);
    tap(430,20);
    expect(v.automatic);
    send(0x81,75,20);
    now+=1300;
    expect(send(0x80)==Touch::Setup);
    expect(tap(95,240,true)==Touch::None);
    expect(tap(409,240,true)==Touch::Setup);
    expect(tap(480,240)==Touch::None && v.metric==buoy::Waves);
    send(0x81,125,230);
    send(0x82);
    expect(send(0x80)==Touch::None && v.metric==buoy::Waves);
  }
};
