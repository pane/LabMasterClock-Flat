
#pragma once
namespace nmea_ctrl {
  void set_window(int low_ms, int high_ms);
  int  age();               // seconds since last valid sentence inside window
  void print_status();      // window, age, leap-second gate
  bool utc_ok();            // GPS UTC is valid (leap-second updated)
}
