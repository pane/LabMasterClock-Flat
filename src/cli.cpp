
#include <Arduino.h>
#include "cli.h"


#include "mode_mgr.h"             // DiscMode, modemgr_get_mode(), modemgr_get_active()
#include "time_core.h"            // timecore_get_display_time(), timecore_is_slewing()
#include "display_status_dp7.h"
#include "display_max7219.h"
#include "nmea_ctrl.h"
#include "dut_pps.h"
#include "rtc_tools.h"

static String s_line;
static bool s_cli_echo = false;  // default OFF; toggle via a CLI cmd

void cli_begin() {
  Serial.println();                      // leading blank
  Serial.println(F("=== Pico LabMasterClock III CLI ==="));
  Serial.println(F("Type 'help' + Enter for commands."));
  Serial.println();                      // trailing blank
}


static void print_help() {
  Serial.println(F("Commands:"));
  Serial.println(F(" time utc set YYYY-MM-DD HH:MM:SS"));
  Serial.println(F(" time utc get"));
  Serial.println(F(" source auto|pps|sqw|free"));
  Serial.println(F(" diag on|off"));
  Serial.println(F(" nmea window <low_ms> <high_ms>"));
  Serial.println(F(" nmea status"));
  Serial.println(F(" disp layout hhmmssff on|off"));
  Serial.println(F(" disp colon on|off"));
  Serial.println(F(" disp bright <0..15>"));
  Serial.println(F(" rtc sqw 1hz on|off"));
  Serial.println(F(" rtc aging read"));
  Serial.println(F(" rtc aging set <int8>"));
  Serial.println(F(" rtc set-on-pps YYYY-MM-DD HH:MM:SS"));
  Serial.println(F(" dut drift start|stop|status|csv on|off"));
  Serial.println(F(" sys status"));
  Serial.println(F(" echo on|off"));
}

static void handle_cmd(const String& c) {
  if (!c.length()) return;
  if (c == "help") { print_help(); return; }

if (c.startsWith("source ")) {
  String arg = c.substring(7); arg.trim();
  if      (arg == "auto") modemgr_set_mode(DiscMode::AUTO);
  else if (arg == "pps")  modemgr_set_mode(DiscMode::FORCE_PPS);
  else if (arg == "sqw")  modemgr_set_mode(DiscMode::FORCE_SQW);
  else if (arg == "free") modemgr_set_mode(DiscMode::FORCE_FREE);
  maxdisp::force_full_refresh();
  Serial.printf("[CMD] source -> %s\n", arg.c_str());
  return;
}


  if (c.startsWith("disp bright ")) {
    int val = c.substring(12).toInt();
    // maxdisp::set_intensity(constrain(val,0,15));
    maxdisp::setBrightness((uint8_t)constrain(val, 0, 15));
    Serial.printf("[CMD] disp bright -> %d\n", val);
    return;
  }

  if (c == "rtc aging read") {
    int8_t v=0;
    if (rtc_tools::read_aging(v)) Serial.printf("[RTC] aging=%d\n", v);
    else Serial.println(F("[RTC] aging read failed"));
    return;
  }

  if (c.startsWith("rtc aging set ")) {
    int val = c.substring(14).toInt();
    if (rtc_tools::write_aging((int8_t)val)) Serial.printf("[RTC] aging set -> %d\n", val);
    else Serial.println(F("[RTC] aging write failed"));
    return;
  }
  
 if (c == "rtc auto aging start") {
   rtc_tools::auto_aging_start();
   Serial.println(F("[RTC] auto-aging started (clock/display suspended)"));
   return;
 }
 if (c == "rtc auto aging stop") {
   rtc_tools::auto_aging_stop();
   Serial.println(F("[RTC] auto-aging stopped (clock/display restored)"));
   return;
 }

  if (c.startsWith("diag ")) {
    bool on = c.endsWith("on");
    display_status_dp7::set_diagnostics(on);
    Serial.printf("[CMD] diag -> %s\n", on?"on":"off");
    return;
  }


  // cli.cpp — inside handle_cmd(const String& c)
  if (c == "echo on") {
    s_cli_echo = true;
    Serial.println(F("[CLI] echo=on"));
    return;
  }
  if (c == "echo off") {
    s_cli_echo = false;
    Serial.println(F("[CLI] echo=off"));
    return;
  }


  if (c.startsWith("nmea window ")) {
    int sp = c.indexOf(' ', 12);
    int low = c.substring(12, sp).toInt();
    int high = c.substring(sp+1).toInt();
    nmea_ctrl::set_window(low, high);
    Serial.printf("[CMD] nmea window -> [%d..%d] ms\n", low, high);
    return;
  }

  if (c == "nmea status") {
    nmea_ctrl::print_status();
    return;
  }

  if (c.startsWith("rtc set-on-pps ")) {
    rtc_tools::arm_set_on_next_pps(c.substring(15)); // parse ISO-like string
    Serial.println(F("[RTC] set-on-pps armed"));
    return;
  }

  if (c.startsWith("dut drift ")) {
    String arg = c.substring(10); arg.trim();
    if      (arg == "start")  dut_pps::start();
    else if (arg == "stop")   dut_pps::stop();
    else if (arg == "status") dut_pps::print_status();
    else if (arg == "csv on") dut_pps::csv(true);
    else if (arg == "csv off")dut_pps::csv(false);
    Serial.printf("[CMD] dut drift -> %s\n", arg.c_str());
    return;
  }

  if (c == "sys status") { cli_print_status_line(); return; }

  Serial.println(F("[ERR] Unknown command. Type 'help'."));
}


