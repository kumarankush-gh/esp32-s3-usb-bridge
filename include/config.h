#pragma once

#include <Arduino.h>

namespace Config {
constexpr const char *FIRMWARE_VERSION = "0.4.0";
constexpr const char *AP_SSID = "esp32 keyboard";
constexpr const char *AP_PASS = "ankush007"; // WPA2 requires >=8 chars
constexpr const char *MDNS_HOST = "esp32-kb";
constexpr const char *BLE_DEVICE_NAME = "ESP32 KB Bridge";

// Soft control gate for the web API (LAN hardening). Clients must send this
// value in the "X-Control-Pin" header. Set to "" to disable the check.
constexpr const char *CONTROL_PIN = "1234";

// OTA (over Wi-Fi) password. OTA uses mDNS host Config::MDNS_HOST.
constexpr const char *OTA_PASSWORD = "ankush007";
constexpr uint16_t OTA_PORT = 3232;

// Output mode: which HID transport(s) receive input.
enum class OutputMode : uint8_t { Both = 0, UsbOnly = 1, BleOnly = 2 };
constexpr OutputMode DEFAULT_OUTPUT_MODE = OutputMode::Both;

constexpr uint16_t HTTP_PORT = 80;
constexpr uint16_t WS_PORT = 81;

constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;
constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 5000;
constexpr uint32_t STA_FALLBACK_TO_AP_MS = 60000;
constexpr uint32_t STATUS_BROADCAST_MS = 1000;
constexpr uint32_t WS_HEARTBEAT_TIMEOUT_MS = 15000;

constexpr size_t MAX_WS_MESSAGE = 512;
}