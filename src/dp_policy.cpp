
// dp_policy.cpp
#include <Arduino.h>
#include "dp_policy.h"
#include "mode_mgr.h"
#include "time_core.h"

static inline bool blink_1hz() { return ((millis() / 500) & 1) == 1; }
static inline bool blink_4hz() { return ((millis() / 125) & 1) == 1; }

DpPolicy compute_dp_policy() {
  DiscSource active = modemgr_get_active();
  bool gps_fixed = (active == DiscSource::PPS);
  bool rtc_fixed = (active == DiscSource::SQW);    // refine if you track SQW configured
  bool free_run  = (active == DiscSource::Free || active == DiscSource::None);
  bool slewing   = timecore_is_slewing();

  DpPolicy p{};
  // Hours dot = GPS status
  p.dp_h = gps_fixed ? true : blink_1hz();

  // Minutes dot = RTC status
  if (free_run) {
    // both blink in free-run (your request)
    p.dp_m = blink_1hz();
    p.dp_h = blink_1hz();
  } else {
    p.dp_m = rtc_fixed ? true : blink_1hz();
  }

  // Seconds dot always ON as separator
  p.dp_s = true;

  // Fraction dot = slewing indicator
  p.dp_f = slewing ? blink_4hz() : false;

  return p;
}
