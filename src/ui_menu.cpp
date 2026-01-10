
// ui_menu.cpp — compile-safe minimal UI that mirrors the CLI actions
#include <Arduino.h>      // for millis()
#include <cstdint>        // for uint32_t
#include "ui_button.h"    // ButtonEvent, ui_poll_bootsel()
#include "mode_mgr.h"     // DiscMode, modemgr_set_mode(...)  [uses your header]
#include "display_status_dp7.h"   // DP7 diagnostics toggle

// Simple state machine
enum class UiState { Idle, Menu, Diagnostics };
static UiState ui_state = UiState::Idle;

// Menu index and diagnostics timer
static int      menu_idx      = 0;
static uint32_t diag_enter_ms = 0;

// Number of menu items (source mode)
static constexpr int MENU_ITEMS = 4; // AUTO, PPS, SQW, FREE

// Spaced prints so button actions look like CLI outputs
static void ui_print_block(const char* msg) {
  Serial.println();
  Serial.println(msg);
  Serial.println();
}

// Apply the selected menu item (maps to the same actions as the CLI)
static void ui_apply(int idx) {
  switch (idx) {
    case 0: modemgr_set_mode(DiscMode::AUTO);       ui_print_block(("[CMD] source -> auto")); break;
    case 1: modemgr_set_mode(DiscMode::FORCE_PPS);  ui_print_block(("[CMD] source -> pps"));  break;
    case 2: modemgr_set_mode(DiscMode::FORCE_SQW);  ui_print_block(("[CMD] source -> sqw"));  break;
    case 3: modemgr_set_mode(DiscMode::FORCE_FREE); ui_print_block(("[CMD] source -> free")); break;
    default: break;
  }
}

// Call this from your 20 ms UI task in main loop
void ui_task_20ms() {
  ButtonEvent ev = ui_poll_bootsel();

  switch (ui_state) {
    case UiState::Idle:
      if (ev.long_press) { ui_state = UiState::Menu; menu_idx = 0; }
      if (ev.double_long_press) {
        ui_state = UiState::Diagnostics;
        diag_enter_ms = millis();
        display_status_dp7::set_diagnostics(true);
        ui_print_block(("[CMD] diag -> on"));
      }
      break;

    case UiState::Menu:
      if (ev.short_press) menu_idx = (menu_idx + 1) % MENU_ITEMS;
      if (ev.long_press)  ui_apply(menu_idx);
      if (ev.double_long_press) {
        ui_state = UiState::Diagnostics;
        diag_enter_ms = millis();
        display_status_dp7::set_diagnostics(true);
        ui_print_block(("[CMD] diag -> on"));
      }
      break;

    case UiState::Diagnostics:
      // Exit after a long press or 5 s release timeout
      if (ev.long_press || (!ev.held && (millis() - diag_enter_ms) > 5000)) {
        ui_state = UiState::Idle;
        display_status_dp7::set_diagnostics(false);
        ui_print_block(("[CMD] diag -> off"));
      }
      break;
  }
}
