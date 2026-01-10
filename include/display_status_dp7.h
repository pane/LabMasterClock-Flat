
// include/display_status_dp7.h
#pragma once

namespace display_status_dp7 {
  void        set_diagnostics(bool on);
  const char* state_text(bool edge_driven, bool slewing);
  void        apply(bool edge_driven, bool slewing); // now a no-op; renderer drives dots
}
