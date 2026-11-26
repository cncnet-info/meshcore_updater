#include "target_profiles.h"

#include <LittleFS.h>
#include "../config.h"

namespace target_profiles {
namespace {
String path_for(int id) {
  return "/.target-" + String(id) + ".json";
}

bool valid_id(int id) {
  return id >= 0 && id < static_cast<int>(kMaxProfiles);
}

bool valid_name(const String& name) {
  if (name.isEmpty() || name.length() > 64) return false;
  String trimmed = name;
  trimmed.trim();
  if (trimmed != name) return false;
  for (size_t index = 0; index < name.length(); ++index) {
    if (static_cast<uint8_t>(name[index]) < 32 || name[index] == 127) return false;
  }
  return true;
}
}

bool get(int id, JsonDocument& output, String& error) {
  if (!valid_id(id)) {
    error = "Invalid target slot";
    return false;
  }
  File file = LittleFS.open(path_for(id), "r");
  if (!file) {
    error = "Target profile not found";
    return false;
  }
  bool parsed = file.size() <= 25000 && !deserializeJson(output, file);
  file.close();
  if (!parsed || !output["name"].is<String>() || !output["config"].is<String>()) {
    error = "Saved target profile is invalid";
    return false;
  }
  String name = output["name"].as<String>();
  String text = output["config"].as<String>();
  if (name.length() != output["name"].as<JsonString>().size() ||
      text.length() != output["config"].as<JsonString>().size() ||
      !valid_name(name) || !config::validate_text(text, error)) {
    error = "Saved target profile is invalid";
    return false;
  }
  output["id"] = id;
  return true;
}

bool list(JsonObject output, String& error) {
  output["max_profiles"] = kMaxProfiles;
  JsonArray profiles = output["profiles"].to<JsonArray>();
  File file = LittleFS.open("/CONFIG.TXT", "r");
  String current = file ? file.readString() : String();
  file.close();
  for (size_t index = 0; index < kMaxProfiles; ++index) {
    if (!LittleFS.exists(path_for(index))) continue;
    JsonDocument document;
    if (!get(index, document, error)) return false;
    JsonObject item = profiles.add<JsonObject>();
    item["id"] = index;
    item["name"] = document["name"];
    item["active"] = current == document["config"].as<String>();
  }
  return true;
}

bool save(int& id, const String& name, const String& text, String& error) {
  if (!valid_name(name)) {
    error = "Target name must be 1-64 bytes, without control or surrounding whitespace";
    return false;
  }
  if (!config::validate_text(text, error)) return false;
  if (id != -1 && (!valid_id(id) || !LittleFS.exists(path_for(id)))) {
    error = "Target profile not found";
    return false;
  }
  int available = -1;
  for (size_t index = 0; index < kMaxProfiles; ++index) {
    if (!LittleFS.exists(path_for(index))) {
      if (available < 0) available = index;
      continue;
    }
    JsonDocument existing;
    if (!get(index, existing, error)) return false;
    if (static_cast<int>(index) != id && existing["name"].as<String>() == name) {
      error = "A target with this name already exists";
      return false;
    }
  }
  if (id == -1) {
    if (available < 0) {
      error = "Saved target limit reached (25)";
      return false;
    }
    id = available;
  }
  JsonDocument document;
  document["name"] = name;
  document["config"] = text;
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < measureJson(document) + 8192) {
    error = "Not enough storage for target profile";
    return false;
  }
  File file = LittleFS.open("/.target.new", "w");
  bool written = file && serializeJson(document, file) == measureJson(document);
  file.close();
  if (!written || !LittleFS.rename("/.target.new", path_for(id))) {
    LittleFS.remove("/.target.new");
    error = "Target profile write failed";
    return false;
  }
  return true;
}

bool remove(int id, String& error) {
  if (!valid_id(id) || !LittleFS.exists(path_for(id))) {
    error = "Target profile not found";
    return false;
  }
  if (!LittleFS.remove(path_for(id))) {
    error = "Cannot delete target profile";
    return false;
  }
  return true;
}
}