
#include <Arduino.h>
#include "dut_pps.h"

static bool s_running=false, s_csv=false;
static uint64_t g_pps_us=0, g_dut_us=0;
static int32_t  g_phase_us=0;
static float    g_ppm=0.0f;
static uint64_t t0=0, tN=0;
static int32_t  p0=0, pN=0;

namespace dut_pps {
  void start(){ s_running=true; t0=tN=0; }
  void stop(){ s_running=false; }
  void csv(bool on){ s_csv=on; }
  void on_lmc_pps(uint64_t t_us){ g_pps_us=t_us; }
  void on_dut_pps(uint64_t t_us){
    g_dut_us=t_us;
    if (!s_running||!g_pps_us) return;
    g_phase_us = (int32_t)(g_dut_us - g_pps_us);
    if (t0==0){ t0=g_dut_us; p0=g_phase_us; }
    tN=g_dut_us; pN=g_phase_us;
    double dt = (double)(tN - t0); if (dt>0) g_ppm = ((double)(pN - p0) / dt) * 1e6;
    if (s_csv) Serial.printf("csv,%llu,%ld,%.6f\n", (unsigned long long)tN, (long)g_phase_us, g_ppm);
  }
  int32_t phase_us(){ return g_phase_us; }
  float   ppm_estimate(){ return g_ppm; }
  void print_status(){ Serial.printf("[DUT] phase_us=%ld ppm=%.6f running=%d\n",(long)g_phase_us,g_ppm,(int)s_running); }
}
