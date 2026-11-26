#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace wifi_manager {
void begin();
void poll(bool paused);
void status(JsonObject output);
bool save(const String& ssid, const String& password, String& error);
bool remove(const String& ssid, String& error);
bool connect(const String& ssid, String& error);
bool move(const String& ssid, int direction, String& error);
}