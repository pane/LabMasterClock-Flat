
#pragma once
#pragma once
#include <Arduino.h>
#include "time_core.h"
#include "mode_mgr.h"

void cli_begin();             // Serial.begin(115200) + banner
void cli_task();              // call in main loop; parses lines
void cli_print_status_line(); // per-second one-liner
