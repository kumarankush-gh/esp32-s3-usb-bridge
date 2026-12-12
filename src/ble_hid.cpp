#include "ble_hid.h"

#include <BLE.h>
#include <hid/HIDTypes.h>

#include <cstring>

#include "config.h"

namespace {

// One report ID per logical HID function. The host uses these to demultiplex
// the composite report descriptor below.
constexpr uint8_t kReportIdKeyboard = 1;
constexpr uint8_t kReportIdMouse = 2;
constexpr uint8_t kReportIdConsumer = 3;

// Composite report descriptor: keyboard + relative mouse + consumer control.
// clang-format off
const uint8_t kReportMap[] = {
  // Keyboard (Report ID 1): 8 modifier bits, reserved byte, 6 key slots.
  USAGE_PAGE(1),      0x01,
  USAGE(1),           0x06,
  COLLECTION(1),      0x01,
  REPORT_ID(1),       kReportIdKeyboard,
  USAGE_PAGE(1),      0x07,
  USAGE_MINIMUM(1),   0xE0,
  USAGE_MAXIMUM(1),   0xE7,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(1), 0x01,
  REPORT_SIZE(1),     0x01,
  REPORT_COUNT(1),    0x08,
  HIDINPUT(1),        0x02,
  REPORT_COUNT(1),    0x01,
  REPORT_SIZE(1),     0x08,
  HIDINPUT(1),        0x01,
  REPORT_COUNT(1),    0x06,
  REPORT_SIZE(1),     0x08,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(1), 0x65,
  USAGE_PAGE(1),      0x07,
  USAGE_MINIMUM(1),   0x00,
  USAGE_MAXIMUM(1),   0x65,
  HIDINPUT(1),        0x00,
  END_COLLECTION(0),

  // Mouse (Report ID 2): 5 buttons, X/Y, vertical wheel.
  USAGE_PAGE(1),      0x01,
  USAGE(1),           0x02,
  COLLECTION(1),      0x01,
  REPORT_ID(1),       kReportIdMouse,
  USAGE(1),           0x01,
  COLLECTION(1),      0x00,
  USAGE_PAGE(1),      0x09,
  USAGE_MINIMUM(1),   0x01,
  USAGE_MAXIMUM(1),   0x05,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(1), 0x01,
  REPORT_SIZE(1),     0x01,
  REPORT_COUNT(1),    0x05,
  HIDINPUT(1),        0x02,
  REPORT_SIZE(1),     0x03,
  REPORT_COUNT(1),    0x01,
  HIDINPUT(1),        0x01,
  USAGE_PAGE(1),      0x01,
  USAGE(1),           0x30,
  USAGE(1),           0x31,
  LOGICAL_MINIMUM(1), 0x81,
  LOGICAL_MAXIMUM(1), 0x7F,
  REPORT_SIZE(1),     0x08,
  REPORT_COUNT(1),    0x02,
  HIDINPUT(1),        0x06,
  USAGE(1),           0x38,
  LOGICAL_MINIMUM(1), 0x81,
  LOGICAL_MAXIMUM(1), 0x7F,
  REPORT_SIZE(1),     0x08,
  REPORT_COUNT(1),    0x01,
  HIDINPUT(1),        0x06,
  END_COLLECTION(0),
  END_COLLECTION(0),

  // Consumer control (Report ID 3): one 16-bit usage slot covers the full
  // consumer page (volume, transport, browser, brightness, ...).
  USAGE_PAGE(1),      0x0C,
  USAGE(1),           0x01,
  COLLECTION(1),      0x01,
  REPORT_ID(1),       kReportIdConsumer,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(2), 0xFF, 0x03,
  REPORT_SIZE(1),     0x10,
  REPORT_COUNT(1),    0x01,
  USAGE_PAGE(1),      0x0C,
  USAGE_MINIMUM(2),   0x00, 0x00,
  USAGE_MAXIMUM(2),   0xFF, 0x03,
  HIDINPUT(1),        0x00,
  END_COLLECTION(0),
};
// clang-format on

struct __attribute__((packed)) KeyboardReport {
  uint8_t modifiers;
  uint8_t reserved;
  uint8_t keys[6];
};

struct __attribute__((packed)) MouseReport {
  uint8_t buttons;
  int8_t x;
  int8_t y;
  int8_t wheel;
};

// GATT handles live for the lifetime of the program (single BLE device).
BLECharacteristic g_keyboardReport;
BLECharacteristic g_mouseReport;
BLECharacteristic g_consumerReport;

}  // namespace

