
#pragma once
#include <Arduino.h>
#include "time_core.h"
#include "mode_mgr.h"

namespace cmd {
  void begin();
  void poll(); // read from Serial, parse lines
}

