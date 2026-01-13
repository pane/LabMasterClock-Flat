
#include <Arduino.h>
#include "hw_pins.h"    // PIN_PPS_OUT = 7
#include "ppsout.h"

static volatile bool s_high = false;
static volatile uint32_t s_off_us = 0;
static uint32_t s_pulse_us = 500;  // default 0.5 ms

void ppsout_begin(uint32_t pulse_us) {
  s_pulse_us = pulse_us;
  pinMode(PIN_PPS_OUT, OUTPUT);
  digitalWrite(PIN_PPS_OUT, LOW);
}

void ppsout_onTick(uint32_t edge_us) {
  // Drive PPS OUT high exactly at the tick; schedule its off time.
  digitalWrite(PIN_PPS_OUT, HIGH);
  s_high = true;
  s_off_us = edge_us + s_pulse_us;
}

void ppsout_poll() {
  if (s_high) {
    uint32_t now = micros();
    if ((int32_t)(now - s_off_us) >= 0) {
      digitalWrite(PIN_PPS_OUT, LOW);
      s_high = false;
    }
  }
}
