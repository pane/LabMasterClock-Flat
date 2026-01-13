
#pragma once
#include <stdint.h>

// Call once at startup.
void ppsout_begin(uint32_t pulse_us = 500);  // default 0.5 ms PPS pulse

// Call exactly at the authoritative LMC second boundary (same moment you call tick_signal()).
void ppsout_onTick(uint32_t edge_us);

// Call regularly in your main loop (or wherever tick_poll() runs) to turn PPS OUT off at the right time.
void ppsout_poll();
