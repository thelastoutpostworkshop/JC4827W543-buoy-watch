#pragma once
#include "BuoyData.h"

struct Feed {
  buoy::Snapshot data;
  const char *status;
  uint32_t fetched;
  bool fault;
};

bool startFeed();
bool readFeed(Feed &out);
