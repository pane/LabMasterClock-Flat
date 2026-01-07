
#include "cmd.h"
#include "logbuf.h"
#include "rtc_ds3231.h"
#include "pps_out_pio.h"
#include "display_max7219.h"

namespace {
  char line[96];
  uint8_t li = 0;
  FracMode g_frac = FracMode::TENTHS;

  DiscMode parseMode(const char* s) {
    if (!strcasecmp(s,"auto")) return DiscMode::AUTO;
    if (!strcasecmp(s,"pps"))  return DiscMode::FORCE_PPS;
    if (!strcasecmp(s,"rtc"))  return DiscMode::FORCE_SQW;
    if (!strcasecmp(s,"free")) return DiscMode::FORCE_FREE;
    return DiscMode::AUTO;
  }
}

void cmd::begin() {
  li = 0;
}

void cmd::poll() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n' || li >= sizeof(line)-1) {
      line[li] = 0;
      li = 0;

      // Parse command
      if (line[0] == 0) return;
      char* tok = strtok(line, " ");
      if (!tok) return;

      if (!strcasecmp(tok, "Q")) {
        logbuf::pushf("[Q] sec=%llu sub=%ld A=%ld slewing=%d mode=%d\r\n",
          (unsigned long long)g_mt.sec, (long)g_mt.sub_us, (long)timecore_get_accum_us(),
          (int)timecore_is_slewing(), (int)modemgr_get_mode());
      }
      else if (!strcasecmp(tok, "T")) {
        char* s = strtok(nullptr, " ");
        if (s) {
          uint64_t unixs = strtoull(s, nullptr, 10);
          timecore_set_epoch(unixs, false);
        }
      }
      else if (!strcasecmp(tok, "S")) {
        char* h = strtok(nullptr, " ");
        char* ccap = strtok(nullptr, " ");
        if (h) g_slew.horizon_s = (uint32_t)strtoul(h, nullptr, 10);
        if (ccap) g_slew.cap_us_per_s = (int32_t)strtol(ccap, nullptr, 10);
        logbuf::pushf("[S] horizon=%lus cap=%ldus/s\r\n",
          (unsigned long)g_slew.horizon_s, (long)g_slew.cap_us_per_s);
      }
      else if (!strcasecmp(tok, "M")) {
        char* m = strtok(nullptr, " ");
        if (m) modemgr_set_mode(parseMode(m));
      }
      else if (!strcasecmp(tok, "A")) {
        char* v = strtok(nullptr, " ");
        if (v) {
          int val = strtol(v, nullptr, 10);
          if (val < -128) val = -128;
          if (val > 127)  val = 127;
          if (ds3231::writeAging((int8_t)val)) {
            logbuf::pushf("[A] DS3231 aging set to %d\r\n", val);
          } else {
            logbuf::push("[A] write aging FAILED\r\n");
          }
        }
      }
      else if (!strcasecmp(tok, "PPSO")) {
        char* on = strtok(nullptr, " ");
        if (on) {
          bool en = (!strcasecmp(on,"on") || !strcmp(on,"1"));
          ppsout::enable(en);
          logbuf::pushf("[PPSO] %s\r\n", en?"on":"off");
        }
      }
      else if (!strcasecmp(tok, "F")) {
        char* r = strtok(nullptr, " ");
        if (r && !strcmp(r,"100")) g_frac = FracMode::HUNDREDTHS;
        else                       g_frac = FracMode::TENTHS;
        logbuf::pushf("[F] fraction=%s\r\n", g_frac==FracMode::HUNDREDTHS?"1/100":"1/10");
      }
      else if (!strcasecmp(tok, "SQW1")) { // enable 1Hz SQW
        if (ds3231::setSqw(ds3231::SqwRate::Hz1)) logbuf::push("[SQW] 1Hz enabled\r\n");
        else logbuf::push("[SQW] set failed\r\n");
      }
      else if (!strcasecmp(tok, "SQWOFF")) {
        if (ds3231::disableSqw()) logbuf::push("[SQW] disabled\r\n");
        else logbuf::push("[SQW] disable failed\r\n");
      }
      else {
        logbuf::push("[CMD] ? Unknown\r\n");
      }

      continue;
    } else {
      line[li++] = c;
    }
  }
}
