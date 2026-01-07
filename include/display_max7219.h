
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "time_core.h"
#include "hw_pins.h"

namespace maxdisp {
  void begin();
  void setBrightness(uint8_t lvl);
  void showTime(const DisplayTime& dt, FracMode mode, bool slewing);
  void force_full_refresh();   // NEW
}
