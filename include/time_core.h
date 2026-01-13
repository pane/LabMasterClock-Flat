
#pragma once
#include <Arduino.h>

enum class DiscSource : uint8_t { None=0, PPS, SQW, Free };

struct MasterTime {
  uint64_t sec = 0;        // seconds (UNIX or relative)
  int32_t  sub_us = 0;     // [-500k, +500k) sub-second offset
  bool     valid = false;
};

struct SlewCfg {
  uint32_t horizon_s = 10;     // default: 10 seconds to absorb error
  int32_t  cap_us_per_s = 500; // default: 500 us per second max
};

extern MasterTime g_mt;
extern SlewCfg    g_slew;

void timecore_init();
void timecore_set_epoch(uint64_t unix_sec, bool rebase=false);
void timecore_add_phase_error(int32_t phi_us); // A += phi
void timecore_tick_on_edge(DiscSource src, uint32_t edge_us); // increment second, apply slew
void timecore_background();

// Arm setting the epoch on the next PPS edge (for precise UTC alignment).
void timecore_arm_set_epoch_on_next_pps(uint64_t utc_sec);


// For display (fractions)
struct DisplayTime {
  uint64_t sec;
  uint16_t frac;   // 0..999 (milliseconds/10 for tenths, or 0..99 for hundredths)
};
enum class FracMode : uint8_t { TENTHS, HUNDREDTHS };
void timecore_get_display_time(DisplayTime& dt, FracMode mode);

// For status
int32_t timecore_get_accum_us(); // remaining accumulator
bool    timecore_is_slewing();
// --- New status getters used by display & serial ---
bool timecore_gps_time_seen();    // recent valid NMEA time
bool timecore_gps_utc_known();    // GPS->UTC parameters confirmed
bool timecore_gps_pps_locked();   // PPS edges within timeout
bool timecore_rtc_sqw_active();   // currently disciplined by SQW
bool timecore_freerun_active();   // currently free running

