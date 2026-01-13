
#include <Arduino.h>
#include "hw_pins.h"
#include "logbuf.h"
#include "pps.h"
#include "sqw.h"
#include "rtc_ds3231.h"
#include "time_core.h"
#include "mode_mgr.h"
#include "pps_out_pio.h"
// #include "display_status_dp7.h"
#include "display_max7219.h"
#include "cmd.h"
#include "nmea.h"
#include "tick.h"
#include "lmc_state.h" // global g_frac, last_nmea_ms
#include "cli.h"
#include "ui_button.h"
#include "rtc_tools.h"
#include "nmea_ctrl.h"
#include "dut_pps.h"
#include "ui_menu.h"
#include "ppsout.h"


static uint32_t refresh_count = 0;
static uint32_t refresh_window_ms = 0;


static void printRtc(const RtcTime& t) {
  logbuf::pushf("[RTC] %04u-%02u-%02u %02u:%02u:%02u\r\n",
    t.year, t.mon, t.mday, t.hour, t.min, t.sec);
}


static void serial_now_prefix() {
  DisplayTime dt;
  timecore_get_display_time(dt, FracMode::HUNDREDTHS);
  uint32_t s = (uint32_t)(dt.sec % 86400ULL);
  uint8_t hh = s / 3600, mm = (s / 60) % 60, ss = s % 60;
  char buf[32];
  snprintf(buf, sizeof(buf), "%02u:%02u:%02u.%02u", hh, mm, ss, (uint8_t)(dt.frac % 100));
  Serial.print("[T "); Serial.print(buf); Serial.print("] ");
}


void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  Serial.ignoreFlowControl(true);
  delay(5000);
  Serial.println("This is the Lab Master Clock correcting for Auto Aging");
  cli_begin();
  unsigned long t0 = millis();
  while (!Serial && (millis() - t0) < 1500) {}

  logbuf::init();
  logbuf::push("[BOOT] Pico LMC\n");

  // GPS UART on Serial1 (UART0) at GPIO1 (RX), GPIO0 (TX)
  Serial1.setRX(1);
  Serial1.setTX(0);
  Serial1.setFIFOSize(128);      // enlarge FIFO for NMEA bursts
  Serial1.begin(9600);           // NEO-6M default

  // I2C DS3231
  Wire.setSDA(4); Wire.setSCL(5); Wire.begin();    // i2c0 pins must be set before begin() 
  ds3231::begin();
  // --- Initialize time core and mode manager BEFORE seeding from RTC ---
  timecore_init();
  modemgr_init();

  RtcTime rt;
  if (ds3231::read(rt)) {
    printRtc(rt);
    uint64_t unixs;
    if (ds3231::toUnix(rt, unixs)) {
      timecore_set_epoch(unixs, true); // rebase adopts RTC time now
      logbuf::push("[TIME] Epoch set from RTC\n");
    }
  } else {
    logbuf::push("[RTC] read failed\n");
  }
  // Enable 1Hz SQW for fallback timing
  ds3231::setSqw(ds3231::SqwRate::Hz1);     //INTCN=0, RS=00 → 1 Hz on INT/SQW 

  // Timing inputs
  pps_gps_init();
  sqw_rtc_init();

  // PPS output
  ppsout::begin();

  // Display +disp mode
  maxdisp::begin();
  maxdisp::setBrightness(4);
  g_frac = FracMode::HUNDREDTHS;
  maxdisp::force_full_refresh();

  // Commands
  cmd::begin();
    
  // LED tick: 150 ms pulse on master
  tick_init(150);  

}

static uint32_t s_last_ui_ms=0, s_last_status_ms=0;

