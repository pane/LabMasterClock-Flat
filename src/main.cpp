
#include <Arduino.h>
#include "hw_pins.h"
#include "logbuf.h"
#include "pps.h"
#include "sqw.h"
#include "rtc_ds3231.h"
#include "time_core.h"
#include "mode_mgr.h"
#include "pps_out_pio.h"
#include "display_max7219.h"
#include "cmd.h"
#include "nmea.h"

static FracMode g_frac = FracMode::TENTHS;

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
  Serial.println("PB01 printstamp");

  unsigned long t0 = millis();
  while (!Serial && (millis() - t0) < 1500) {}

  logbuf::init();
  logbuf::push("[BOOT] Pico LMC\n");

  // GPS UART on Serial1 (UART0) at GPIO1 (RX), GPIO0 (TX)
  Serial1.setRX(1);
  Serial1.setTX(0);
  Serial1.begin(9600); // typical NEO-6M
  // optional: enlarge FIFO if bursts worry you
  Serial1.setFIFOSize(128);
  Serial1.begin(9600);  // NEO-6M defaul
    

  // DS3231
   Wire.setSDA(4); Wire.setSCL(5); Wire.begin();    // i2c0 pins must be set before begin() 
   ds3231::begin();

  RtcTime rt;
  
  if (ds3231::read(rt)) {
    printRtc(rt);
    // Optional: seed epoch from RTC on boot
    uint64_t unixs;
    if (ds3231::toUnix(rt, unixs)) {
      timecore_set_epoch(unixs, true); // rebase: adopt RTC time initially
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

  // Time core + mode mgr
  timecore_init();
  modemgr_init();

  // PPS output
  ppsout::begin();

  // Display
  //SPI.setSCK(PIN_LED_SCK);    // (18);
  //SPI.setTX(PIN_LED_MOSI);    // (19);
  // SPI.begin();  // must be valid pin pair for SPI0, else panic/restart [1
  // all done below
  maxdisp::begin();
  maxdisp::setBrightness(4);

  // Commands
  cmd::begin();
}

void loop() {
  // Flush logs
  logbuf::flushSerial(Serial);
  
 
// --- NMEA read (lightweight) ---
static char nbuf[128];
static size_t ni = 0;
// Age of last successful GPS time parse
static uint32_t last_nmea_ms = 0;

while (Serial1.available()) {
  char c = (char)Serial1.read();

  if (c == '\n' || ni >= sizeof(nbuf)-1) {
    nbuf[ni] = 0; ni = 0;
    if (nbuf[0] == '$') {
      // Echo only the sentences we parse
      if (startsWith(nbuf, "$GPRMC") || startsWith(nbuf, "$GNRMC") ||
          startsWith(nbuf, "$GPZDA") || startsWith(nbuf, "$GNZDA")) {

        serial_now_prefix();
        Serial.print("[NMEA] "); Serial.println(nbuf);

        uint64_t unixs;
        if (nmea_to_unix(nbuf, unixs)) {
          timecore_set_epoch(unixs, false);  // slew or rebase inside core
          logbuf::pushf("[GPS] epoch set to %llu\r\n", (unsigned long long)unixs);

          serial_now_prefix();
          Serial.print("[GPS] epoch applied: ");
          Serial.println((unsigned long long)unixs);

          last_nmea_ms = millis();  // <-- update age marker on success

          // Force a full display redraw after any epoch change
          maxdisp::force_full_refresh();  // helper we add below
        }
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
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // heartbeat tied to seconds
  }

  // Update PPS output pulse
  ppsout::poll();

  // Display update (10–20 Hz is plenty even for hundredths)
  static uint32_t last_disp = 0;
  if (millis() - last_disp >= (g_frac==FracMode::TENTHS ? 100 : 50)) {
    last_disp = millis();
    DisplayTime dt;
    timecore_get_display_time(dt, g_frac);
    maxdisp::showTime(dt, g_frac, timecore_is_slewing());
  }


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
  static uint32_t last_nmea_ms = 0;  // updated in NMEA block below
  int age = (last_nmea_ms==0) ? -1 : (int)((millis() - last_nmea_ms)/1000);

  Serial.print("[T "); Serial.print(tbuf); Serial.print("] ");
  Serial.print("src="); Serial.print(sname);
  Serial.print(" slewing="); Serial.print(slewing ? 1 : 0);
  Serial.print(" nmea_age="); Serial.println(age); // -1 => none yet
  
}

  // Background tasks
  timecore_background();
  cmd::poll();
}
