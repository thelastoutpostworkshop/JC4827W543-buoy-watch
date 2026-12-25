#pragma once

#include "Timeline.h"

namespace extras {
enum class Status { Idle, Loading, Ready, Unavailable, Error };
struct Result {
  char id[12];
  bool camera;
  Status status;
  uint16_t *pixels;   // RGB565, row stride = width, NULL for history
  Timeline history;
  int width, height;  // width 480..1920, height 192 for a loaded camera
  uint32_t photoTimestamp;  // 0 if the photo has no capture timestamp
};

void begin();
void request(const char *id, bool camera);
void service();   // Call only from the network worker.
// Keep one zero-initialized Result on the main thread. A successful read
// releases its previous pixels and transfers the latest response into it.
// To discard a photo early, free(out.pixels) and set it to nullptr.
bool read(Result &out);
}  // namespace extras
