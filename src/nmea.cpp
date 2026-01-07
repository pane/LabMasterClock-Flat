
#include "nmea.h"

// ---- small helpers ----
static bool isDigit(char c) { return c >= '0' && c <= '9'; }
static int toInt2(const char* p) { return (p[0]-'0')*10 + (p[1]-'0'); }
static bool parse_uint2(const char* p, int &out) {
  if (!isDigit(p[0]) || !isDigit(p[1])) return false;
  out = toInt2(p);
  return true;
}
static bool parse_uint4(const char* p, int &out) {
  for (int i=0;i<4;i++) if (!isDigit(p[i])) return false;
  out = (p[0]-'0')*1000 + (p[1]-'0')*100 + (p[2]-'0')*10 + (p[3]-'0');
  return true;
}

bool startsWith(const char* line, const char* prefix) {
  while (*prefix && *line && *prefix == *line) { ++prefix; ++line; }
  return *prefix == 0;
}

// Convert calendar date/time to UNIX seconds (UTC), valid for 1970..2099
static bool isLeap(int y) {
  // y is full year, e.g., 2026
  return (y%4==0 && y%100!=0) || (y%400==0);
}
static int mdays(int y, int m) {
  static const int D[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
  int d = D[m-1];
  if (m==2 && isLeap(y)) d++;
  return d;
}
static bool ymd_hms_to_unix(int Y, int M, int D, int h, int m, int s, uint64_t& out) {
  if (Y < 1970 || M<1 || M>12 || D<1 || D>31 || h<0 || h>23 || m<0 || m>59 || s<0 || s>60) return false;
  // Accumulate days since 1970-01-01
  uint32_t days = 0;
  for (int y=1970; y<Y; ++y) days += isLeap(y) ? 366 : 365;
  for (int mm=1; mm<M; ++mm) days += mdays(Y, mm);
  if (D > mdays(Y, M)) return false;
  days += (uint32_t)(D-1);
  out = (uint64_t)days * 86400ULL + (uint32_t)h*3600ULL + (uint32_t)m*60ULL + (uint32_t)s;
  return true;
}

// Parse $GPRMC time and date fields
// Example: $GPRMC,123519,A,....,230394,...  -> 12:35:19 UTC, 23 Mar 1994
// time field = hhmmss[.sss], date field = ddmmyy
static bool parse_RMC(const char* nmea, uint64_t& unix_sec) {
  // Find fields quickly (we only care about time(hhmmss), status, date)
  // $GPRMC,<1=UTC>,<2=status>,<...>,<9=date>,...
  // We'll walk commas.
  const char* p = nmea;
  int field = 0;
  const char* f_time = nullptr;
  const char* f_status = nullptr;
  const char* f_date = nullptr;
  while (*p) {
    if (*p=='$') { p++; continue; }
    if (field==0) { // sentence id
      // skip to next comma
      while (*p && *p!=',') p++;
      if (*p==',') { p++; field++; }
      continue;
    }
    const char* fstart = p;
    while (*p && *p!=',' && *p!='*') p++;
    int len = (int)(p - fstart);
    if (field==1) f_time = fstart;
    else if (field==2) f_status = fstart;
    else if (field==9) f_date = fstart;
    if (*p==',') { p++; field++; continue; }
    if (*p=='*' || *p==0) break;
  }
  if (!f_time || !f_status || !f_date) return false;

  // Status must be 'A' (active)
  if (f_status[0] != 'A') return false;

  // time: hhmmss(.sss optional)
  if (!(isDigit(f_time[0]) && isDigit(f_time[1]) && isDigit(f_time[2]) && isDigit(f_time[3]) &&
        isDigit(f_time[4]) && isDigit(f_time[5]))) return false;
  int hh = toInt2(f_time+0);
  int mm = toInt2(f_time+2);
  int ss = toInt2(f_time+4);

  // date: ddmmyy (two-digit year)
  if (!(isDigit(f_date[0])&&isDigit(f_date[1])&&isDigit(f_date[2])&&isDigit(f_date[3])&&
        isDigit(f_date[4])&&isDigit(f_date[5]))) return false;
  int dd = toInt2(f_date+0);
  int mo = toInt2(f_date+2);
  int yy = toInt2(f_date+4);
  int Y = (yy >= 70) ? (1900 + yy) : (2000 + yy); // map 70..99→1970..1999; 00..69→2000..2069

  return ymd_hms_to_unix(Y, mo, dd, hh, mm, ss, unix_sec);
}

// Parse $GPZDA: $GPZDA,hhmmss,dd,mm,yyyy,ltzH,ltzM
static bool parse_ZDA(const char* nmea, uint64_t& unix_sec) {
  // Quick comma walker
  const char* p = nmea;
  int field = 0;
  const char* f_time = nullptr;
  const char* f_dd = nullptr;
  const char* f_mm = nullptr;
  const char* f_yyyy = nullptr;
  while (*p) {
    if (*p=='$') { p++; continue; }
    if (field==0) {
      while (*p && *p!=',') p++;
      if (*p==',') { p++; field++; }
      continue;
    }
    const char* fstart = p;
    while (*p && *p!=',' && *p!='*') p++;
    if (field==1) f_time = fstart;
    else if (field==2) f_dd = fstart;
    else if (field==3) f_mm = fstart;
    else if (field==4) f_yyyy = fstart;
    if (*p==',') { p++; field++; continue; }
    if (*p=='*' || *p==0) break;
  }
  if (!f_time || !f_dd || !f_mm || !f_yyyy) return false;

  // time hhmmss(.sss)
  if (!(isDigit(f_time[0]) && isDigit(f_time[1]) && isDigit(f_time[2]) && isDigit(f_time[3]) &&
        isDigit(f_time[4]) && isDigit(f_time[5]))) return false;
  int hh = toInt2(f_time+0);
  int mi = toInt2(f_time+2);
  int ss = toInt2(f_time+4);

  // dd, mm, yyyy
  int dd, mo, Y;
  if (!parse_uint2(f_dd, dd)) return false;
  if (!parse_uint2(f_mm, mo)) return false;
  if (!parse_uint4(f_yyyy, Y)) return false;

  return ymd_hms_to_unix(Y, mo, dd, hh, mi, ss, unix_sec);
}

bool nmea_to_unix(const char* nmea, uint64_t& unix_sec) {
  if (!nmea || nmea[0] != '$') return false;
  // We accept either RMC or ZDA
  if (startsWith(nmea, "$GPRMC") || startsWith(nmea, "$GNRMC")) {
    return parse_RMC(nmea, unix_sec);
  }
  if (startsWith(nmea, "$GPZDA") || startsWith(nmea, "$GNZDA")) {
    return parse_ZDA(nmea, unix_sec);
  }
  return false;
}
