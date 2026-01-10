
// src/display_status_dp7.cpp
#include <Arduino.h>
#include "display_status_dp7.h"

// Diagnostics flag (kept for future use if you want special patterns)
static bool s_diag = false;

namespace display_status_dp7 {

  void set_diagnostics(bool on) { s_diag = on; }

  // Text only: OFF when free-run, SOLID when edge-driven and not slewing,
  // BLINK when edge-driven and slewing (matches your CLI status wording).
  const char* state_text(bool edge_driven, bool slewing) {
    if (!edge_driven) return "OFF";
    return slewing ? "BLINK" : "SOLID";
  }

  // No display changes here anymore—dots are handled inside maxdisp::showTime().
  void apply(bool /*edge_driven*/, bool /*slewing*/) {
    // no-op
    (void)s_diag;
  }
}
