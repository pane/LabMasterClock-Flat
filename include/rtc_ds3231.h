
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "hw_pins.h"

struct RtcTime {
  uint8_t sec, min, hour, wday, mday, mon;
  uint16_t year; // e.g., 2026
};

namespace ds3231 {
  enum class SqwRate : uint8_t { Hz1, Hz1024, Hz4096, Hz8192, Hz32768 };

  void begin();
  bool read(RtcTime& t);
  bool write(const RtcTime& t);
  bool setSqw(SqwRate rate);    // enables SQW (INTCN=0)
  bool disableSqw();            // INTCN=1 (default alarm mode)
  bool readAging(int8_t& val);  // signed 8-bit
  bool writeAging(int8_t val);

  // Helpers
  bool readReg(uint8_t reg, uint8_t& v);
  bool writeReg(uint8_t reg, uint8_t v);

  // Optional: convert RtcTime <-> Unix
  bool toUnix(const RtcTime& t, uint64_t& unix_sec);
}
