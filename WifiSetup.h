#pragma once

namespace net {
void begin();
void tick();
void requestSetup();  // Toggle the temporary Wi-Fi access point.
bool inSetup();
const char* setupName();
const char* setupPassword();
const char* setupHint();
}
