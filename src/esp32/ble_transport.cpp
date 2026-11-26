#include "ble_transport.h"
#include "../ble_scanner.h"
#include "../logger.h"
#include "../config.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace {
NimBLEClient* client = nullptr;
NimBLERemoteService* service = nullptr;
void (*connected_callback)(uint16_t) = nullptr;
void (*disconnected_callback)(uint16_t, uint8_t) = nullptr;
bool debug_scan = false;
bool ble_initialized = false;
bool monitor_scanning = false;
bool monitor_enabled = false;
bool monitor_seen = false;
bool monitor_failed = false;
uint8_t monitor_mac[6] = {};
uint8_t observed_mac[6] = {};
int monitor_rssi = 0;
uint32_t monitor_last_seen = 0;
uint32_t monitor_next_scan = 0;
uint32_t monitor_sequence = 0;

struct Event {
  BLEClientCharacteristic* characteristic;
  uint8_t bytes[20];
  uint16_t length;
};
QueueHandle_t events = nullptr;

class ClientCallbacks : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*) override {
    Event event = {};
    xQueueSend(events, &event, 0);
  }
} client_callbacks;

bool matches_mac(const uint8_t* candidate, const uint8_t* base) {
  if (!memcmp(candidate, base, 6)) return true;
  uint8_t incremented[6];
  memcpy(incremented, base, 6);
  for (size_t index = 0; index < 6; ++index) {
    if (++incremented[index] != 0) break;
  }
  return !memcmp(candidate, incremented, 6);
}

bool matches_name(const std::string& name, const char* filter) {
  String remaining(filter);
  while (remaining.length()) {
    int separator = remaining.indexOf('|');
    String part = separator < 0 ? remaining : remaining.substring(0, separator);
    part.trim();
    if (part.length() && name.find(part.c_str()) != std::string::npos) return true;
    if (separator < 0) break;
    remaining = remaining.substring(separator + 1);
  }
  return false;
}
}

EspBluefruit Bluefruit;

namespace esp32_ble {
void monitor_pause() {
  if (!monitor_scanning) return;
  NimBLEDevice::getScan()->stop();
  NimBLEDevice::getScan()->clearResults();
  monitor_scanning = false;
}

void monitor_poll(bool paused) {
  if (paused) {
    monitor_pause();
    return;
  }
  const config::Config& cfg = config::current();
  if (monitor_enabled != cfg.ble_mac_set || memcmp(monitor_mac, cfg.ble_mac, 6)) {
    monitor_pause();
    monitor_enabled = cfg.ble_mac_set;
    memcpy(monitor_mac, cfg.ble_mac, 6);
    monitor_seen = false;
    monitor_failed = false;
    monitor_next_scan = millis();
  }
  if (!monitor_enabled) return;
  if (!ble_initialized) ble_scanner::begin(cfg.tx_power);
  NimBLEScan* scan = NimBLEDevice::getScan();
  if (monitor_scanning) {
    if (scan->isScanning()) return;
    NimBLEScanResults results = scan->getResults();
    for (int index = 0; index < results.getCount(); ++index) {
      NimBLEAdvertisedDevice device = results.getDevice(index);
      NimBLEAddress address = device.getAddress();
      if (!matches_mac(address.getNative(), monitor_mac)) continue;
      monitor_rssi = device.getRSSI();
      memcpy(observed_mac, address.getNative(), 6);
      monitor_last_seen = millis();
      monitor_seen = true;
      ++monitor_sequence;
      break;
    }
    scan->clearResults();
    monitor_scanning = false;
    monitor_next_scan = millis() + 1000;
  }
  if (static_cast<int32_t>(millis() - monitor_next_scan) < 0) return;
  monitor_scanning = scan->start(1, nullptr, false);
  monitor_failed = !monitor_scanning;
  if (monitor_failed) monitor_next_scan = millis() + 3000;
}

void monitor_status(JsonObject output, bool paused) {
  output["enabled"] = monitor_enabled;
  output["paused"] = paused;
  output["scan_error"] = monitor_failed;
  output["sequence"] = monitor_sequence;
  char address[18];
  snprintf(address, sizeof(address), "%02X:%02X:%02X:%02X:%02X:%02X",
    monitor_mac[5], monitor_mac[4], monitor_mac[3], monitor_mac[2], monitor_mac[1], monitor_mac[0]);
  output["target_mac"] = monitor_enabled ? address : "";
  output["seen"] = monitor_seen;
  output["fresh"] = monitor_seen && !paused && millis() - monitor_last_seen < 10000;
  if (monitor_seen) {
    output["rssi"] = monitor_rssi;
    output["last_seen_ms"] = static_cast<uint32_t>(millis() - monitor_last_seen);
    snprintf(address, sizeof(address), "%02X:%02X:%02X:%02X:%02X:%02X",
      observed_mac[5], observed_mac[4], observed_mac[3], observed_mac[2], observed_mac[1], observed_mac[0]);
    output["observed_mac"] = address;
  }
}

void poll() {
  Event event;
  while (events && xQueueReceive(events, &event, 0) == pdTRUE) {
    if (event.characteristic) event.characteristic->deliver(event.bytes, event.length);
    else if (disconnected_callback) disconnected_callback(0, 0);
  }
}

void prepare(bool high_mtu) {
  poll();
  if (client && client->isConnected()) {
    client->disconnect();
    uint32_t started = millis();
    while (client->isConnected() && millis() - started < 3000) delay(10);
  }
  poll();
  if (events) xQueueReset(events);
  service = nullptr;
  NimBLEDevice::setMTU(high_mtu ? 247 : 23);
}
}