void BleHid::begin(StatusState &status) {
  ready_ = false;
  connected_ = false;
  advertising_ = false;
  pendingDisconnect_ = false;

  BTStatus boot = BLE.begin(Config::BLE_DEVICE_NAME);
  if (!boot) {
    Serial.printf("[ble] init failed: %s\n", boot.toString());
    status.bleReady = false;
    return;
  }

  // Just Works pairing: encrypted link, no PIN, bonds persisted in NVS.
  // HID hosts require an encrypted link for input reports.
  BLESecurity security = BLE.getSecurity();
  security.setIOCapability(BLEIOCapability::NoInputNoOutput);
  security.setAuthenticationMode(/*bonding=*/true, /*mitm=*/false,
                                 /*secureConnection=*/true);

  BLEServer server = BLE.createServer();
  server.onConnect([this](BLEServer &srv, const BLEConnInfo &conn) {
    connected_ = true;
    advertising_ = false;
    // Ask for a short connection interval so mouse movement stays responsive.
    // Hosts may override this; it is a request, not a guarantee.
    BLEConnParams params{9, 12, 0, 400};  // 11.25-15 ms, 4 s supervision timeout
    srv.updateConnParams(conn.getHandle(), params);
    Serial.printf("[ble] connected: %s\n", conn.getAddress().toString().c_str());
  });
  server.onDisconnect([this](BLEServer &, const BLEConnInfo &, uint8_t reason) {
    connected_ = false;
    pendingDisconnect_ = true;
    BTStatus advStarted = BLE.startAdvertising();
    advertising_ = static_cast<bool>(advStarted);
    Serial.printf("[ble] disconnected (reason 0x%02X); re-advertising %s\n", reason,
                  advStarted ? "ok" : "failed");
  });

  BLEHIDDevice hid(server);
  hid.manufacturer("Ankush Kumar");
  hid.pnp(0x02, 0x303A, 0x4001, 0x0100);  // USB-IF vendor, Espressif VID range
  hid.hidInfo(0x00, 0x01);                // not localized, normally connectable
  hid.reportMap(kReportMap, sizeof(kReportMap));
  hid.setBatteryLevel(100);

  g_keyboardReport = hid.inputReport(kReportIdKeyboard);
  g_mouseReport = hid.inputReport(kReportIdMouse);
  g_consumerReport = hid.inputReport(kReportIdConsumer);

  BTStatus started = server.start();
  if (!started) {
    Serial.printf("[ble] server start failed: %s\n", started.toString());
    status.bleReady = false;
    return;
  }

  BLEAdvertising adv = BLE.getAdvertising();
  adv.setAppearance(BLE_APPEARANCE_HID_GENERIC);
  adv.setName(Config::BLE_DEVICE_NAME);
  adv.setScanResponse(true);
  BTStatus advStarted = adv.start();
  advertising_ = static_cast<bool>(advStarted);
  if (!advStarted) {
    Serial.printf("[ble] advertising failed: %s\n", advStarted.toString());
  }

  ready_ = true;
  status.bleReady = true;
  status.bleAdvertising = advertising_;
  status.bleName = Config::BLE_DEVICE_NAME;
  status.bleAddress = BLE.getAddress().toString();
  Serial.printf("[ble] advertising as \"%s\" (%s)\n", Config::BLE_DEVICE_NAME,
                status.bleAddress.c_str());
}

void BleHid::loop(StatusState &status) {
  if (pendingDisconnect_) {
    pendingDisconnect_ = false;
    if (onDisconnect_) onDisconnect_();
  }
  status.bleReady = ready_;
  status.bleConnected = connected_;
  status.bleAdvertising = advertising_;
}

bool BleHid::sendKeyboardReport(uint8_t modifiers, const uint8_t keys[6]) {
  if (!ready_ || !connected_) return false;
  KeyboardReport report;
  report.modifiers = modifiers;
  report.reserved = 0;
  memcpy(report.keys, keys, sizeof(report.keys));
  g_keyboardReport.setValue(reinterpret_cast<const uint8_t *>(&report), sizeof(report));
  return static_cast<bool>(g_keyboardReport.notify());
}

bool BleHid::sendMouseReport(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel) {
  if (!ready_ || !connected_) return false;
  MouseReport report;
  report.buttons = buttons;
  report.x = dx;
  report.y = dy;
  report.wheel = wheel;
  g_mouseReport.setValue(reinterpret_cast<const uint8_t *>(&report), sizeof(report));
  return static_cast<bool>(g_mouseReport.notify());
}

bool BleHid::sendConsumerUsage(uint16_t usage) {
  if (!ready_ || !connected_) return false;
  const uint8_t report[2] = {(uint8_t)(usage & 0xFF), (uint8_t)(usage >> 8)};
  g_consumerReport.setValue(report, sizeof(report));
  return static_cast<bool>(g_consumerReport.notify());
}
