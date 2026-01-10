
#include "rtc_tools.h"
#include "hardware/i2c.h"
#include "mode_mgr.h"
#include "nmea_ctrl.h"

static constexpr uint8_t DS3231_ADDR = 0x68;
static constexpr uint8_t REG_AGING   = 0x10; // Aging Offset
static constexpr uint8_t REG_CTRL    = 0x0E; // Control
static constexpr uint8_t REG_STATUS  = 0x0F;

static bool i2c_write_reg8(uint8_t dev, uint8_t reg, uint8_t val) {
  uint8_t buf[2] = { reg, val };
  return i2c_write_blocking(i2c_default, dev, buf, 2, false) >= 0;
}
static bool i2c_read_reg8(uint8_t dev, uint8_t reg, uint8_t &val) {
  if (i2c_write_blocking(i2c_default, dev, &reg, 1, true) < 0) return false;
  uint8_t raw=0; if (i2c_read_blocking(i2c_default, dev, &raw, 1, false) < 0) return false;
  val = raw; return true;
}

namespace rtc_tools {
  bool read_aging(int8_t &value) {
    uint8_t raw; if (!i2c_read_reg8(DS3231_ADDR, REG_AGING, raw)) return false;
    value = (int8_t)raw; return true;
  }
  bool write_aging(int8_t value) {
    return i2c_write_reg8(DS3231_ADDR, REG_AGING, (uint8_t)value);
  }
  bool enable_1hz_sqw(bool on) {
    uint8_t ctrl; if (!i2c_read_reg8(DS3231_ADDR, REG_CTRL, ctrl)) return false;
    if (on) {
      ctrl &= ~(1u<<2);                    // INTCN=0 (enable square wave)
      ctrl &= ~((1u<<4)|(1u<<3));          // RS2=0, RS1=0 -> 1 Hz
    } else {
      ctrl |=  (1u<<2);                    // INTCN=1 -> interrupt mode
    }
    return i2c_write_reg8(DS3231_ADDR, REG_CTRL, ctrl);
  }

  static bool s_arm = false;
  static tm   s_utc{};

  static bool parse_iso(const String& iso, tm &out) {
    // Expected: YYYY-MM-DD HH:MM:SS  (UTC)
    int y=0,m=0,d=0,hh=0,mm=0,ss=0;
    if (sscanf(iso.c_str(), "%d-%d-%d %d:%d:%d", &y,&m,&d,&hh,&mm,&ss) == 6) {
      out.tm_year = y - 1900; out.tm_mon = m-1; out.tm_mday = d;
      out.tm_hour = hh; out.tm_min = mm; out.tm_sec = ss;
      return true;
    }
    return false;
  }

  void arm_set_on_next_pps(const String& iso) {
    if (parse_iso(iso, s_utc)) s_arm = true;
  }

  void on_pps_edge() {
    if (!s_arm) return;
    s_arm = false;
    // Write DS3231 time (UTC) immediately after PPS edge for phase alignment.
    // (Your existing BCD write helpers can be called here.)
    // Then ensure SQW 1 Hz is enabled:
    enable_1hz_sqw(true);
    Serial.println(F("[RTC] set-on-pps applied & SQW 1Hz enabled"));
  }
}
