#include "time_core.h"
#include "logbuf.h"
#include "mode_mgr.h"   // modemgr_get_active()
#include "nmea_ctrl.h"  // nmea_ctrl::age(), utc_ok()

MasterTime g_mt;
SlewCfg    g_slew;

static int32_t g_accum_us = 0;       // total microseconds to apply (signed)
static uint32_t g_last_edge_us = 0;  // micros() at last discipline edge
static bool g_have_edge = false;
static DiscSource g_last_src = DiscSource::None;
static uint32_t   g_last_pps_ms = 0;
static uint32_t   g_last_sqw_ms = 0;
static bool     g_arm_set_epoch = false;
static uint64_t g_arm_epoch_sec = 0;

void timecore_arm_set_epoch_on_next_pps(uint64_t utc_sec) {
  g_arm_epoch_sec = utc_sec;
  g_arm_set_epoch = true;
}


static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

void timecore_init() {
  g_mt = {};
  g_slew.horizon_s = 10;
  g_slew.cap_us_per_s = 500;
  g_accum_us = 0;
  g_have_edge = false;
}

void timecore_set_epoch(uint64_t unix_sec, bool rebase) {
  if (rebase || !g_mt.valid) {
    g_mt.sec = unix_sec;
    g_mt.sub_us = 0;
    g_mt.valid = true;
    g_accum_us = 0;
    logbuf::pushf("[TIME] epoch rebase to %llu\r\n",
                  (unsigned long long)unix_sec);
  } else {
    // Slew small changes: convert delta into accumulator
    int64_t delta_s = (int64_t)unix_sec - (int64_t)g_mt.sec;
    if (llabs(delta_s) <= 1) {
      g_accum_us += (int32_t)(delta_s * 1000000LL);
      logbuf::pushf("[TIME] epoch adjust via slew delta=%llds A=%ldus\r\n",
                    (long long)delta_s, (long)g_accum_us);
    } else {
      // Large jump -> rebase
      g_mt.sec = unix_sec;
      g_mt.sub_us = 0;
      g_mt.valid = true;
      g_accum_us = 0;
      logbuf::pushf("[TIME] epoch large jump -> rebase to %llu\r\n",
                    (unsigned long long)unix_sec);
    }
  }
}

void timecore_add_phase_error(int32_t phi_us) {
  // Add phase error to accumulator; log start if transitioning from idle
  bool start = (!g_mt.valid) ? false : (g_accum_us == 0 && phi_us != 0);
  g_accum_us += phi_us;
  if (start) {
    logbuf::pushf("[SLEW] start φ=%ldus A=%ldus horizon=%lus cap=%ldus/s\r\n",
      (long)phi_us, (long)g_accum_us, (unsigned long)g_slew.horizon_s, (long)g_slew.cap_us_per_s);
  }
}

bool timecore_is_slewing() { return g_accum_us != 0; }
int32_t timecore_get_accum_us() { return g_accum_us; }
bool timecore_gps_time_seen() {
  int age_s = nmea_ctrl::age();           // -1 if unknown
  return (age_s >= 0 && age_s < 120);     // threshold tunable later
}
bool timecore_gps_utc_known() {
  return nmea_ctrl::utc_ok();
}
 bool timecore_gps_pps_locked() {
#ifndef PPS_TIMEOUT_MS
#define PPS_TIMEOUT_MS 3000
#endif
  return (millis() - g_last_pps_ms) < PPS_TIMEOUT_MS;
}
bool timecore_rtc_sqw_active() {
#ifndef SQW_TIMEOUT_MS
#define SQW_TIMEOUT_MS 2000
#endif
  return (modemgr_get_active() == DiscSource::SQW) &&
         ((millis() - g_last_sqw_ms) < SQW_TIMEOUT_MS);
}
bool timecore_freerun_active() {
  return (modemgr_get_active() == DiscSource::Free);
}


void timecore_tick_on_edge(DiscSource src, uint32_t edge_us) {
  g_last_src = src;
    // existing: record last src/times
  if (src == DiscSource::PPS && g_arm_set_epoch) {
    g_mt.sec   = g_arm_epoch_sec - 1 ;   // substract 1 for latter adding, snap epoch exactly on PPS boundary
    g_mt.sub_us = 0;
    g_mt.valid  = true;
    g_accum_us  = 0;
    g_arm_set_epoch = false;
  }

  if (src == DiscSource::PPS) g_last_pps_ms = millis();
  if (src == DiscSource::SQW) g_last_sqw_ms = millis();
  g_have_edge = true;
  g_last_edge_us = edge_us;
  // 1) Advance second boundary
  g_mt.sec++;

  // 2) Apply part of the accumulator (bounded by cap_us_per_s)
  if (g_accum_us != 0) {
    // target per-second delta to exhaust within horizon
    int32_t desired = 0;
    if (g_slew.horizon_s > 0) {
      desired = (int32_t)(g_accum_us / (int32_t)g_slew.horizon_s);
      if (desired == 0) desired = (g_accum_us > 0) ? 1 : -1; // avoid stall
    }
    int32_t delta = clamp_i32(desired, -g_slew.cap_us_per_s, g_slew.cap_us_per_s);
    g_mt.sub_us += delta;
    g_accum_us -= delta;

    // Normalize sub_us to [-1e6, +1e6)
    while (g_mt.sub_us >= 1000000) { g_mt.sub_us -= 1000000; g_mt.sec++; }
    while (g_mt.sub_us < 0) { g_mt.sub_us += 1000000; g_mt.sec--; }

    // Optional: log small cadence (rate-limited)
    static uint32_t last_log = 0;
    if (millis() - last_log > 1000 || g_accum_us == 0) {
      logbuf::pushf("[SLEW] apply Δ=%ldus A_rem=%ldus sub=%ldus\r\n",
        (long)delta, (long)g_accum_us, (long)g_mt.sub_us);
      last_log = millis();
      if (g_accum_us == 0) {
        logbuf::push("[SLEW] end\r\n");
      }
    }
  }

  g_mt.valid = true;
}

void timecore_background() {
  // Future: drift estimation, health checks, etc.
}

// Compute display time with fractions based on micros() since last edge plus sub_us
void timecore_get_display_time(DisplayTime& dt, FracMode mode) {
  dt.sec = g_mt.sec;
  uint32_t now_us = micros();
  uint32_t elapsed = 0;
  if (g_have_edge) {
    // micros() can wrap ~70 minutes; compute elapsed safely
    elapsed = (uint32_t)(now_us - g_last_edge_us);
    if (elapsed > 1000000) elapsed = 999999; // clamp
  }
  int32_t total_us = g_mt.sub_us + (int32_t)elapsed;
  while (total_us >= 1000000) { total_us -= 1000000; dt.sec++; }
  while (total_us < 0) { total_us += 1000000; dt.sec--; }

  if (mode == FracMode::TENTHS) {
    dt.frac = (uint16_t)(total_us / 100000); // 0..9 (tenths)
  } else {
    dt.frac = (uint16_t)(total_us / 10000); // 0..99 (hundredths)
  }
}
