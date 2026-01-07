
// tick.cpp
#include "tick.h"
#include "time_core.h"
#include "mode_mgr.h"
#include "lmc_state.h"  // gives access to last_nmea_ms and g_frac

// Internal state
static volatile bool      g_led_on    = false;
static volatile uint32_t  g_off_us    = 0;
static uint32_t           g_pulse_us  = 150000; // default 150 ms
static volatile bool      g_print_due = false;

// Extern last NMEA success for age reporting (keep or remove if you don't track it globally)
//extern uint32_t last_nmea_ms; // define in main.cpp as needed

// --- one-liner exact-tick print (short and non-blocking) ---
static void print_one_liner() {
  DisplayTime dt;
  timecore_get_display_time(dt, FracMode::TENTHS); // or use global g_frac

  uint32_t s   = (uint32_t)(dt.sec % 86400ULL);
  uint8_t hh   = s / 3600;
  uint8_t mm   = (s / 60) % 60;
  uint8_t ss   = s % 60;
  char tbuf[16];
  // If you keep a global g_frac, use it here; otherwise tenths for now
  snprintf(tbuf, sizeof(tbuf), "%02u:%02u:%02u.%u", hh, mm, ss, (uint8_t)(dt.frac % 10));

  DiscSource src = modemgr_get_active();
  const char* sname = (src==DiscSource::PPS?"PPS":src==DiscSource::SQW?"SQW":"FREE");
  bool slewing = timecore_is_slewing();

  Serial.print("[T "); Serial.print(tbuf); Serial.print("] ");
  Serial.print("src="); Serial.print(sname);
  Serial.print(" slewing="); Serial.print(slewing ? 1 : 0);
  if (last_nmea_ms)
    Serial.print(" nmea_age="), Serial.println((millis() - last_nmea_ms)/1000);
  else
    Serial.println(" nmea_age=-1");
}

void tick_init(uint32_t pulse_ms) {
  g_pulse_us = pulse_ms * 1000U;
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
}

void tick_signal(uint32_t edge_us) {
  // Drive LED ON exactly at our tick (authoritative master clock)
  digitalWrite(LED_BUILTIN, HIGH);
  g_led_on  = true;
  g_off_us  = edge_us + g_pulse_us; // schedule LED OFF after pulse
  g_print_due = true;               // request exact-tick one-liner
}

void tick_poll() {
  // Handle LED OFF timing
  if (g_led_on) {
    uint32_t now = micros();
    if ((int32_t)(now - g_off_us) >= 0) {
      digitalWrite(LED_BUILTIN, LOW);
      g_led_on = false;
    }
  }
  // Print one-liner right after tick, outside ISR
  if (g_print_due) {
    g_print_due = false;
    print_one_liner();
  }
}
