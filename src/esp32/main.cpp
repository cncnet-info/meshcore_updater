#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>

#ifdef UPDATER_OLED_SSD1306
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#endif

#include "../config.h"
#include "../dfu_legacy.h"
#include "../logger.h"
#include "../storage.h"
#include "../version.h"
#include "web_ui.h"
#include "wifi_manager.h"
#include "target_profiles.h"

namespace {
WebServer server(80);
portMUX_TYPE state_mutex = portMUX_INITIALIZER_UNLOCKED;
bool storage_ready = false;
bool running = false;
bool upload_active = false;
uint8_t progress = 0;
bool transfer_started = false;
uint32_t transfer_started_at = 0;
char state_text[160] = "Ready";
File upload_file;
String upload_error;
String upload_name;
size_t upload_bytes = 0;
char selected_firmware[98] = {};
constexpr size_t kMaxBundles = 16;
constexpr size_t kMaxZip = 1024 * 1024;
constexpr size_t kReserve = 96 * 1024;
constexpr const char* kDefaultConfig =
  "ble_name=\nble_mac=\nprn=8\nhigh_mtu=0\nretries=3\n"
  "retry_cooldown=5\nwedge_cooldown=60\nmin_rssi=-80\n"
  "tx_power=9\nscan_timeout=60\nscan_debug=0\n";

#ifdef UPDATER_OLED_SSD1306
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oled_ready = false;
uint8_t oled_address = 0;
uint32_t oled_last_poll = 0;
String oled_last_network;
String oled_last_ip;
bool oled_last_connected = false;

void begin_display() {
  if (!Wire.begin(13, 14)) {
    Serial.println("oled: I2C initialization failed");
    return;
  }
  Wire.setTimeOut(10);
  for (uint8_t address : {0x3c, 0x3d}) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      oled_address = address;
      break;
    }
  }
  if (!oled_address || !oled.begin(SSD1306_SWITCHCAPVCC, oled_address, false, false)) {
    Serial.println("oled: SSD1306 unavailable; continuing without display");
    Wire.end();
    return;
  }
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);
  oled_ready = true;
  Serial.printf("oled: SSD1306 at 0x%02X, SDA=13 SCL=14\n", oled_address);
}

void poll_display() {
  if (!oled_ready || millis() - oled_last_poll < 1000) return;
  oled_last_poll = millis();
  const bool connected = WiFi.status() == WL_CONNECTED;
  const String network = connected ? WiFi.SSID() : WiFi.softAPSSID();
  const String ip = (connected ? WiFi.localIP() : WiFi.softAPIP()).toString();
  if (network == oled_last_network && ip == oled_last_ip && connected == oled_last_connected) return;
  Wire.beginTransmission(oled_address);
  if (Wire.endTransmission() != 0) {
    oled_ready = false;
    Wire.end();
    Serial.println("oled: disconnected; display disabled until restart");
    return;
  }
  oled.clearDisplay();
  oled.setCursor(0, 0);
  oled.print("Meshcore Updater");
  oled.setCursor(0, 12);
  oled.print(connected ? "Wi-Fi connected" : "Access point");
  oled.setCursor(0, 24);
  oled.print(network.substring(0, 21));
  oled.setCursor(0, 34);
  oled.print(network.substring(21, 42));
  oled.setCursor(0, 52);
  oled.print("IP: ");
  oled.print(ip);
  oled.display();
  oled_last_network = network;
  oled_last_ip = ip;
  oled_last_connected = connected;
}
#endif

bool is_running() {
  portENTER_CRITICAL(&state_mutex);
  bool value = running;
  portEXIT_CRITICAL(&state_mutex);
  return value;
}

void set_state(const char* text) {
  portENTER_CRITICAL(&state_mutex);
  snprintf(state_text, sizeof(state_text), "%s", text);
  portEXIT_CRITICAL(&state_mutex);
}

