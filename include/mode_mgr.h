
#pragma once
#include <Arduino.h>
#include "time_core.h"


enum class Source {
  PPS,      // or Pps
  SQW,      // or Sqw
  FREE      // or FreeRun / Free / None ...
};

enum class DiscMode : uint8_t { AUTO, FORCE_PPS, FORCE_SQW, FORCE_FREE };

void modemgr_init();
void modemgr_set_mode(DiscMode m);
DiscMode modemgr_get_mode();

DiscSource modemgr_get_active();  // NEW

// Call in loop: processes edge flags and calls timecore_tick_on_edge()
void modemgr_poll();

// Optionally set phase error when switching sources
void modemgr_note_source_switch(int32_t phi_us);

