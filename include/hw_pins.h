
#pragma once

// Timing inputs
#define PIN_PPS_GPS    2   // GPS PPS in (primary discipline)
#define PIN_SQW_RTC    3   // DS3231 SQW in (fallback discipline)
#define PIN_PPS_DUT    6   // External PPS from device under test (future comparison)

// Timing output
#define PIN_PPS_OUT    7   // LMC PPS output (PIO later; CPU stub now)

// I2C (DS3231)
#define PIN_I2C_SDA    4
#define PIN_I2C_SCL    5

// SPI for MAX7219 LED display
#define PIN_LED_MOSI   19   //10
#define PIN_LED_SCK    18   //11
#define PIN_LED_CS     12