void on_progress(uint8_t percent) {
  const uint32_t now = millis();
  portENTER_CRITICAL(&state_mutex);
  if (!transfer_started) {
    transfer_started_at = now;
    transfer_started = true;
  }
  progress = percent;
  snprintf(state_text, sizeof(state_text), "%s",
    percent == 100 ? "Validating and activating" : "Transferring firmware");
  portEXIT_CRITICAL(&state_mutex);
}

bool allowed_request() {
  String origin = server.header("Origin");
  return origin.isEmpty() || origin == "http://" + server.client().localIP().toString();
}

void reply_error(int code, const String& message) {
  JsonDocument document;
  document["error"] = message;
  String response;
  serializeJson(document, response);
  server.send(code, "application/json", response);
}

bool require_idle(bool require_storage = true) {
  if (!allowed_request()) {
    reply_error(403, "Origin rejected");
    return false;
  }
  if (is_running() || upload_active) {
    reply_error(409, "Updater is busy");
    return false;
  }
  if (require_storage && !storage_ready) {
    reply_error(503, "Storage is not mounted");
    return false;
  }
  return true;
}

bool valid_bundle_name(const String& name) {
  if (name.length() < 5 || name.length() > 96 || name[0] == '.') return false;
  String lower = name;
  lower.toLowerCase();
  if (!lower.endsWith(".zip")) return false;
  for (size_t index = 0; index < name.length(); ++index) {
    char character = name[index];
    if (!((character >= 'a' && character <= 'z') ||
          (character >= 'A' && character <= 'Z') ||
          (character >= '0' && character <= '9') ||
          strchr("-_. ()", character))) return false;
  }
  return true;
}

size_t list_bundles(JsonArray output = JsonArray()) {
  if (!storage_ready) return 0;
  size_t count = 0;
  File root = LittleFS.open("/");
  if (!root) return 0;
  File file = root.openNextFile();
  while (file) {
    String name = file.name();
    if (!file.isDirectory() && valid_bundle_name(name)) {
      ++count;
      if (!output.isNull()) {
        JsonObject item = output.add<JsonObject>();
        item["name"] = name;
        item["bytes"] = file.size();
      }
    }
    file.close();
    file = root.openNextFile();
  }
  return count;
}

void initialize_files() {
  LittleFS.remove("/.upload");
  LittleFS.remove("/.config.new");
  LittleFS.remove("/.target.new");
  if (!LittleFS.exists("/CONFIG.TXT")) {
    File output = LittleFS.open("/CONFIG.TXT", "w");
    if (output) output.print(kDefaultConfig);
  }
  config::load();
}

bool validate_bundle(const char* path, firmware_zip::Parsed* bundle, String& error) {
  char reason[128];
  bool valid = firmware_zip::parse(path, bundle, reason, sizeof(reason));
  if (!valid) error = reason;
  else if (!zip_reader::validate()) {
    error = "ZIP CRC, layout or compression check failed (STORE required)";
    valid = false;
  }
  else if (bundle->bin.size == 0 || bundle->dat.size == 0) {
    error = "Empty firmware or init packet";
    valid = false;
  } else if ((bundle->type & firmware_zip::TYPE_SOFTDEVICE) &&
             static_cast<uint64_t>(bundle->sd_size) + bundle->bl_size != bundle->bin.size) {
    error = "Firmware sizes do not match manifest";
    valid = false;
  }
  zip_reader::close();
  return valid;
}

