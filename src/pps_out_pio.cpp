
#include "pps_out_pio.h"

namespace {
  const uint32_t PULSE_MS = 50; // 50ms pulse
  bool g_en = true;
  bool g_high = false;
  uint32_t g_t0 = 0;
}

void ppsout::begin() {
  pinMode(PIN_PPS_OUT, OUTPUT);
  digitalWrite(PIN_PPS_OUT, LOW);
  g_en = true;
  g_high = false;
}

void ppsout::onTick() {
  if (!g_en) return;
  digitalWrite(PIN_PPS_OUT, HIGH);
  g_high = true;
  g_t0 = millis();
}

void ppsout::poll() {
  if (g_high && (millis() - g_t0) >= PULSE_MS) {
    digitalWrite(PIN_PPS_OUT, LOW);
    g_high = false;
  }
}

void ppsout::enable(bool en) { g_en = en; }
bool ppsout::enabled()       { return g_en; }
