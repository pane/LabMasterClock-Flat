
#pragma once
#include <Arduino.h>
#include "hw_pins.h"
#include "pps.h"        // <-- bring in EdgeData definition

extern EdgeData g_sqw_rtc;
void sqw_rtc_init();