void dfu_task(void*) {
  config::load();
  const config::Config& cfg = config::current();
  ble_scanner::begin(cfg.tx_power);
  ble_scanner::set_debug(cfg.scan_debug);
  dfu_legacy::set_progress_callback(on_progress);
  firmware_zip::Parsed bundle;
  char reason[128];
  bool success = false;
  logger::log("bundle: %s", selected_firmware);
  if (!firmware_zip::parse(selected_firmware, &bundle, reason, sizeof(reason))) {
    set_state(reason);
  } else {
    ble_gap_addr_t preferred = {};
    ble_gap_addr_t fixed = {};
    memcpy(fixed.addr, cfg.ble_mac, 6);
    bool have_preferred = false;
    uint8_t attempts = 0;
    uint8_t triggers = 0;
    while (attempts < cfg.retries) {
      portENTER_CRITICAL(&state_mutex);
      progress = 0;
      transfer_started = false;
      portEXIT_CRITICAL(&state_mutex);
      set_state("Scanning for target");
      ble_scanner::Target target;
      if (!ble_scanner::find_first(&target, static_cast<uint32_t>(cfg.scan_timeout) * 1000,
            cfg.ble_name, cfg.min_rssi, have_preferred ? &preferred : nullptr,
            !cfg.ble_name[0] && cfg.ble_mac_set ? &fixed : nullptr)) {
        set_state("Failed: target scan timed out");
        break;
      }
      logger::log("target: %02X:%02X:%02X:%02X:%02X:%02X '%s' rssi=%d",
        target.addr.addr[5], target.addr.addr[4], target.addr.addr[3],
        target.addr.addr[2], target.addr.addr[1], target.addr.addr[0], target.name, target.rssi);
      set_state("Connecting to target");
      dfu_legacy::Result result = dfu_legacy::run(target, bundle, cfg);
      portENTER_CRITICAL(&state_mutex);
      transfer_started = false;
      portEXIT_CRITICAL(&state_mutex);
      if (result == dfu_legacy::Result::kButtonlessTriggered) {
        if (++triggers > 3) {
          set_state("Failed: target did not enter bootloader");
          break;
        }
        preferred = target.addr;
        have_preferred = true;
        set_state("Waiting for target bootloader");
        delay(2000);
        continue;
      }
      have_preferred = false;
      if (result == dfu_legacy::Result::kOk) {
        success = true;
        break;
      }
      logger::log("dfu: attempt %u/%u result=%d", attempts + 1, cfg.retries, static_cast<int>(result));
      if (++attempts >= cfg.retries) {
        snprintf(reason, sizeof(reason), "Failed: DFU result %d; see log", static_cast<int>(result));
        set_state(reason);
        break;
      }
      set_state("Retry cooldown");
      delay(static_cast<uint32_t>(result == dfu_legacy::Result::kConnectFailed ?
        cfg.retry_cooldown : cfg.wedge_cooldown) * 1000);
    }
  }
  zip_reader::close();
  Bluefruit.disconnect(0);
  esp32_ble::poll();
  if (success) {
    set_state("Update completed");
  }
  logger::log("session: %s", success ? "SUCCESS" : "FAILED");
  portENTER_CRITICAL(&state_mutex);
  running = false;
  portEXIT_CRITICAL(&state_mutex);
  vTaskDelete(nullptr);
}

void upload_chunk() {
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    upload_error = "";
    upload_name = "";
    upload_bytes = 0;
    if (!allowed_request()) upload_error = "Origin rejected";
    else if (is_running() || upload_active) upload_error = "Updater is busy";
    else if (!storage_ready) upload_error = "Storage is not mounted";
    else if (upload.name != "firmware") upload_error = "Expected one firmware field";
    else {
      upload_name = upload.filename;
      if (!valid_bundle_name(upload_name)) upload_error = "ZIP name: 5-96 ASCII letters, digits, spaces, - _ . ( )";
      else if (!LittleFS.exists(("/" + upload_name).c_str()) && list_bundles() >= kMaxBundles)
        upload_error = "Bundle limit reached (16); delete an unused ZIP";
    }
    if (!upload_error.isEmpty()) return;
    esp32_ble::monitor_pause();
    upload_active = true;
    upload_file = LittleFS.open("/.upload", "w");
    if (!upload_file) upload_error = "Cannot create temporary file";
  } else if (upload.status == UPLOAD_FILE_WRITE && upload_error.isEmpty()) {
    size_t free_bytes = LittleFS.totalBytes() - LittleFS.usedBytes();
    if (upload_bytes + upload.currentSize > kMaxZip || free_bytes < upload.currentSize + kReserve) {
      upload_error = "ZIP too large or storage full";
    } else if (!upload_file || upload_file.write(upload.buf, upload.currentSize) != upload.currentSize) {
      upload_error = "Incomplete flash write";
    } else upload_bytes += upload.currentSize;
  } else if (upload.status == UPLOAD_FILE_END || upload.status == UPLOAD_FILE_ABORTED) {
    upload_file.close();
    if (upload.status == UPLOAD_FILE_ABORTED) {
      upload_error = "Upload aborted";
      LittleFS.remove("/.upload");
      upload_active = false;
    }
  }
}

