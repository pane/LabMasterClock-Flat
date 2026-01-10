
#include <Arduino.h>
#include "nmea_ctrl.h"

static int s_low_ms  = 200;
static int s_high_ms = 900;
static int s_age     = -1;
static bool s_leap_ok = false;

namespace nmea_ctrl {
  void set_window(int low_ms, int high_ms) { s_low_ms=low_ms; s_high_ms=high_ms; }
  int  age() { return s_age; }           // update from your NMEA handler
  bool utc_ok() { return s_leap_ok; }    // set true when leap-second table known
  void print_status() {
    Serial.printf("[NMEA] window=[%d..%d]ms age=%d leap_ok=%d\n", s_low_ms, s_high_ms, s_age, (int)s_leap_ok);
  }
}
