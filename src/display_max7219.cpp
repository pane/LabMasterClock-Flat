#include "display_max7219.h"
#include <SPI.h>
#include "mode_mgr.h"  
#include "time_core.h"   // NEW: status getters

namespace {
  SPIClass& DSP_SPI = SPI;

  inline void wr(uint8_t addr, uint8_t data) {
    digitalWrite(PIN_LED_CS, LOW);
    DSP_SPI.transfer(addr);
    DSP_SPI.transfer(data);
    digitalWrite(PIN_LED_CS, HIGH);
  }

  // 7-seg encode (no-decode mode). If v is invalid, return 0 (blank segments).
  uint8_t segEncode(uint8_t v, bool dp=false) {
    static const uint8_t lut[10] = {
      0b01111110, // 0
      0b00110000, // 1
      0b01101101, // 2
      0b01111001, // 3
      0b00110011, // 4
      0b01011011, // 5
      0b01011111, // 6
      0b01110000, // 7
      0b01111111, // 8
      0b01111011  // 9
      // DP bit is added separately
    };
    uint8_t s = (v < 10) ? lut[v] : 0;  // blank when v >= 10
    if (dp) s |= 0x80;                  // add decimal point
    return s;
  }
  
  static uint8_t segLetter(char ch) {
    switch (ch) {
      case 'A': return 0b01110111; // A (A/G segments with middle)
      default:  return 0;
    }
  }

  // Delta buffer to avoid rewriting unchanged digits
  static uint8_t prev_[8];
  static bool    prev_init_ = false;

  inline void print8_delta(const uint8_t d[8]) {
    for (uint8_t i=0; i<8; ++i) {
      if (!prev_init_ || prev_[i] != d[i]) {
        wr(i+1, d[i]); // MAX7219 digits 1..8 (1=rightmost)
        prev_[i] = d[i];
      }
    }
    prev_init_ = true;
  }

  // Blink helpers
  inline bool blink_1hz() { return ((millis() / DISP_STATUS_BLINK_MS) & 1) == 1; } // default 500 ms
  inline bool blink_4hz() { return ((millis() / DISP_SLEW_BLINK_MS)   & 1) == 1; } // default 125 ms
}

// unchanged: setBrightness(), force_full_refresh(), begin() ...

void maxdisp::setBrightness(uint8_t lvl) {
  if (lvl > 15) lvl = 15;
  DSP_SPI.beginTransaction(SPISettings(10'000'000, MSBFIRST, SPI_MODE0)); //  10 MHz
  wr(0x0A, lvl);
  DSP_SPI.endTransaction();
}


// Make prev_ invalid so next frame writes all digits
void maxdisp::force_full_refresh() {
  for (uint8_t i=0; i<8; ++i) prev_[i] = 0xFF;
  prev_init_ = false;
}

void maxdisp::begin() {
  // Chip Select as GPIO
  pinMode(PIN_LED_CS, OUTPUT);
  digitalWrite(PIN_LED_CS, HIGH);
  
  // Use default SPI0 mapping on Pico: SCK=18, MOSI=19 (MISO=16 unused)
  DSP_SPI.begin();

  // Initialize chip at 5 MHz, Mode 0 (MAX7219 spec allows ~10 MHz)
  DSP_SPI.beginTransaction(SPISettings(10'000'000, MSBFIRST, SPI_MODE0));   // 10 MHz

  wr(0x0C, 0x01); // SHUTDOWN    = normal
  wr(0x0F, 0x00); // DISPLAYTEST = off
  wr(0x09, 0x00); // DECODEMODE  = no decode
  wr(0x0A, 0x04); // INTENSITY   = default
  wr(0x0B, 0x07); // SCANLIMIT   = all 8 digits

  // Clear all digits (blank = 0x0F in no-decode mode),  If you want a true blank, use 0x00
  for (uint8_t d = 1; d <= 8; ++d) wr(d, 0x00);

  // Reset delta buffer so first frame fully updates
  for (uint8_t i=0; i<8; ++i) prev_[i] = 0xFF;
  prev_init_ = true;

  DSP_SPI.endTransaction();
}

