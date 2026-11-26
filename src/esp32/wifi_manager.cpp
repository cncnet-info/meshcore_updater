#include "wifi_manager.h"

#include <Preferences.h>
#include <WiFi.h>

namespace wifi_manager {
namespace {
constexpr size_t kMaxNetworks = 8;
constexpr uint32_t kConnectTimeout = 15000;
constexpr uint32_t kRetryDelay = 30000;
struct Network {
  String ssid;
  String password;
};
Network networks[kMaxNetworks];
size_t network_count = 0;
size_t next_network = 0;
size_t attempts_in_round = 0;
Preferences preferences;
bool ready = false;
bool connecting = false;
bool connection_requested = false;
uint32_t attempt_started = 0;
uint32_t next_attempt_at = 0;
String attempted_ssid;
String connection_state = "Not connected";

bool valid_credentials(const String& ssid, const String& password) {
  if (ssid.isEmpty() || ssid.length() > 32 ||
      (!password.isEmpty() && (password.length() < 8 || password.length() > 63))) return false;
  for (size_t index = 0; index < ssid.length(); ++index) {
    if (static_cast<uint8_t>(ssid[index]) < 32 || ssid[index] == 127) return false;
  }
  for (size_t index = 0; index < password.length(); ++index) {
    if (static_cast<uint8_t>(password[index]) < 32 || password[index] == 127) return false;
  }
  return true;
}

int find_network(const String& ssid) {
  for (size_t index = 0; index < network_count; ++index) {
    if (networks[index].ssid == ssid) return static_cast<int>(index);
  }
  return -1;
}

bool persist(JsonDocument& document, String& error) {
  if (!ready) {
    error = "Wi-Fi settings are unavailable";
    return false;
  }
  String serialized;
  serializeJson(document, serialized);
  if (preferences.putString("networks", serialized) != serialized.length()) {
    error = "Cannot save Wi-Fi settings";
    return false;
  }
  return true;
}

void schedule_connection(size_t index) {
  connection_requested = true;
  connecting = false;
  attempted_ssid = "";
  next_network = index;
  attempts_in_round = 0;
  next_attempt_at = millis();
  connection_state = network_count ? "Waiting to connect" : "No saved networks";
}
}

void begin() {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  ready = preferences.begin("updater-wifi", false);
  if (!ready) {
    connection_state = "Wi-Fi settings are unavailable";
    return;
  }
  String serialized = preferences.getString("networks", "[]");
  JsonDocument document;
  if (deserializeJson(document, serialized) || !document.is<JsonArray>() || document.size() > kMaxNetworks) {
    ready = false;
  } else {
    for (JsonObject item : document.as<JsonArray>()) {
      if (!item["ssid"].is<String>() || !item["password"].is<String>()) {
        ready = false;
        break;
      }
      String ssid = item["ssid"].as<String>();
      String password = item["password"].as<String>();
      if (!valid_credentials(ssid, password) || find_network(ssid) >= 0) {
        ready = false;
        break;
      }
      networks[network_count++] = {ssid, password};
    }
  }
  if (!ready) {
    network_count = 0;
    connection_state = "Saved Wi-Fi settings are invalid";
    return;
  }
  schedule_connection(0);
}

void poll(bool paused) {
  if (!ready || paused) return;
  if (connection_requested) {
    if (WiFi.getMode() & WIFI_MODE_STA) WiFi.disconnect(false, false);
    if (!network_count) WiFi.mode(WIFI_AP);
    connection_requested = false;
  } else if (WiFi.status() == WL_CONNECTED) {
    if (connection_state != "Connected") {
      Serial.printf("WiFi connected: %s\nURL: http://%s\n",
                    WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    }
    connecting = false;
    attempts_in_round = 0;
    next_network = 0;
    connection_state = "Connected";
    return;
  }
  if (!network_count) return;
  uint32_t now = millis();
  if (connecting) {
    if (now - attempt_started < kConnectTimeout) return;
    WiFi.disconnect(false, false);
    connecting = false;
    connection_state = "Connection failed; retrying saved networks";
    next_attempt_at = now + (++attempts_in_round >= network_count ? kRetryDelay : 2000);
    if (attempts_in_round >= network_count) attempts_in_round = 0;
    return;
  }
  if (static_cast<int32_t>(now - next_attempt_at) < 0) return;
  attempted_ssid = networks[next_network].ssid;
  WiFi.begin(networks[next_network].ssid.c_str(), networks[next_network].password.c_str());
  WiFi.setSleep(true);
  next_network = (next_network + 1) % network_count;
  connecting = true;
  attempt_started = now;
  connection_state = "Connecting";
}

void status(JsonObject output) {
  bool connected = WiFi.status() == WL_CONNECTED;
  output["settings_ready"] = ready;
  output["connected"] = connected;
  output["state"] = connection_state;
  output["ssid"] = connected ? WiFi.SSID() : connecting ? attempted_ssid : String();
  output["ip"] = connected ? WiFi.localIP().toString() : String();
  output["ap_ssid"] = WiFi.softAPSSID();
  output["ap_ip"] = WiFi.softAPIP().toString();
  output["max_networks"] = kMaxNetworks;
  JsonArray saved = output["networks"].to<JsonArray>();
  for (size_t index = 0; index < network_count; ++index) {
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = networks[index].ssid;
    item["secured"] = !networks[index].password.isEmpty();
  }
}

bool save(const String& ssid, const String& password, String& error) {
  if (!valid_credentials(ssid, password)) {
    error = "SSID must be 1-32 bytes; password must be empty or 8-63 bytes, without control characters";
    return false;
  }
  int existing = find_network(ssid);
  if (existing < 0 && network_count >= kMaxNetworks) {
    error = "Saved network limit reached (8)";
    return false;
  }
  JsonDocument document;
  JsonArray saved = document.to<JsonArray>();
  for (size_t index = 0; index < network_count; ++index) {
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = networks[index].ssid;
    item["password"] = static_cast<int>(index) == existing ? password : networks[index].password;
  }
  if (existing < 0) {
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = ssid;
    item["password"] = password;
  }
  if (!persist(document, error)) return false;
  size_t updated = existing >= 0 ? static_cast<size_t>(existing) : network_count++;
  networks[updated] = {ssid, password};
  if (WiFi.status() != WL_CONNECTED || WiFi.SSID() == ssid) schedule_connection(0);
  return true;
}

bool remove(const String& ssid, String& error) {
  int existing = find_network(ssid);
  if (existing < 0) {
    error = "Saved network not found";
    return false;
  }
  JsonDocument document;
  JsonArray saved = document.to<JsonArray>();
  for (size_t index = 0; index < network_count; ++index) {
    if (static_cast<int>(index) == existing) continue;
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = networks[index].ssid;
    item["password"] = networks[index].password;
  }
  if (!persist(document, error)) return false;
  bool reconnect = WiFi.status() != WL_CONNECTED || WiFi.SSID() == ssid;
  for (size_t index = existing; index + 1 < network_count; ++index) networks[index] = networks[index + 1];
  networks[--network_count] = {};
  next_network = 0;
  if (reconnect) schedule_connection(0);
  return true;
}

bool move(const String& ssid, int direction, String& error) {
  int existing = find_network(ssid);
  if (!ready || existing < 0 || (direction != -1 && direction != 1)) {
    error = "Invalid network priority move";
    return false;
  }
  int destination = existing + direction;
  if (destination < 0 || destination >= static_cast<int>(network_count)) {
    error = "Network is already at the priority boundary";
    return false;
  }
  JsonDocument document;
  JsonArray saved = document.to<JsonArray>();
  for (size_t index = 0; index < network_count; ++index) {
    size_t source = static_cast<int>(index) == existing ? destination :
      static_cast<int>(index) == destination ? existing : index;
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = networks[source].ssid;
    item["password"] = networks[source].password;
  }
  if (!persist(document, error)) return false;
  Network previous = networks[existing];
  networks[existing] = networks[destination];
  networks[destination] = previous;
  next_network = 0;
  if (WiFi.status() != WL_CONNECTED) schedule_connection(0);
  return true;
}

bool connect(const String& ssid, String& error) {
  int existing = find_network(ssid);
  if (!ready || existing < 0) {
    error = "Saved network not found";
    return false;
  }
  schedule_connection(existing);
  return true;
}
}