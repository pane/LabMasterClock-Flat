
#pragma once
#include <Arduino.h>

namespace logbuf {
  static constexpr size_t CAP = 2048;
  extern volatile size_t widx;
  extern size_t ridx;
  extern char buf[CAP];

  void init();
  void push(const char* s);
  void pushf(const char* fmt, ...);
  void flushSerial(HardwareSerial& S = Serial);
}
