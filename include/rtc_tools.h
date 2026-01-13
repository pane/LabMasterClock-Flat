
#pragma once
#include <stdint.h>
#include <Arduino.h>

namespace rtc_tools {
  bool read_aging(int8_t &value);
  bool write_aging(int8_t value);
  bool enable_1hz_sqw(bool on);
  void arm_set_on_next_pps(const String& iso);
  void on_pps_edge(); // call from PPS ISR path when armed
  void auto_aging_start();    // CLI entry (asks for y/Y)
  void auto_aging_stop();     // stop & restore
  void task();                // background cycle (non-blocking)
  // New: AutoAging control & status
  bool is_auto_aging_active();    // for guards in mode_mgr/display
}