void configure_routes() {
  const char* headers[] = {"Origin"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] {
    Serial.println("web: GET /");
    server.send_P(200, "text/html", kWebUi);
    Serial.println("web: page sent");
  });
  server.on("/settings", HTTP_GET, [] {
    server.send_P(200, "text/html", kWebUi);
  });
  server.on("/targets", HTTP_GET, [] {
    server.send_P(200, "text/html", kWebUi);
  });
  server.on("/firmware", HTTP_GET, [] {
    server.send_P(200, "text/html", kWebUi);
  });
  server.on("/api/status", HTTP_GET, [] {
    Serial.println("web: GET /api/status");
    JsonDocument document;
    char message[sizeof(state_text)];
    portENTER_CRITICAL(&state_mutex);
    bool active = running;
    uint8_t percent = progress;
    bool transferring = transfer_started;
    uint32_t started_at = transfer_started_at;
    memcpy(message, state_text, sizeof(message));
    portEXIT_CRITICAL(&state_mutex);
    document["running"] = active;
    document["progress"] = percent;
    document["state"] = message;
    document["version"] = UPDATER_VERSION;
    document["eta_seconds"] = nullptr;
    uint32_t elapsed = millis() - started_at;
    if (active && transferring && percent > 0 && percent < 100 && elapsed >= 3000) {
      document["eta_seconds"] = static_cast<uint32_t>(
        (static_cast<uint64_t>(elapsed) * (100 - percent) + percent * 1000 - 1) /
        (percent * 1000));
    }
    document["storage_ready"] = storage_ready;
    document["flash_bytes"] = ESP.getFlashChipSize();
    document["total_bytes"] = storage_ready ? LittleFS.totalBytes() : 0;
    document["free_bytes"] = storage_ready ? LittleFS.totalBytes() - LittleFS.usedBytes() : 0;
    list_bundles(document["bundles"].to<JsonArray>());
    document["active_bundle"] = selected_firmware[0] ? selected_firmware + 1 : "";
    wifi_manager::status(document["wifi"].to<JsonObject>());
    esp32_ble::monitor_status(document["signal"].to<JsonObject>(), active || upload_active);
    String response;
    serializeJson(document, response);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", response);
  });
  server.on("/api/config", HTTP_GET, [] {
    File file = LittleFS.open("/CONFIG.TXT", "r");
    if (!file) return reply_error(404, "Configuration not available");
    server.streamFile(file, "text/plain");
  });
  server.on("/api/wifi", HTTP_POST, [] {
    if (!require_idle(false)) return;
    String body = server.arg("plain");
    if (body.isEmpty() || body.length() > 512) return reply_error(400, "Invalid Wi-Fi settings size");
    JsonDocument document;
    if (deserializeJson(document, body) || !document["ssid"].is<String>() ||
        !document["password"].is<String>()) return reply_error(400, "SSID and password are required");
    String ssid = document["ssid"].as<String>();
    String password = document["password"].as<String>();
    if (ssid.length() != document["ssid"].as<JsonString>().size() ||
        password.length() != document["password"].as<JsonString>().size())
      return reply_error(400, "Wi-Fi settings contain null characters");
    String error;
    if (!wifi_manager::save(ssid, password, error)) return reply_error(400, error);
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/wifi", HTTP_DELETE, [] {
    if (!require_idle(false)) return;
    String error;
    if (!wifi_manager::remove(server.arg("ssid"), error)) return reply_error(400, error);
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/wifi/priority", HTTP_POST, [] {
    if (!require_idle(false)) return;
    String body = server.arg("plain");
    if (body.isEmpty() || body.length() > 256) return reply_error(400, "Invalid priority request size");
    JsonDocument document;
    if (deserializeJson(document, body) || !document["ssid"].is<String>() ||
        !document["direction"].is<int>()) return reply_error(400, "SSID and direction are required");
    String ssid = document["ssid"].as<String>();
    if (ssid.length() != document["ssid"].as<JsonString>().size())
      return reply_error(400, "SSID contains null characters");
    String error;
    if (!wifi_manager::move(ssid, document["direction"].as<int>(), error)) return reply_error(400, error);
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/wifi/connect", HTTP_POST, [] {
    if (!require_idle(false)) return;
    String ssid = server.arg("plain");
    if (ssid.isEmpty() || ssid.length() > 32) return reply_error(400, "Invalid SSID");
    String error;
    if (!wifi_manager::connect(ssid, error)) return reply_error(400, error);
    server.send(202, "application/json", "{\"ok\":true}");
  });
  server.on("/api/config", HTTP_POST, [] {
    if (!require_idle()) return;
    String text = server.arg("plain");
    String error;
    if (!config::validate_text(text, error)) return reply_error(400, error);
    if (!config::save_text(text, error)) return reply_error(500, error);
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/targets", HTTP_GET, [] {
    if (!storage_ready) return reply_error(503, "Storage is not mounted");
    JsonDocument document;
    String error;
    if (!target_profiles::list(document.to<JsonObject>(), error)) return reply_error(500, error);
    String response;
    serializeJson(document, response);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", response);
  });
  server.on("/api/target", HTTP_GET, [] {
    if (!storage_ready) return reply_error(503, "Storage is not mounted");
    String value = server.arg("id");
    int id = value.toInt();
    if (value != String(id)) return reply_error(400, "Invalid target slot");
    JsonDocument document;
    String error;
    if (!target_profiles::get(id, document, error)) return reply_error(404, error);
    String response;
    serializeJson(document, response);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", response);
  });
  server.on("/api/target", HTTP_POST, [] {
    if (!require_idle()) return;
    String body = server.arg("plain");
    if (body.isEmpty() || body.length() > 25000) return reply_error(400, "Invalid target profile size");
    JsonDocument document;
    if (deserializeJson(document, body) || !document["id"].is<int>() ||
        !document["name"].is<String>() || !document["config"].is<String>())
      return reply_error(400, "Target id, name and configuration are required");
    int id = document["id"].as<int>();
    String name = document["name"].as<String>();
    String text = document["config"].as<String>();
    if (name.length() != document["name"].as<JsonString>().size() ||
        text.length() != document["config"].as<JsonString>().size())
      return reply_error(400, "Target profile contains null characters");
    String error;
    if (!target_profiles::save(id, name, text, error)) return reply_error(400, error);
    server.send(200, "application/json", "{\"id\":" + String(id) + "}");
  });
  server.on("/api/target", HTTP_DELETE, [] {
    if (!require_idle()) return;
    String value = server.arg("id");
    int id = value.toInt();
    if (value != String(id)) return reply_error(400, "Invalid target slot");
    String error;
    if (!target_profiles::remove(id, error)) return reply_error(400, error);
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/upload", HTTP_POST, [] {
    upload_file.close();
    if (upload_error.isEmpty() && (!upload_active || !upload_bytes)) upload_error = "No firmware uploaded";
    if (upload_error.isEmpty()) {
      firmware_zip::Parsed bundle;
      validate_bundle("/.upload", &bundle, upload_error);
    }
    if (upload_error.isEmpty() && !LittleFS.rename("/.upload", ("/" + upload_name).c_str())) upload_error = "Cannot commit ZIP";
    if (!upload_error.isEmpty() && upload_active) LittleFS.remove("/.upload");
    upload_active = false;
    if (!upload_error.isEmpty()) return reply_error(400, upload_error);
    set_state("Firmware ready");
    JsonDocument response;
    response["name"] = upload_name;
    String body;
    serializeJson(response, body);
    server.send(200, "application/json", body);
  }, upload_chunk);
  server.on("/api/bundle", HTTP_DELETE, [] {
    if (!require_idle()) return;
    String name = server.arg("name");
    if (!valid_bundle_name(name)) return reply_error(400, "Invalid ZIP name");
    String path = "/" + name;
    if (!LittleFS.exists(path.c_str())) return reply_error(404, "ZIP not found");
    if (!storage::delete_file(path.c_str())) return reply_error(500, "Cannot delete ZIP");
    set_state("Firmware removed");
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/start", HTTP_POST, [] {
    if (!require_idle()) return;
    String name = server.arg("plain");
    if (!valid_bundle_name(name)) return reply_error(400, "Select a stored ZIP before starting");
    String path = "/" + name;
    config::load();
    if (!config::current().ble_name[0] && !config::current().ble_mac_set)
      return reply_error(400, "Set ble_name or ble_mac before starting");
    firmware_zip::Parsed bundle;
    String error;
    if (!validate_bundle(path.c_str(), &bundle, error)) return reply_error(400, error);
    File session_log = LittleFS.open("/LOG.TXT", "w");
    if (!session_log) return reply_error(500, "Cannot clear session log");
    session_log.close();
    logger::start_session();
    esp32_ble::monitor_pause();
    snprintf(selected_firmware, sizeof(selected_firmware), "%s", path.c_str());
    portENTER_CRITICAL(&state_mutex);
    running = true;
    progress = 0;
    transfer_started = false;
    portEXIT_CRITICAL(&state_mutex);
    set_state("Starting DFU");
    if (xTaskCreate(dfu_task, "legacy-dfu", 12288, nullptr, 1, nullptr) != pdPASS) {
      portENTER_CRITICAL(&state_mutex);
      running = false;
      portEXIT_CRITICAL(&state_mutex);
      set_state("Failed: insufficient memory for DFU task");
      return reply_error(503, "Cannot create DFU task");
    }
    server.send(202, "application/json", "{\"ok\":true}");
  });
  server.on("/api/log", HTTP_GET, [] {
    File file = LittleFS.open("/LOG.TXT", "r");
    if (!file) return server.send(200, "text/plain", "");
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(file, "text/plain");
  });
  server.on("/api/format", HTTP_POST, [] {
    if (!allowed_request()) return reply_error(403, "Origin rejected");
    if (is_running() || upload_active || storage_ready) return reply_error(409, "Formatting not allowed");
    if (!LittleFS.format() || !storage::begin()) return reply_error(500, "Format failed");
    storage_ready = true;
    initialize_files();
    set_state("Ready");
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.onNotFound([] { reply_error(404, "Not found"); });
}
}