void loop() {
  cli_task();    // serial commands

  // --- TEMP: log BOOTSEL edges for debugging ---
  static bool bootsel_prev = false;
  bool bootsel_now = BOOTSEL;          // Philhower helper
  if (bootsel_now != bootsel_prev) {
    Serial.println();
    Serial.printf("[BTN] BOOTSEL %s at %lu ms\n\n",
                  bootsel_now ? "DOWN" : "UP", (unsigned long)millis());
    bootsel_prev = bootsel_now;
  }

  // UI button (BOOTSEL) every ~20 ms
  uint32_t now = millis();
  if (now - s_last_ui_ms >= 20) {
    s_last_ui_ms = now;
    ui_task_20ms();   // <-- centralizes short/long/double-long logic
  }
  // Print a status line each second (or driven by tick)
  if (now - s_last_status_ms >= 1000) {
    s_last_status_ms = now;
    cli_print_status_line();
  }

  // Flush logs
  // logbuf::flushSerial(Serial);
  
  static uint32_t last_flush_ms = 0;
  if (millis() - last_flush_ms >= 20) {    // throttle flush
      last_flush_ms = millis();
      logbuf::flushSerial(Serial);
  }


  // ppsout_poll();
  tick_poll();     // updates LED and prints exact-tick status safely
  
  // --- NMEA read (lightweight) ---
  static char nbuf[128];
  static size_t ni = 0;
    while (Serial1.available()) {
    char c = (char)Serial1.read();

    if (c == '\n' || ni >= sizeof(nbuf)-1) {
      nbuf[ni] = 0; ni = 0;
      if (nbuf[0] == '$') {
        // Echo only the sentences we parse
        if (startsWith(nbuf, "$GPRMC") || startsWith(nbuf, "$GNRMC") ||
            startsWith(nbuf, "$GPZDA") || startsWith(nbuf, "$GNZDA")) {
       
          static bool nmea_echo = false; // toggle via CLI if you want
            if (nmea_echo) {
              serial_now_prefix();
              Serial.print("[NMEA] "); Serial.println(nbuf);
            }

          uint64_t unixs;
          if (nmea_to_unix(nbuf, unixs)) {
            // mark NMEA time reception for age/diagnostics
            last_nmea_ms = millis();
            // arm precise epoch set on the next PPS if PPS is locked and UTC known
            if (timecore_gps_pps_locked() && timecore_gps_utc_known()) {
              timecore_arm_set_epoch_on_next_pps(unixs);
              logbuf::pushf("[GPS] armed epoch=%llu on next PPS\r\n",
                            (unsigned long long)unixs);
            } else {
              logbuf::push("[GPS] UTC not yet confirmed or PPS not locked; defer epoch\n");
            }
            // optional: force redraw (harmless if time hasn't changed yet)
            maxdisp::force_full_refresh();

        }
      }    
    } else if (c >= ' ' && c <= '~') {
      nbuf[ni++] = c;
    }
  }

  // Mode manager handles edges and advances master time
  modemgr_poll();

  // On each second boundary, emit PPS output pulse
  // We can detect a boundary by watching the PPS/SQW logs or track a counter.
  // Simple approach: generate when PPS or SQW ISR consumed. Here we infer it:
  static uint64_t last_sec_shown = 0;
  DisplayTime dtsample;
  timecore_get_display_time(dtsample, g_frac);
  if (dtsample.sec != last_sec_shown) {
    // A new second boundary just occurred
    last_sec_shown = dtsample.sec;
    ppsout::onTick(); 
  }

  // Update PPS output pulse
  ppsout::poll();

  // Display update (10–20 Hz is plenty even for hundredths)
  static uint32_t last_disp = 0;
  if (millis() - last_disp >= (g_frac==FracMode::TENTHS ? 100 : 50)) {
    last_disp = millis();
    if (rtc_tools::is_auto_aging_active()) {
      // Show a simple 'A' on the leftmost digit, blank others
      maxdisp::showMarkerA();   // helper: renders 'A' on D7, blanks others
    } else {
      DisplayTime dt;
      timecore_get_display_time(dt, g_frac);
      maxdisp::showTime(dt, g_frac, timecore_is_slewing());
     
      //Diag
      refresh_count++;
      if (millis() - refresh_window_ms >= 1000) {
          Serial.printf("[DIAG] display refresh/sec = %u\n", refresh_count);
          refresh_window_ms = millis();
          refresh_count = 0;
      }

    }

    DiscSource srcActive = modemgr_get_active();
    bool edge_driven = (srcActive != DiscSource::Free);
    bool slewing = timecore_is_slewing();
    // display_status_dp7::apply(edge_driven, slewing); changed for new dot policy
   }
/*
  static uint32_t last_status = 0;
  if (millis() - last_status >= 1000) {
    last_status = millis();

  // time
  DisplayTime dt;
  timecore_get_display_time(dt, g_frac);
  uint32_t s = (uint32_t)(dt.sec % 86400ULL);
  uint8_t hh = s / 3600, mm = (s / 60) % 60, ss = s % 60;
  char tbuf[16];
  if (g_frac == FracMode::HUNDREDTHS)
    snprintf(tbuf, sizeof(tbuf), "%02u:%02u:%02u.%02u", hh, mm, ss, (uint8_t)(dt.frac % 100));
  else
    snprintf(tbuf, sizeof(tbuf), "%02u:%02u:%02u.%u",   hh, mm, ss, (uint8_t)(dt.frac % 10));

  // source + slewing
  DiscSource src = modemgr_get_active();
  const char* sname = (src==DiscSource::PPS?"PPS":src==DiscSource::SQW?"SQW":"FREE");
  bool slewing = timecore_is_slewing();

  // LAST NMEA age (seconds since last valid parse)
  int age = (last_nmea_ms==0) ? -1 : (int)((millis() - last_nmea_ms)/1000);
  Serial.print("[T "); Serial.print(tbuf); Serial.print("] ");
  Serial.print("src="); Serial.print(sname);
  Serial.print(" slewing="); Serial.print(slewing ? 1 : 0);
  Serial.print(" nmea_age="); Serial.println(age); // -1 => none yet
  
  }
 */

  // Background tasks
  timecore_background();
  cmd::poll();
}
}