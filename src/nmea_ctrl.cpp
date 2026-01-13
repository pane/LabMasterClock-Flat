
#include <Arduino.h>
#include "nmea_ctrl.h"
#include "nmea.h"   // nmea_to_unix()

static uint64_t s_last_utc_unix = 0;
static uint32_t s_last_utc_ms   = 0;
static int s_low_ms  = 200;
static int s_high_ms = 900;
static int s_age     = -1;
static bool s_leap_ok = false;
 namespace nmea_ctrl {
  bool on_sentence(const char* line) {
    uint64_t unix_sec;
    if (nmea_to_unix(line, unix_sec)) {
      s_last_utc_unix = unix_sec;
      s_last_utc_ms   = millis();
      s_age           = 0;               // reset age to 0 s now
      return true;
    }
    return false;
  }
  bool get_last_utc(uint64_t& utc_sec, uint32_t& rx_ms) {
    if (s_last_utc_ms == 0) return false;
    utc_sec = s_last_utc_unix;
    rx_ms   = s_last_utc_ms;
    return true;
  }

//  namespace nmea_ctrl {

  static int s_low_ms = 200;
  static int s_high_ms = 900;
  static int s_age = -1;
  static bool s_leap_ok = false;

  void set_window(int low_ms, int high_ms) {
      s_low_ms = low_ms;
      s_high_ms = high_ms;
  }

  int age() {
      return s_age; // update from your NMEA handler
  }

  bool utc_ok() {
      return s_leap_ok; // set true when leap-second table known
  }

  void print_status() {
      Serial.printf("[NMEA] window=[%d..%d]ms age=%d leap_ok=%d\n",
                    s_low_ms, s_high_ms, s_age, (int)s_leap_ok);
  }

} // namespace nmea_ctrl
