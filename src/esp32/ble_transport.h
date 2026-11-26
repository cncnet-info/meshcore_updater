#pragma once

#include <NimBLEDevice.h>
#include <ArduinoJson.h>

struct ble_gap_addr_t {
  uint8_t addr[6];
  uint8_t addr_type;
};

constexpr uint16_t BLE_CONN_HANDLE_INVALID = 0xffff;

class BLEUuid : public NimBLEUUID {
public:
  explicit BLEUuid(const uint8_t* bytes) : NimBLEUUID(bytes, 16, false) {}
};

class BLEClientService {
public:
  explicit BLEClientService(const BLEUuid& uuid) : uuid_(uuid) {}
  void begin() {}
  bool discover(uint16_t handle);
private:
  NimBLEUUID uuid_;
};

class BLEClientCharacteristic {
public:
  using NotifyCallback = void (*)(BLEClientCharacteristic*, uint8_t*, uint16_t);
  explicit BLEClientCharacteristic(const BLEUuid& uuid) : uuid_(uuid) {}
  void begin() { characteristic_ = nullptr; }
  bool discover();
  void setNotifyCallback(NotifyCallback callback) { callback_ = callback; }
  bool enableNotify();
  int write_resp(const uint8_t* bytes, size_t length);
  int write(const uint8_t* bytes, size_t length);
  int read(uint8_t* bytes, size_t length);
  void deliver(uint8_t* bytes, uint16_t length) {
    if (callback_) callback_(this, bytes, length);
  }
private:
  NimBLEUUID uuid_;
  NimBLERemoteCharacteristic* characteristic_ = nullptr;
  NotifyCallback callback_ = nullptr;
};

class BLEConnection {
public:
  void requestMtuExchange(uint16_t) {}
  uint16_t getMtu();
};

class EspCentral {
public:
  void setConnectCallback(void (*callback)(uint16_t));
  void setDisconnectCallback(void (*callback)(uint16_t, uint8_t));
  bool connect(const ble_gap_addr_t* address);
};

class EspBluefruit {
public:
  EspCentral Central;
  BLEConnection* Connection(uint16_t) { return &connection_; }
  void disconnect(uint16_t);
private:
  BLEConnection connection_;
};

extern EspBluefruit Bluefruit;

namespace esp32_ble {
void prepare(bool high_mtu);
void poll();
void monitor_poll(bool paused);
void monitor_pause();
void monitor_status(JsonObject output, bool paused);
}