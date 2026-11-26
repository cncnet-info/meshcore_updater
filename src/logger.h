#pragma once

#include <Arduino.h>

namespace logger {

// Append a line to LOG.TXT on the QSPI drive and mirror it to Serial.
// Timestamp is HH:MM:SS relative to the latest update session (no RTC).
// Safe to call before / after the host has the drive mounted; we never hold
// the file open across calls, so the host's view stays consistent.
void log(const char* fmt, ...);

void start_session();

}  // namespace logger
