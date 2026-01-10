
// dp_policy.h
#pragma once
#include "mode_mgr.h"
#include "time_core.h"

struct DpPolicy {
  bool dp_h;  // d[6] H01: GPS status
  bool dp_m;  // d[4] M01: RTC status
  bool dp_s;  // d[2] S01: separator to fractions (always solid)
  bool dp_f;  // d[0] f01: slewing indicator (fast blink)
};

DpPolicy compute_dp_policy();