void setup() {
  Serial.begin(115200);
  storage_ready = storage::begin();
  if (storage_ready) initialize_files();
  else set_state("Storage needs initialization");
  constexpr const char* password = "meshcore";
  uint32_t identifier = static_cast<uint32_t>(ESP.getEfuseMac() >> 24);
  char ssid[32];
  snprintf(ssid, sizeof(ssid), "NRF-Updater-%06lX", static_cast<unsigned long>(identifier & 0xffffff));
  WiFi.persistent(false);
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t) {
    if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) Serial.println("wifi: AP client connected");
    else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) Serial.println("wifi: AP client disconnected");
  });
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(ssid, password, 1, false, 1)) {
    Serial.println("WiFi AP startup failed");
    return;
  }
  Serial.printf("\nSSID: %s\nPassword: %s\nURL: http://192.168.4.1\n", ssid, password);
  wifi_manager::begin();
#ifdef UPDATER_OLED_SSD1306
  begin_display();
#endif
  configure_routes();
  server.begin();
  Serial.printf("web: listening on %s:80\n", WiFi.softAPIP().toString().c_str());
}

void loop() {
  server.handleClient();
  wifi_manager::poll(is_running() || upload_active);
  esp32_ble::monitor_poll(is_running() || upload_active);
#ifdef UPDATER_OLED_SSD1306
  if (!is_running() && !upload_active) poll_display();
#endif
  delay(2);
}