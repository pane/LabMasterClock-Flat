
#pragma once
namespace nmea_ctrl {
    // Record a raw NMEA sentence; returns true if it yielded a valid UTC second.
  bool on_sentence(const char* line);
  void set_window(int low_ms, int high_ms);
  int  age();               // seconds since last valid sentence inside window
  void print_status();      // window, age, leap-second gate
  bool utc_ok();            // GPS UTC is valid (leap-second updated)
  // Get last NMEA-derived UTC second and when it was received (ms since boot).
  bool get_last_utc(uint64_t& utc_sec, uint32_t& rx_ms);
}
