
#pragma once
#include <Arduino.h>
#include <stdint.h>

// Returns true if 'line' begins with 'prefix' (case-sensitive)
bool startsWith(const char* line, const char* prefix);

// Parse NMEA line ($GPRMC or $GPZDA) and output UNIX time (UTC, seconds).
// Returns true on success, false on parse/validation failure.
bool nmea_to_unix(const char* nmea, uint64_t& unix_sec);
