
# Pico LabMasterClock II — Base Setup (Commit 10)

> **Stage status**: HW/SW base setup working.
> LED MAX7219 currently shows **tenths** of a second (not hundredths) by design at this stage.

---

## 1. Hardware summary

- **Board**: Raspberry Pi Pico (RP2040), USB-powered (5 V); modules powered from 3.3 V.
- **Timing inputs (GPIO)**
  - GPS PPS → **GPIO2**
  - RTC SQW → **GPIO3**
  - DUT PPS (future) → **GPIO6**
- **Timing output**
  - LMC PPS OUT → **GPIO7** (heartbeat + future PIO pulse)
- **I²C (DS3231 RTC)**
  - SDA → **GPIO4**, SCL → **GPIO5**
  - RTC powered from 3.3 V; battery TBD (did not hold time in early tests; recheck coin cell and power cycles)
- **SPI (MAX7219 8-digit 7‑segment)**
  - SCK → **GPIO18**, MOSI → **GPIO19**, CS → **GPIO12**
  - MISO not used (write‑only)
  - SPI settings: **Mode 0, MSB first, 5 MHz** (MAX7219 supports up to ~10 MHz)
- **UART (GPS NMEA)**
  - `Serial1` (UART0): **TX=GPIO0**, **RX=GPIO1**
  - GPS TX → Pico RX (GPIO1); GPS RX optional (for commands)
  - Default baud: **9600**
- **Built‑in LED**: ~1 Hz heartbeat tied to second ticks (future: GPS‑style 150 ms ON pulse on each second).

> **RP2040 SPI0 valid pins** for future rewiring: SCK ∈ {2, 6, 18, 22}, MOSI ∈ {3, 7, 19, 23}.

---

## 2. Software summary

- **IDE**: VS Code + PlatformIO
- **Environment**: `env:pico` selected (bottom status bar). Upload via **picotool** (automatic bootloader entry; no manual BOOTSEL).
- **Core**: **Earle Philhower Arduino‑Pico** (`framework-arduinopico`)

`platformio.ini` essentials:

```ini
[platformio]
default_envs = pico

[env:pico]
platform = https://github.com/maxgerhardt/platform-raspberrypi.git
board = pico
framework = arduino
board_build.core = earlephilhower
upload_protocol = picotool
monitor_speed = 115200
```

### Modules

- **time_core**
  - Tracks master epoch (`sec`) and sub‑second offset (`sub_us`).
  - **Slew model**: small deltas applied over horizon (default 10 s, cap 500 µs/s).
  - On PPS/SQW edges: increment seconds and apply bounded accumulator; normalized sub‑second.
  - Display time = `sec + (sub_us + elapsed_us_since_edge)`; **tenths/hundredths** modes supported.

- **mode_mgr**
  - Modes: `AUTO`, `FORCE_PPS`, `FORCE_SQW`, `FORCE_FREE`.
  - In `AUTO`: prefer PPS; fall back to SQW on PPS timeout; else FREE.
  - Logs `[MODE] active source -> PPS|SQW|FREE` on changes and forwards edges to `time_core`.

- **display_max7219**
  - SPI0 default pins @ **5 MHz**, Mode 0.
  - Init: shutdown=normal, test=off, decode=none, scan=8, intensity=4.
  - Segment LUT (0–9); rightmost **DP** used as slewing indicator.
  - **Delta writes**: only digits that changed are sent to reduce flicker.
  - `force_full_refresh()` called after GPS epoch changes to avoid stale digits.

- **Serial/NMEA**
  - `Serial` (USB CDC) 115200; `ignoreFlowControl(true)`.
  - `Serial1` (UART0) setup **before** `begin(9600)`: `setRX(1); setTX(0); setFIFOSize(128);`.
  - NMEA echo prints only `$GPRMC`/`$GPZDA`; on success, calls `timecore_set_epoch(...)` and logs.
  - **Status one‑liner** per second:  
    ` [T hh:mm:ss.ff] src=PPS|SQW|FREE slewing=0|1 nmea_age=seconds|(-1 none)`

---

## 3. Smoke test (2 minutes)

1. **Build & Upload**
   - Ensure status bar shows `env:pico`. Click *Upload*. Board enters bootloader automatically; COM port toggles; upload succeeds.

2. **Serial monitor @ 115200**
   - Expect at boot: `PB01 printstamp`, `[BOOT] Pico LMC`, RTC read report, `Epoch set from RTC` (if RTC present).
   - Within a few seconds: `[MODE] active source -> PPS` and monotonically increasing `[PPS] seq=...` once per second.

3. **GPS NMEA**
   - With antenna and sky view: see echoed `$GPRMC` lines. First valid fix triggers  
     ` [GPS] epoch applied: <utc_seconds>` and ` [TIME] epoch large jump -> rebase ...`.
   - Subsequent fixes: ` [TIME] epoch adjust via slew delta=0s A=0us`.
   - Status line shows `src=PPS` and `nmea_age=0,1,2...` after each valid sentence.

4. **Display (MAX7219)**
   - Shows **HH:MM:SS** and **tenths**; separators via DP; rightmost DP indicates slewing.
   - After GPS rebase, digits refresh cleanly (no stale content) due to `force_full_refresh()`.

5. **Heartbeat LED**
   - Built‑in LED toggles at ~1 Hz (tied to seconds). *(Upgrade planned: GPS‑style pulse 150 ms ON per second.)*

6. **RTC fallback**
   - If GPS is off, SQW PPS should maintain seconds in `AUTO` mode; confirm `[MODE] ... SQW` when PPS times out.
   - Note: RTC backup battery needs verification (did not hold time in early tests).

---

## 4. Notes & next upgrades

- **Display**: current mode shows **tenths**. Upgrade path: optional **hundredths** view and tighter refresh cadence (20 Hz).
- **Second‑tick print & LED pulse**: implement precise one‑liner at second boundary; LED 150 ms ON pulse (GPS‑style).
- **Command interface**: add button short/long press to toggle modes and features (similar to S14 clock behavior).
- **Testing commands**: lightweight CLI via USB serial to dump status, change discipline, set brightness, etc.
- **RTC**: verify coin cell; improve RTC boot‑seed robustness.

---

## 5. References

- **Arduino‑Pico (Philhower) SPI & transactions** — pin remap rules, valid SPI0 pin sets, Mode 0, MSB-first:  
  https://arduino-pico.readthedocs.io/en/latest/spi.html
- **RP2040 SPI0 valid pins summary**:  
  https://deepwiki.com/earlephilhower/arduino-pico/5.4-spi-interface
- **Arduino‑Pico Serial/UART setup on RP2040** — `Serial1.setRX/setTX/setFIFOSize`, configuration before `begin()`:  
  https://arduino-pico.readthedocs.io/en/latest/serial.html
- **PlatformIO + Philhower core setup** — using the raspberrypi community platform and `board_build.core = earlephilhower`:  
  https://arduino-pico.readthedocs.io/en/latest/platformio.html

