#pragma once
#include "Screen.h"
namespace companion {
void begin();
// Publish only when the directory or display settings change. No socket work on the UI task.
void changed();
bool tick(screen::View &view,bool portal);
}
