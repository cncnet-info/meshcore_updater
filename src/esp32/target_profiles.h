#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace target_profiles {
constexpr size_t kMaxProfiles = 25;

bool list(JsonObject output, String& error);
bool get(int id, JsonDocument& output, String& error);
bool save(int& id, const String& name, const String& text, String& error);
bool remove(int id, String& error);
}