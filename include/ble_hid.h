#pragma once

#include <Arduino.h>
#include <functional>
#include "status.h"

// BLE HID (HOGP) output. The ESP32-S3 exposes itself as a composite
// keyboard + mouse + consumer-control device over Bluetooth LE.
//
// Report/usage mapping stays in the existing Hid* wrappers; this class only
// sends already-mapped HID reports, so USB and BLE share one source of truth.
class BleHid {
public:
  void begin(StatusState &status);
  void loop(StatusState &status);

  bool isReady() const { return ready_; }
  bool isConnected() const { return connected_; }
  bool isAdvertising() const { return advertising_; }

  // Callbacks are invoked from the main loop, never from the BLE task.
  void setOnDisconnect(std::function<void()> cb) { onDisconnect_ = std::move(cb); }

  // Report senders. Return false when the BLE output is unavailable.
  bool sendKeyboardReport(uint8_t modifiers, const uint8_t keys[6]);
  bool sendMouseReport(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel);
  bool sendConsumerUsage(uint16_t usage);  // 0 releases the consumer key

private:
  bool ready_ = false;
  volatile bool connected_ = false;
  volatile bool advertising_ = false;
  volatile bool pendingDisconnect_ = false;
  std::function<void()> onDisconnect_;
};
