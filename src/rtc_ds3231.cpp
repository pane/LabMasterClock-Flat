
#include "rtc_ds3231.h"

static uint8_t bcd2(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t to_bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

void ds3231::begin() {
  Wire.setSDA(PIN_I2C_SDA);
  Wire.setSCL(PIN_I2C_SCL);
  Wire.begin();
}

bool ds3231::read(RtcTime& t) {
  Wire.beginTransmission(0x68);
  Wire.write(0x00);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(0x68, 7) != 7) return false;
  uint8_t s = Wire.read();
  uint8_t m = Wire.read();
  uint8_t h = Wire.read();
  uint8_t wd = Wire.read();
  uint8_t d = Wire.read();
  uint8_t mo = Wire.read();
  uint8_t y = Wire.read();
  t.sec  = bcd2(s & 0x7F);
  t.min  = bcd2(m & 0x7F);
  t.hour = bcd2(h & 0x3F);
  t.wday = wd & 0x07;
  t.mday = bcd2(d & 0x3F);
  t.mon  = bcd2(mo & 0x1F);
  t.year = 2000 + bcd2(y);
  return true;
}

bool ds3231::write(const RtcTime& t) {
  Wire.beginTransmission(0x68);
  Wire.write(0x00);
  Wire.write(to_bcd(t.sec));
  Wire.write(to_bcd(t.min));
  Wire.write(to_bcd(t.hour));
  Wire.write(t.wday & 0x07);
  Wire.write(to_bcd(t.mday));
  Wire.write(to_bcd(t.mon));
  Wire.write(to_bcd(t.year % 100));
  return Wire.endTransmission() == 0;
}

bool ds3231::readReg(uint8_t reg, uint8_t& v) {
  Wire.beginTransmission(0x68);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(0x68, 1) != 1) return false;
  v = Wire.read();
  return true;
}

bool ds3231::writeReg(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(0x68);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

// Control reg 0x0E: [EOSC,BBSQW,CONV,RS2,RS1,INTCN,A2IE,A1IE]
// SQW enabled when INTCN=0; rate via RS1/RS2 (1Hz=00, 1.024k=01, 4.096k=10, 8.192k=11)
// Many DS3231 variants also allow 32kHz on a separate pin; stick to SQW here.
bool ds3231::setSqw(SqwRate rate) {
  uint8_t ctrl;
  if (!readReg(0x0E, ctrl)) return false;
  ctrl &= ~0b00011110; // clear BBSQW,CONV,RS2,RS1,INTCN
  // INTCN=0 (use SQW)
  uint8_t rs = 0;
  switch (rate) {
    case SqwRate::Hz1:    rs = 0b00; break;
    case SqwRate::Hz1024: rs = 0b01; break;
    case SqwRate::Hz4096: rs = 0b10; break;
    case SqwRate::Hz8192: rs = 0b11; break;
    case SqwRate::Hz32768: /* not via SQW bits; ignore */ rs = 0b00; break;
  }
  ctrl |= (rs << 3); // RS2:RS1 at bits 4:3
  // Ensure INTCN=0
  // (bit2 is INTCN; 0 means enable SQW)
  // BBSQW left at 0 (battery-backed SQW disabled by default)
  return writeReg(0x0E, ctrl);
}

bool ds3231::disableSqw() {
  uint8_t ctrl;
  if (!readReg(0x0E, ctrl)) return false;
  ctrl |= (1 << 2); // INTCN=1 (disable SQW)
  return writeReg(0x0E, ctrl);
}

bool ds3231::readAging(int8_t& val) {
  uint8_t r;
  if (!readReg(0x10, r)) return false;
  val = (int8_t)r;
  return true;
}

bool ds3231::writeAging(int8_t val) {
  return writeReg(0x10, (uint8_t)val);
}

// Very small helper (naive; no leap-second handling)
static bool isLeap(uint16_t y) {
  return (y%4==0 && y%100!=0) || (y%400==0);
}
static const uint8_t mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};

bool ds3231::toUnix(const RtcTime& t, uint64_t& unix_sec) {
  if (t.year < 1970 || t.mon < 1 || t.mon > 12) return false;
  uint32_t days = 0;
  for (uint16_t y = 1970; y < t.year; ++y) days += isLeap(y) ? 366 : 365;
  for (uint8_t m = 1; m < t.mon; ++m) {
    days += mdays[m-1];
    if (m == 2 && isLeap(t.year)) days += 1;
  }
  days += (t.mday - 1);
  unix_sec = (uint64_t)days * 86400ULL + t.hour*3600ULL + t.min*60ULL + t.sec;
  return true;
}
