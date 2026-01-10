
#pragma once
namespace dut_pps {
  void start();
  void stop();
  void print_status();
  void csv(bool on);
  int32_t phase_us();       // latest phase (DUT - LMC)
  float   ppm_estimate();   // slope over window
  void on_lmc_pps(uint64_t t_us);
  void on_dut_pps(uint64_t t_us);
}
