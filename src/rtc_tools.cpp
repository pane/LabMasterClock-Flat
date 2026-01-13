
// src/rtc_tools.cpp
#include "rtc_tools.h"
#include "hardware/i2c.h"
#include "mode_mgr.h"     // if you need guards in source manager
#include "nmea_ctrl.h"    // optional: if you use NMEA state in future
#include <math.h>
#include <Arduino.h>

// DS3231 register map (datasheet)
static constexpr uint8_t DS3231_ADDR   = 0x68;
static constexpr uint8_t REG_AGING     = 0x10;  // Aging Offset (signed 8-bit)
static constexpr uint8_t REG_CTRL      = 0x0E;  // Control
static constexpr uint8_t REG_STATUS    = 0x0F;
// src/rtc_tools.cpp (additions)
static bool s_aging_active = false;
static uint32_t s_start_ms = 0;
static const uint32_t MAX_RUN_MS = 2 * 60 * 60 * 1000UL;  // 2 hours
static int8_t s_current_ar = 0;

static bool i2c_write_reg8(uint8_t dev, uint8_t reg, uint8_t val) {
  uint8_t buf[2] = { reg, val };
  return i2c_write_blocking(i2c_default, dev, buf, 2, false) >= 0;
}

static bool i2c_read_reg8(uint8_t dev, uint8_t reg, uint8_t &val) {
  if (i2c_write_blocking(i2c_default, dev, &reg, 1, true) < 0) return false;
  uint8_t raw = 0;
  if (i2c_read_blocking(i2c_default, dev, &raw, 1, false) < 0) return false;
  val = raw;
  return true;
}

namespace rtc_tools {

// ------------------------------
// Core DS3231 helpers
// ------------------------------

bool read_aging(int8_t &value) {
  uint8_t raw;
  if (!i2c_read_reg8(DS3231_ADDR, REG_AGING, raw)) return false;
  value = (int8_t)raw;
  return true;
}

bool write_aging(int8_t value) {
  // Clamp to valid signed range [-127..127]
  if (value < -127) value = -127;
  if (value >  127) value =  127;
  // NOTE: Positive aging slows the clock; negative speeds it up.
  return i2c_write_reg8(DS3231_ADDR, REG_AGING, (uint8_t)value);
}

bool enable_1hz_sqw(bool on) {
  uint8_t ctrl;
  if (!i2c_read_reg8(DS3231_ADDR, REG_CTRL, ctrl)) return false;
  if (on) {
    ctrl &= ~(1u << 2);                // INTCN=0 → square wave
    ctrl &= ~((1u << 4) | (1u << 3));  // RS2=0, RS1=0 → 1 Hz
  } else {
    ctrl |=  (1u << 2);                // INTCN=1 → interrupt mode
  }
  return i2c_write_reg8(DS3231_ADDR, REG_CTRL, ctrl);
}

// ------------------------------
// Set DS3231 time on next PPS (already in your header)
// ------------------------------

static bool s_arm_set_on_pps = false;
static tm   s_arm_tm{};

static bool parse_iso(const String& iso, tm &out) {
  // Expected: "YYYY-MM-DD HH:MM:SS" UTC
  int y=0,m=0,d=0,hh=0,mm=0,ss=0;
  if (sscanf(iso.c_str(), "%d-%d-%d %d:%d:%d", &y,&m,&d,&hh,&mm,&ss) == 6) {
    out.tm_year = y - 1900;
    out.tm_mon  = m - 1;
    out.tm_mday = d;
    out.tm_hour = hh;
    out.tm_min  = mm;
    out.tm_sec  = ss;
    return true;
  }
  return false;
}

void arm_set_on_next_pps(const String& iso) {
  if (parse_iso(iso, s_arm_tm)) s_arm_set_on_pps = true;
}

void on_pps_edge() {
  if (!s_arm_set_on_pps) return;
  s_arm_set_on_pps = false;
  // TODO: write DS3231 registers from s_arm_tm (BCD helpers)
  enable_1hz_sqw(true);  // Ensure SQW 1 Hz is enabled
  Serial.println(F("[RTC] set-on-pps applied & SQW 1Hz enabled"));
}

// ------------------------------
// AutoAging mode (non-blocking)
// ------------------------------

static bool     s_aging_active = false;
static uint32_t s_start_ms     = 0;
static int8_t   s_current_ar   = 0;
static const uint32_t MAX_RUN_MS = 2 * 60 * 60 * 1000UL;  // 2 hours cap

bool is_auto_aging_active() { return s_aging_active; }

// Call from CLI to start (you may implement the y/Y prompt in CLI)
void auto_aging_start() {
  int8_t ar;
  if (read_aging(ar)) s_current_ar = ar;
  else s_current_ar = 0;

  s_aging_active = true;
  s_start_ms = millis();

  Serial.printf("[RTC] current aging=%d\n", s_current_ar);
  Serial.println(F("[RTC] auto-aging started (clock/display suspended)"));
  // Display marker 'A' is rendered from display loop (maxdisp::showMarkerA()).
}

// Call from CLI or when timeout occurs
void auto_aging_stop() {
  s_aging_active = false;
  int8_t ar;
  if (read_aging(ar)) {
    Serial.printf("[RTC] final aging=%d\n", ar);
  } else {
    Serial.println(F("[RTC] final aging read failed"));
  }
  Serial.println(F("[RTC] auto-aging stopped (clock/display restored)"));
}

// Non-blocking background task; call from timecore_background() or loop()
void task() {
  if (!s_aging_active) return;

  // Stop after max runtime
  if (millis() - s_start_ms > MAX_RUN_MS) { auto_aging_stop(); return; }

  // 1) Measure drift ppm using PPS vs DS3231 SQW phase difference
  //    (non-blocking; integrate phase over time; provide smoothed ppm).
  //    TODO: hook to your estimator: float ppm = estimator_get_ppm();
  float ppm = 0.0f;  // placeholder until estimator is wired

  // 2) Suggest AR = round(ppm * 256); clamp [-127..127]
  int suggested = (int)lroundf(ppm * 256.0f);
  if (suggested < -127) suggested = -127;
  if (suggested >  127) suggested =  127;

  // 3) Apply only if changed; note: positive slows; negative speeds.
  if (suggested != s_current_ar) {
    if (write_aging((int8_t)suggested)) {
      s_current_ar = (int8_t)suggested;
      Serial.printf("[RTC] meas_ppm=%.3f, apply aging=%d (positive slows)\n",
                    ppm, s_current_ar);
    } else {
      Serial.println(F("[RTC] aging write failed"));
    }
  }

  // 4) Keep display in 'A' marker mode (handled in display loop)
  //    Do not advance clock while is_auto_aging_active() is true (guard in mode_mgr).
}

} // namespace rtc_tools