void cli_task() {
  static char last_ch = 0;
  static uint32_t last_rx_ms = 0;

  while (Serial.available()) {
    char ch = (char)Serial.read();

    // (TEMP) Echo so you can see what arrives
    if (s_cli_echo) Serial.write(ch);  // echo only when requested

    // Record timing for optional idle flush
    last_rx_ms = millis();

    // Handle backspace (optional)
    if (ch == '\b' || ch == 127) {
      if (s_line.length() > 0) s_line.remove(s_line.length() - 1);
      continue;
    }

    // End-of-line on CR or LF, tolerate CRLF and LFCR + white lines spacing
    if (ch == '\r' || ch == '\n') {
      // Avoid double-trigger for CRLF/LFCR sequences
      if (!((last_ch == '\r' && ch == '\n') || (last_ch == '\n' && ch == '\r'))) {
        String c = s_line; s_line = "";
        c.trim();
        if (c.length()) {
          Serial.println();         // leading blank line for ANY command
          handle_cmd(c);            // run the command
          Serial.println();         // trailing blank line for ANY command
        }
      }
    } else {
      if (s_line.length() < 128) s_line += ch;
    }
    last_ch = ch;
  }

  // Optional: idle flush (executes if user typed something but terminal didn’t send CR/LF)
  if (s_line.length() && (millis() - last_rx_ms) > 500) {
    String c = s_line; s_line = "";
    c.trim();
    if (c.length()) {
      Serial.println();
      handle_cmd(c);
      Serial.println();
    }
  }
}

void cli_print_status_line() {
  // Get current display time from time_core
  DisplayTime dt;
  timecore_get_display_time(dt, FracMode::HUNDREDTHS);  // or use g_frac if you prefer

  // Derive H:M:S for printing
  uint32_t s = (uint32_t)(dt.sec % 86400ULL);
  uint8_t hh = s / 3600, mm = (s / 60) % 60, ss = s % 60;
  uint8_t ff = (uint8_t)(dt.frac % 100);

  // Active source text using DiscSource (None, PPS, SQW, Free)
  DiscSource active = modemgr_get_active();
  const char* src_txt =
      (active == DiscSource::PPS ? "PPS" :
       active == DiscSource::SQW ? "SQW" :
       active == DiscSource::Free ? "FREE" : "NONE");

  // Edge-driven if active is not 'Free'
  bool edge_driven = (active != DiscSource::Free);

  bool slewing = timecore_is_slewing();
  const char* dp7_txt = display_status_dp7::state_text(edge_driven, slewing); // "SOLID"/"BLINK"/"OFF"

  // DUT drift (if enabled)
  int32_t phase_us = dut_pps::phase_us();
  float   ppm      = dut_pps::ppm_estimate();

  Serial.printf("[T %02u:%02u:%02u.%02u] src=%s slewing=%d dp7=%s phase_us=%ld ppm=%.3f\n",
                hh, mm, ss, ff, src_txt, (int)slewing, dp7_txt, (long)phase_us, ppm);
}

