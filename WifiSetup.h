#pragma once

namespace net {
void begin();
void tick();
void requestSetup();
void cancelSetup();
bool inSetup();
const char* setupName();
const char* setupPassword();
const char* setupHint();
}
