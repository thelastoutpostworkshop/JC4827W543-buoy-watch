#pragma once
#include "BuoyData.h"

namespace ocean {
// Draw exactly [top, bottom) of a full 480 x 272 RGB565 framebuffer.
void draw(uint16_t *frame, int top, int bottom, float seconds,
          const buoy::Reading &r, uint32_t utc);
const char *light(const buoy::Reading &r, uint32_t utc);
} // namespace ocean
