
#pragma once
#include <Arduino.h>
#include "hw_pins.h"

// Simple CPU-based 1Hz pulse aligned to tick (high for PULSE_MS)
namespace ppsout {
  void begin();
  void onTick();     // call at each second boundary
  void poll();       // call in loop to end the pulse
  void enable(bool en);
  bool enabled();
} // <-- ensure this closing brace exists
