
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "time_core.h"
#include "hw_pins.h"

// Optional: blink timing (ms)
#ifndef DISP_STATUS_BLINK_MS
#define DISP_STATUS_BLINK_MS 500   // 1 Hz status blink (GPS/RTC)
#endif
#ifndef DISP_SLEW_BLINK_MS
#define DISP_SLEW_BLINK_MS   125   // 4 Hz slewing blink
#endif

namespace maxdisp {
  void begin();
  void setBrightness(uint8_t lvl);
  void showTime(const DisplayTime& dt, FracMode mode, bool slewing);
  void force_full_refresh();   
  void showMarkerA();  // show 'A' on D7, blank others
  enum class Dp7State : uint8_t { OFF=0, SOLID=1, BLINK=2 };
  void setDp7State(Dp7State s);

}

