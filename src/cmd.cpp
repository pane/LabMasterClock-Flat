
#include "cmd.h"
#include "mode_mgr.h"
#include "time_core.h"
#include "display_max7219.h"
#include "rtc_ds3231.h"
#include "lmc_state.h"  // last_nmea_ms and g_frac

static char cbuf[128];
static size_t ci = 0;

static void print_status() {
  DisplayTime dt;
  timecore_get_display_time(dt, FracMode::TENTHS); // or g_frac
  uint32_t s = (uint32_t)(dt.sec % 86400ULL);
  uint8_t hh = s/3600, mm = (s/60)%60, ss = s%60;

  DiscSource src = modemgr_get_active();
  const char* sname = (src==DiscSource::PPS?"PPS":src==DiscSource::SQW?"SQW":"FREE");
  Serial.print("status: ");
  Serial.printf("t=%02u:%02u:%02u.%u ", hh, mm, ss, (uint8_t)(dt.frac%10));
  Serial.print("src="); Serial.print(sname);
  Serial.print(" slewing="); Serial.println(timecore_is_slewing()?1:0);
}

static void print_help() {
  Serial.println("Commands:");
  Serial.println("  status");
  Serial.println("  mode auto|pps|sqw|free");
  Serial.println("  bright <0..15>");
  Serial.println("  frac 10|100");
  Serial.println("  rtc read");
  Serial.println("  rtc seed");
}

void cmd::begin() {
  // Nothing specific; ensure Serial is up in setup()
}

void cmd::poll() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r' || ci >= sizeof(cbuf)-1) {
      cbuf[ci] = 0; ci = 0;
      // Parse a line
      if (strlen(cbuf) == 0) return;
      Serial.println();  // --- blank line BEFORE any command output ---
      if (!strncmp(cbuf, "status", 6)) {
        print_status();
      } else if (!strncmp(cbuf, "help", 4) || !strncmp(cbuf, "?", 1)) {
        print_help();
      } else if (!strncmp(cbuf, "mode ", 5)) {
        const char* p = cbuf+5;
        if (!strcasecmp(p, "auto"))       modemgr_set_mode(DiscMode::AUTO);
        else if (!strcasecmp(p, "pps"))   modemgr_set_mode(DiscMode::FORCE_PPS);
        else if (!strcasecmp(p, "sqw"))   modemgr_set_mode(DiscMode::FORCE_SQW);
        else if (!strcasecmp(p, "free"))  modemgr_set_mode(DiscMode::FORCE_FREE);
        else Serial.println("err: mode");
      } else if (!strncmp(cbuf, "bright ", 7)) {
        int lvl = atoi(cbuf+7);
        if (lvl>=0 && lvl<=15) maxdisp::setBrightness((uint8_t)lvl);
        else Serial.println("err: bright 0..15");
      } else if (!strncmp(cbuf, "frac ", 5)) {
        int f = atoi(cbuf+5);
        if (f == 10) ::g_frac = FracMode::TENTHS;      // force global namespace
        else if (f == 100) ::g_frac = FracMode::HUNDREDTHS;
        else Serial.println("err: frac 10|100");
      } else if (!strncmp(cbuf, "rtc read", 8)) {
        RtcTime rt;
        if (ds3231::read(rt)) {
          Serial.printf("RTC %04u-%02u-%02u %02u:%02u:%02u\n",
            rt.year, rt.mon, rt.mday, rt.hour, rt.min, rt.sec);
        } else Serial.println("RTC read failed");
      } else if (!strncmp(cbuf, "rtc seed", 8)) {
        RtcTime rt;
        uint64_t unixs;
        if (ds3231::read(rt) && ds3231::toUnix(rt, unixs)) {
          timecore_set_epoch(unixs, true);  // force rebase from RTC
          Serial.printf("RTC seed epoch=%llu\n", (unsigned long long)unixs);
          maxdisp::force_full_refresh();
        } else Serial.println("RTC seed failed");
      } else {
        Serial.println("err: unknown; try 'help'");
      }
      Serial.println();  // --- blank line AFTER any command output ---
    } else {
      // collect printable
      if (c >= ' ' && c <= '~') cbuf[ci++] = c;
    }
  }
}
