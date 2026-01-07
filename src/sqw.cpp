
#include "sqw.h"
#include "pps.h"   // for EdgeData

EdgeData g_sqw_rtc;

// Put the ISR in SRAM for lower latency on RP2040
static void __not_in_flash_func(sqw_isr)() {
  g_sqw_rtc.t_us = micros();
  g_sqw_rtc.seq++;
  g_sqw_rtc.flag = true;
}

void sqw_rtc_init() {
  pinMode(PIN_SQW_RTC, INPUT_PULLDOWN);
  attachInterrupt(digitalPinToInterrupt(PIN_SQW_RTC), sqw_isr, RISING);
}
