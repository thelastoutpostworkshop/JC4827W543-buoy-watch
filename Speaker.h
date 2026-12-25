#pragma once

namespace speaker {
void begin();
void play(unsigned volume);  // 0 mutes, 1 through 10 restart the chime.
void alert(unsigned mask,unsigned volume);  // AlertAudio::Cue bits, played in sequence.
void stop();
bool available();
bool playing();
}