bool BLEClientService::discover(uint16_t) {
  service = client ? client->getService(uuid_) : nullptr;
  return service != nullptr;
}

bool BLEClientCharacteristic::discover() {
  characteristic_ = service ? service->getCharacteristic(uuid_) : nullptr;
  return characteristic_ != nullptr;
}

bool BLEClientCharacteristic::enableNotify() {
  if (!characteristic_) return false;
  return characteristic_->subscribe(true,
    [this](NimBLERemoteCharacteristic*, uint8_t* bytes, size_t length, bool) {
      Event event = {};
      event.characteristic = this;
      event.length = length > sizeof(event.bytes) ? sizeof(event.bytes) : length;
      memcpy(event.bytes, bytes, event.length);
      xQueueSend(events, &event, 0);
    }, true);
}

int BLEClientCharacteristic::write_resp(const uint8_t* bytes, size_t length) {
  esp32_ble::poll();
  return characteristic_ && client->isConnected() &&
    characteristic_->writeValue(bytes, length, true) ? length : 0;
}

int BLEClientCharacteristic::write(const uint8_t* bytes, size_t length) {
  esp32_ble::poll();
  bool ok = characteristic_ && client->isConnected() &&
    characteristic_->writeValue(bytes, length, false);
  delay(1);
  return ok ? length : 0;
}

int BLEClientCharacteristic::read(uint8_t* bytes, size_t length) {
  if (!characteristic_) return 0;
  NimBLEAttValue value = characteristic_->readValue();
  size_t count = value.size() < length ? value.size() : length;
  memcpy(bytes, value.data(), count);
  return count;
}

uint16_t BLEConnection::getMtu() { return client ? client->getMTU() : 23; }
void EspCentral::setConnectCallback(void (*callback)(uint16_t)) { connected_callback = callback; }
void EspCentral::setDisconnectCallback(void (*callback)(uint16_t, uint8_t)) { disconnected_callback = callback; }

bool EspCentral::connect(const ble_gap_addr_t* address) {
  if (!events) return false;
  if (!client) {
    client = NimBLEDevice::createClient();
    if (!client) return false;
    client->setClientCallbacks(&client_callbacks, false);
    client->setConnectTimeout(10);
    client->setConnectionParams(12, 24, 0, 400);
  }
  ble_addr_t native_address = {};
  memcpy(native_address.val, address->addr, sizeof(native_address.val));
  native_address.type = address->addr_type;
  NimBLEAddress peer(native_address);
  logger::log("ble: connecting to %s type=%u", peer.toString().c_str(), peer.getType());
  if (!client->connect(peer)) return false;
  if (connected_callback) connected_callback(0);
  return true;
}

void EspBluefruit::disconnect(uint16_t) {
  if (client) client->disconnect();
}

namespace ble_scanner {
void begin(int8_t tx_power_dbm) {
  if (!events) events = xQueueCreate(16, sizeof(Event));
  if (!ble_initialized) {
    NimBLEDevice::init("NRF-Updater");
    ble_initialized = true;
  }
  esp_power_level_t power = ESP_PWR_LVL_P3;
  if (tx_power_dbm <= -12) power = ESP_PWR_LVL_N12;
  else if (tx_power_dbm <= -9) power = ESP_PWR_LVL_N9;
  else if (tx_power_dbm <= -6) power = ESP_PWR_LVL_N6;
  else if (tx_power_dbm <= -3) power = ESP_PWR_LVL_N3;
  else if (tx_power_dbm <= 0) power = ESP_PWR_LVL_N0;
  else if (tx_power_dbm >= 9) power = ESP_PWR_LVL_P9;
  else if (tx_power_dbm >= 6) power = ESP_PWR_LVL_P6;
  NimBLEDevice::setPower(power);
  NimBLEDevice::getScan()->setActiveScan(true);
  NimBLEDevice::getScan()->setInterval(100);
  NimBLEDevice::getScan()->setWindow(90);
  NimBLEDevice::getScan()->setMaxResults(64);
}

void set_debug(bool enabled) { debug_scan = enabled; }

bool find_first(Target* out, uint32_t timeout_ms, const char* name_filter,
                int8_t min_rssi, const ble_gap_addr_t* prefer_mac,
                const ble_gap_addr_t* target_mac) {
  uint32_t started = millis();
  NimBLEScan* scan = NimBLEDevice::getScan();
  const NimBLEUUID uuid("00001530-1212-efde-1523-785feabcd123");
  do {
    esp32_ble::poll();
    NimBLEScanResults results = scan->start(1, false);
    for (int index = 0; index < results.getCount(); ++index) {
      NimBLEAdvertisedDevice device = results.getDevice(index);
      if (device.getRSSI() < min_rssi) continue;
      NimBLEAddress address = device.getAddress();
      bool preferred = prefer_mac && matches_mac(address.getNative(), prefer_mac->addr);
      bool named = name_filter && name_filter[0];
      bool accepted = preferred || (named ? matches_name(device.getName(), name_filter) :
        target_mac ? matches_mac(address.getNative(), target_mac->addr) : device.isAdvertisingService(uuid));
      if (debug_scan) logger::log("scan: %s rssi=%d accepted=%d", address.toString().c_str(), device.getRSSI(), accepted);
      if (!accepted) continue;
      memcpy(out->addr.addr, address.getNative(), 6);
      out->addr.addr_type = address.getType();
      out->rssi = device.getRSSI();
      snprintf(out->name, sizeof(out->name), "%s", device.getName().c_str());
      scan->clearResults();
      return true;
    }
    scan->clearResults();
    delay(10);
  } while (timeout_ms == 0 || millis() - started < timeout_ms);
  return false;
}
}