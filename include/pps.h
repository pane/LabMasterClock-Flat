
#pragma once
#include <Arduino.h>
#include "hw_pins.h"

struct EdgeData {
  volatile bool   flag = false;
  volatile uint32_t t_us = 0; // micros() timestamp
  volatile uint32_t seq = 0;
};

extern EdgeData g_pps_gps;
void pps_gps_init();
