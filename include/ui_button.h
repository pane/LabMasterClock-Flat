
#pragma once

// --- Configurable durations (ms) ---
#ifndef UI_DEBOUNCE_MS
#define UI_DEBOUNCE_MS       10
#endif
#ifndef UI_LONG_PRESS_MS
#define UI_LONG_PRESS_MS     750
#endif
#ifndef UI_DOUBLE_LONG_MS
#define UI_DOUBLE_LONG_MS    2000
#endif
#ifndef UI_REPEAT_MS
#define UI_REPEAT_MS         300
#endif

struct ButtonEvent {
    bool short_press       = false;
    bool long_press        = false;
    bool double_long_press = false;  // ≥ double-long threshold
    bool held              = false;
};

// Call from a 10–20 ms task (NOT from PPS/SQW ISR).
ButtonEvent ui_poll_bootsel();
