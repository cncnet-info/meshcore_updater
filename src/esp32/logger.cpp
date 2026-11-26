#include "../logger.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <stdarg.h>

namespace logger {

static uint32_t session_started_at = 0;

void start_session() {
  session_started_at = millis();
}

void log(const char* format, ...) {
  char body[192];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(body, sizeof(body), format, arguments);
  va_end(arguments);
  unsigned long seconds = static_cast<uint32_t>(millis() - session_started_at) / 1000;
  char timestamp[16];
  snprintf(timestamp, sizeof(timestamp), "%02lu:%02lu:%02lu",
           seconds / 3600, (seconds / 60) % 60, seconds % 60);
  Serial.printf("%s %s\n", timestamp, body);
  File previous = LittleFS.open("/LOG.TXT", "r");
  bool rotate = previous && previous.size() > 65536;
  previous.close();
  if (rotate) LittleFS.remove("/LOG.TXT");
  File output = LittleFS.open("/LOG.TXT", "a");
  if (output) output.printf("%s %s\n", timestamp, body);
}

}