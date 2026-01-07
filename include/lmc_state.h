
// lmc_state.h
#pragma once
#include "time_core.h"     // for FracMode

// Last time (millis) we successfully parsed a GPS UTC from NMEA
extern uint32_t last_nmea_ms;

// Current fraction display mode (tenths/hundredths)
extern FracMode g_frac;
