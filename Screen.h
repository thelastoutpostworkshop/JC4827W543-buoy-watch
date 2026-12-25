#pragma once
#include "Feed.h"

namespace screen {
constexpr int width = 480, height = 272, seaTop = 154, seaBottom = 217;
struct View {
  Feed feed;
  int metric;
  bool automatic, detail, online;
  const char *wifi;
};
void begin(uint16_t *pixels);
void draw(const View &v);
void ocean(float seconds, float wave, float period);
void setupPage(const char *ap, const char *password, const char *hint);
} // namespace screen
