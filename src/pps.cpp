
#include "pps.h"

EdgeData g_pps_gps;

// Place ISR in RAM for lower latency on RP2040
static void __not_in_flash_func(pps_isr)() {
  g_pps_gps.t_us = micros();
  g_pps_gps.seq++;
  g_pps_gps.flag = true;
}

void pps_gps_init() {
  pinMode(PIN_PPS_GPS, INPUT_PULLDOWN);
  attachInterrupt(digitalPinToInterrupt(PIN_PPS_GPS), pps_isr, RISING);
}
