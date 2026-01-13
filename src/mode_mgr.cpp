#include "mode_mgr.h"
#include "pps.h"
#include "sqw.h"
#include "logbuf.h"
#include "tick.h"
#include "ppsout.h"
#include "rtc_tools.h"

// Configurable timeouts; preferred values: PPS=3000ms, SQW=2000ms
#ifndef PPS_TIMEOUT_MS
#define PPS_TIMEOUT_MS 3000
#endif
#ifndef SQW_TIMEOUT_MS
#define SQW_TIMEOUT_MS 2000
#endif

static DiscMode g_mode = DiscMode::AUTO;
static DiscSource g_active = DiscSource::None;
static uint32_t last_pps_ms = 0;
static uint32_t last_sqw_ms = 0;


DiscMode modemgr_get_mode() { return g_mode; }
DiscSource modemgr_get_active() { return g_active; }  // NEW

void modemgr_init() {
  g_mode = DiscMode::AUTO;
  g_active = DiscSource::None;
  last_pps_ms = last_sqw_ms = 0;
}

void modemgr_set_mode(DiscMode m) {
  g_mode = m;
  logbuf::pushf("[MODE] set to %s\r\n",
    m==DiscMode::AUTO?"AUTO":m==DiscMode::FORCE_PPS?"PPS":m==DiscMode::FORCE_SQW?"SQW":"FREE");
}


static void set_active(DiscSource s) {
  if (g_active != s) {
    logbuf::pushf("[MODE] active source -> %s\r\n",
      s==DiscSource::PPS?"PPS":s==DiscSource::SQW?"SQW":"FREE");
    g_active = s;
    // Optional: detect and add phase error here if needed
    // timecore_add_phase_error(phi_us);
  }
}

void modemgr_poll() {
  // Consume PPS edge
  if (g_pps_gps.flag) {
    noInterrupts();
    uint32_t t_us = g_pps_gps.t_us;
    g_pps_gps.flag = false;
    uint32_t seq = g_pps_gps.seq;
    interrupts();
    last_pps_ms = millis();
    if (g_mode==DiscMode::FORCE_PPS || g_mode==DiscMode::AUTO) {
      set_active(DiscSource::PPS);
      if (rtc_tools::is_auto_aging_active()) {
        // In AutoAging mode, do not advance LMC time; just consume/log edges if needed.
        return;
      }
      timecore_tick_on_edge(DiscSource::PPS, t_us);          
      tick_signal(t_us);  // // LED 150 ms pulse @ our authoritative tick
      // Optionally: also trigger PPS output here if you prefer strict sync:
      // ppsout_onTick();   // PPS OUT on GPIO7
      ppsout_onTick(t_us);
      logbuf::pushf("[PPS] seq=%lu t_us=%lu\r\n",
        (unsigned long)seq, (unsigned long)t_us);
      return; // 1Hz; no need to also process SQW same loop
    }
  }

  // Consume SQW edge
  if (g_sqw_rtc.flag) {
    noInterrupts();
    uint32_t t_us = g_sqw_rtc.t_us;
    g_sqw_rtc.flag = false;
    uint32_t seq = g_sqw_rtc.seq;
    interrupts();
    last_sqw_ms = millis();
    if (g_mode==DiscMode::FORCE_SQW || g_mode==DiscMode::AUTO) {
      // In AUTO, prefer PPS when available; fall back to SQW if PPS timed out
      bool pps_ok = (millis() - last_pps_ms) < PPS_TIMEOUT_MS;
      if (g_mode==DiscMode::FORCE_SQW || !pps_ok) {
        set_active(DiscSource::SQW);
        if (rtc_tools::is_auto_aging_active()) {
          // In AutoAging mode, do not advance LMC time; just consume/log edges if needed.
          return;
        }
        timecore_tick_on_edge(DiscSource::SQW, t_us);
        tick_signal(t_us);       // LED pulse @ RTC SQW tick when PPS is absent
        // ppsout_onTick();   // PPS OUT on GPIO7
        ppsout_onTick(t_us);
        logbuf::pushf("[SQW] seq=%lu t_us=%lu\r\n",
          (unsigned long)seq, (unsigned long)t_us);
        return;
      }
    }
  }

  // Timeouts lead to FREE if forced modes are not possible
  if (g_mode==DiscMode::FORCE_FREE) {
    set_active(DiscSource::Free);
    // Free-run tick handled elsewhere (e.g., via software 1Hz)
  } else if (g_mode==DiscMode::AUTO) {
    bool pps_ok = (millis() - last_pps_ms) < PPS_TIMEOUT_MS;
    bool sqw_ok = (millis() - last_sqw_ms) < SQW_TIMEOUT_MS;
    if (!pps_ok && !sqw_ok) {
      set_active(DiscSource::Free);
    }
  }
}

void modemgr_note_source_switch(int32_t phi_us) {
  timecore_add_phase_error(phi_us);
}
