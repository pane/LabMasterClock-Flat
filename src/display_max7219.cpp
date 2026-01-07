
// display_max7219.cpp
#include "display_max7219.h"
#include <SPI.h>

namespace {
  SPIClass& DSP_SPI = SPI;

  inline void wr(uint8_t addr, uint8_t data) {
    // One 16-bit write per MAX7219 register: CS low, shift, CS high
    digitalWrite(PIN_LED_CS, LOW);
    DSP_SPI.transfer(addr);
    DSP_SPI.transfer(data);
    digitalWrite(PIN_LED_CS, HIGH);
  }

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
    };
    uint8_t s = (v < 10) ? lut[v] : 0;
    if (dp) s |= 0x80; // decimal point bit
    return s;
  }

  // Delta buffer to avoid rewriting unchanged digits
  static uint8_t prev_[8];
  static bool prev_init_ = false;

  inline void print8_delta(const uint8_t d[8]) {
    for (uint8_t i=0; i<8; ++i) {
      if (!prev_init_ || prev_[i] != d[i]) {
        wr(i+1, d[i]);      // MAX7219 digits 1..8 (1=rightmost)
        prev_[i] = d[i];
      }
    }
    prev_init_ = true;
  }
}

void maxdisp::setBrightness(uint8_t lvl) {
  if (lvl > 15) lvl = 15;
  DSP_SPI.beginTransaction(SPISettings(5'000'000, MSBFIRST, SPI_MODE0));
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
  DSP_SPI.beginTransaction(SPISettings(5'000'000, MSBFIRST, SPI_MODE0));

  wr(0x0C, 0x01); // SHUTDOWN    = normal
  wr(0x0F, 0x00); // DISPLAYTEST = off
  wr(0x09, 0x00); // DECODEMODE  = no decode
  wr(0x0A, 0x04); // INTENSITY   = default
  wr(0x0B, 0x07); // SCANLIMIT   = all 8 digits

  // Clear all digits (blank = 0x0F in no-decode mode)
  for (uint8_t d = 1; d <= 8; ++d) wr(d, 0x0F);

  // Reset delta buffer so first frame fully updates
  for (uint8_t i=0; i<8; ++i) prev_[i] = 0xFF;
  prev_init_ = true;

  DSP_SPI.endTransaction();
}


// Show HHMMSS.f (tenths) or HHMMSS.ff (hundredths)
void maxdisp::showTime(const DisplayTime& dt, FracMode mode, bool slewing) {
  uint64_t sec = dt.sec;
  uint8_t s = sec % 60;
  uint8_t m = (sec / 60) % 60;
  uint8_t h = (sec / 3600) % 100;

  uint8_t f1=0, f2=0;
  if (mode == FracMode::TENTHS) {
    f1 = dt.frac % 10;
  } else {
    f1 = (dt.frac / 10) % 10;
    f2 = dt.frac % 10;
  }

  uint8_t d[8] = {0};
  if (mode == FracMode::TENTHS) {
    d[0] = segEncode(f1, slewing); // rightmost DP = slewing indicator
    d[1] = 0x0F;
  } else {
    d[0] = segEncode(f2, slewing);
    d[1] = segEncode(f1, false);
  }
  d[2] = segEncode(s % 10, false);
  d[3] = segEncode(s / 10, true);  // separator
  d[4] = segEncode(m % 10, false);
  d[5] = segEncode(m / 10, true);  // separator
  d[6] = segEncode(h % 10, false);
  d[7] = segEncode(h / 10, false);

  DSP_SPI.beginTransaction(SPISettings(5'000'000, MSBFIRST, SPI_MODE0));
  print8_delta(d);
  DSP_SPI.endTransaction();
}