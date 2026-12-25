#pragma once
#include "Screen.h"

// GT911 reports are the common input for the panel and the development test.
// Return effects to the caller so a simulated setup gesture cannot change Wi-Fi.
struct Touch {
  enum Result { None, Repaint, Setup };
  bool down = false;
  uint32_t started = 0;
  int x0 = 0, y0 = 0, x = 0, y = 0;

  static void select(screen::View &v, int index) {
    v.metric = (index + buoy::Count) % buoy::Count;
    v.detail = false;
  }

  Result update(const uint8_t *report, uint32_t now, screen::View &v, bool inSetup) {
    if (!(report[0] & 0x80)) return None;
    const int points = report[0] & 15;
    if (points == 1) {
      int px = report[2] + report[3]*256, py = report[4] + report[5]*256;
      if (px >= screen::width || py >= screen::height) { down = false; return None; }
      x = px; y = py;
      if (!down) { x0=x; y0=y; started=now; down=true; }
      return None;
    }
    bool released = down && !points;
    down = false;
    if (!released) return None;
    if (inSetup) return y >= screen::seaBottom && x > 310 ? Setup : None;
    if (abs(x-x0) >= 52 && abs(x-x0) > abs(y-y0)) {
      select(v, v.metric + (x < x0 ? 1 : -1));
    } else if (now-started >= 1200 && y0 < 60) {
      return Setup;
    } else if (y >= screen::seaBottom) {
      select(v, x / 80);
    } else if (y < 45) {
      if (v.detail) v.detail = false;
      else v.automatic = !v.automatic;
    } else if (!v.online && !v.feed.data.reporting) {
      return Setup;
    } else if (v.feed.data.best[v.metric].id[0]) {
      v.detail = !v.detail;
    }
    return Repaint;
  }
};
