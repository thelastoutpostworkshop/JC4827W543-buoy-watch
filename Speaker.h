#pragma once

namespace speaker {
void begin();
void play(unsigned volume);  // 0 mutes, 1 through 10 restart the chime.
void stop();
bool available();
bool playing();
}
