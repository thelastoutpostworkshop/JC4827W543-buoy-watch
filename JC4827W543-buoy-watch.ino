// BuoyWatch | JC4827W543C (GT911) and JC4827W543R (XPT2046)
#include "Watch.h"

void setup() {
  watch::begin();
}

void loop() {
  watch::tick();
}
