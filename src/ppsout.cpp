
#include <Arduino.h>
#include "hw_pins.h"   // PIN_PPS_OUT = 7

void ppsout_begin() {
  pinMode(PIN_PPS_OUT, OUTPUT);
  digitalWrite(PIN_PPS_OUT, LOW);
}

void ppsout_onTick() {
  // Short visible pulse; replace with non-blocking if you prefer later
  digitalWrite(PIN_PPS_OUT, HIGH);
  delayMicroseconds(500);                // 0.5 ms pulse
  digitalWrite(PIN_PPS_OUT, LOW);
}
