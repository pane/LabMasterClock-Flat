
// tick.h
#pragma once
#include <Arduino.h>

// Initialize the LED tick helper, with desired pulse length (ms)
void tick_init(uint32_t pulse_ms = 150);

// Signal that a master second tick occurred at given micros() time
void tick_signal(uint32_t edge_us);

// Poll from loop(): turns LED off when pulse elapsed and prints exact-tick one-liner
void tick_poll();