void maxdisp::showMarkerA() {
  uint8_t d[8] = {0,0,0,0,0,0, segLetter('A'), 0}; // D7 leftmost holds 'A'
  DSP_SPI.beginTransaction(SPISettings(10'000'000, MSBFIRST, SPI_MODE0));
  print8_delta(d);
  DSP_SPI.endTransaction();
}

// Show HHMMSS.f (tenths) or HHMMSS.ff (hundredths)
void maxdisp::showTime(const DisplayTime& dt, FracMode mode, bool slewing) {
  // --- time fields ---
  uint64_t sec = dt.sec;
  uint8_t S = sec % 60;
  uint8_t M = (sec / 60) % 60;
  // uint8_t H = (sec / 3600) % 100;  // decimal hours if needed
  // Hours within a day; DisplayTime::sec is expected to be seconds-of-day (UTC).
  uint8_t H = (sec / 3600) % 24;

  // fractions: tenths/hundredths
  uint8_t f10 = 0, f01 = 0;
  if (mode == FracMode::TENTHS) {
    f10 = dt.frac % 10;   // tenths
    f01 = 10;             // invalid => blank, but DP can still be lit
  } else { // HUNDREDTHS
    f10 = (dt.frac / 10) % 10;
    f01 = dt.frac % 10;
  }

   // --- final dot policy via time_core getters ---
  const bool gps_time_seen   = timecore_gps_time_seen();
  const bool gps_utc_known   = timecore_gps_utc_known();
  const bool gps_pps_locked  = timecore_gps_pps_locked();
  const bool rtc_sqw_active  = timecore_rtc_sqw_active();
  const bool freerun_active  = timecore_freerun_active();
  const bool dp_left  = (gps_time_seen && !gps_utc_known) ? blink_4hz() : false; // D7
  const bool dp_right = slewing ? blink_4hz() : false;                            // D0
  const bool dp_h = gps_pps_locked ? true : blink_1hz();  // HH: PPS locked -> solid
  const bool dp_m = rtc_sqw_active ? true : blink_1hz();  // MM: SQW -> solid
  const bool dp_s = freerun_active ? true : blink_1hz();  // SS: Free-run -> solid

  // --- assemble digits (d[0]=rightmost ... d[7]=leftmost) ---
  uint8_t d[8];


  // Fractions (two rightmost). d[0] carries rightmost DP (slewing)
  d[0] = segEncode(f01, dp_right);

  d[1] = segEncode(f10, false);

  // Seconds (S10, S01). S01 carries SS.ff separator (always ON).
  d[2] = segEncode(S % 10, dp_s);
  d[3] = segEncode(S / 10, false);

  // Minutes (M10, M01). M01 carries MM.SS separator (RTC status).
  d[4] = segEncode(M % 10, dp_m);
  d[5] = segEncode(M / 10, false);


  // Hours (H10, H01). Leftmost DP on D7 shows cold-start when needed
  d[6] = segEncode(H % 10, dp_h);
  d[7] = segEncode(H / 10, dp_left);

  // --- push to the display ---
  DSP_SPI.beginTransaction(SPISettings(10'000'000, MSBFIRST, SPI_MODE0));  // 10MHz
  print8_delta(d);
  DSP_SPI.endTransaction();

  // --- one-shot DIAG print (just once after boot) ---
  static bool diag_printed = false;
  if (!diag_printed) {
      printf("[TIME SRC] HH=%02u MM=%02u SS=%02u ff=%02u\n", H, M, S, dt.frac);
      printf("[LED BUF]  D7=%02X D6=%02X D5=%02X D4=%02X D3=%02X D2=%02X D1=%02X D0=%02X\n",
              d[7], d[6], d[5], d[4], d[3], d[2], d[1], d[0]);
      diag_printed = true;
  }

}

