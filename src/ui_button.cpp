
// ui_button.cpp
#include <Arduino.h>      // Philhower core
#include "ui_button.h"

static uint32_t s_press_start_ms = 0;
static bool     s_pressed_prev   = false;
static uint32_t s_last_repeat_ms = 0;

ButtonEvent ui_poll_bootsel() {
    ButtonEvent ev{};
    const uint32_t now = millis();
    const bool pressed = BOOTSEL;  // Philhower helper  [1](https://www.digikey.com/en/htmldatasheets/production/1799/0/0/1/ds3231s-.html)

    // Edge detection
    if (pressed && !s_pressed_prev) {
        s_press_start_ms = now;
        s_last_repeat_ms = 0;
    } else if (!pressed && s_pressed_prev) {
        const uint32_t dur = now - s_press_start_ms;
        if (dur >= UI_DOUBLE_LONG_MS)      ev.double_long_press = true;
        else if (dur >= UI_LONG_PRESS_MS)  ev.long_press        = true;
        else if (dur >= UI_DEBOUNCE_MS)    ev.short_press       = true;
        s_press_start_ms = 0;
        s_last_repeat_ms = 0;
    }

    // Held + optional repeat while held beyond long-press
    if (pressed) {
        ev.held = true;
        if (UI_REPEAT_MS && s_press_start_ms &&
            (now - s_press_start_ms) >= UI_LONG_PRESS_MS) {
            if (s_last_repeat_ms == 0 || (now - s_last_repeat_ms) >= UI_REPEAT_MS) {
                ev.short_press = true;               // cycle menu while held
                s_last_repeat_ms = now;
            }
        }
    }

    s_pressed_prev = pressed;
    return ev;
}
