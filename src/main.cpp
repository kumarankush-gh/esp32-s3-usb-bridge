#include <Arduino.h>
#include <ArduinoOTA.h>

#include "auth.h"
#include "config.h"
#include "ble_hid.h"
#include "hid_keyboard.h"
#include "hid_media.h"
#include "hid_mouse.h"
#include "hid_output.h"
#include "input_controller.h"
#include "status.h"
#include "web_app.h"
#include "wifi_portal.h"

namespace {
StatusState g_status;
HidOutput g_output;
BleHid g_ble;
HidKeyboard g_hid;
HidMouse g_mouse;
HidMedia g_media;
WifiPortal g_wifi;
WebApp g_web;
InputController g_input;
AuthManager g_auth;

uint32_t g_lastStatusLogMs = 0;

void releaseHidInputs() {
  g_hid.releaseAll();
  g_mouse.releaseAll();
  g_media.releaseAll();
}

void maybeStartOta() {
  if (g_status.otaReady || !g_status.staConnected) return;
  ArduinoOTA.setPort(Config::OTA_PORT);
  ArduinoOTA.setHostname(Config::MDNS_HOST);
  ArduinoOTA.setPassword(Config::OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    Serial.println("[ota] update starting; releasing all inputs");
    releaseHidInputs();
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    static unsigned int lastPct = 0;
    unsigned int pct = total ? (progress * 100 / total) : 0;
    if (pct != lastPct) {
      lastPct = pct;
      Serial.printf("[ota] %u%%\n", pct);
    }
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("[ota] error %u\n", (unsigned)error);
  });
  ArduinoOTA.begin();
  g_status.otaReady = true;
  Serial.printf("[ota] ready at %s.local:%u\n", Config::MDNS_HOST, Config::OTA_PORT);
}
}

void setup() {
  // USB CDC is disabled in build flags (HID-only). Serial may not be available on native USB port.
  Serial.begin(115200);
  delay(200);

  g_status.wifiMode = WifiModeState::Boot;
  g_status.hidReady = false;

  // Load the persisted output route before HID wrappers start using it.
  g_output.begin(g_status);

  // Order matters: keyboard starts TinyUSB after all HID instances have
  // registered themselves at static-init time.
  g_hid.begin(g_output, g_ble);
  g_mouse.begin(g_output, g_ble);
  g_media.begin(g_output, g_ble);

  g_wifi.begin(g_status);

  // BLE HID is independent of USB; both backends may be active at once.
  g_ble.begin(g_status);
  g_ble.setOnDisconnect([]() {
    // The link is gone, so clear local pressed state and release USB too.
    // Hosts may otherwise keep a key held after a reconnect.
    releaseHidInputs();
    g_status.lastError = "ble_disconnected_release_all";
    g_status.lastKey = "release_all(ble_disconnect)";
    g_status.lastKeyMs = millis();
  });
  g_status.hidReady = g_hid.isReady();

  g_input.begin(g_hid, g_mouse, g_media, g_status, g_output);
  g_auth.begin(g_status);
  g_auth.setOnLock([](const char *reason) { g_input.lockSession(reason ? reason : "auth_lock"); });
  g_web.begin(g_status, g_wifi, g_hid, g_input, g_output, g_auth);

  Serial.println();
  Serial.println("=== ESP32-S3 USB/BLE Keyboard Bridge ===");
  Serial.println("USB mode: composite HID (keyboard + mouse + media), native USB-OTG port");
  Serial.println("BLE mode: HID over GATT (keyboard + mouse + media), pair from the target device");
  Serial.println("If USB HID doesn't appear, use the board's native USB-OTG port (not UART/COM port).");
  Serial.printf("AP SSID: %s\n", Config::AP_SSID);
  Serial.printf("BLE name: %s\n", Config::BLE_DEVICE_NAME);
  Serial.printf("mDNS (STA): http://%s.local/ (if supported on your network)\n", Config::MDNS_HOST);
  Serial.printf("Output mode: %s\n", HidOutput::modeName(g_output.mode()));
  if (g_auth.pinIsDefault()) {
    Serial.println("[auth] default PIN active; change it from the web UI security card");
  }
  Serial.printf("Auto-lock: %lu minutes without input\n", (unsigned long)(Config::AUTO_LOCK_MS / 60000UL));
}

void loop() {
  g_wifi.loop(g_status);
  g_ble.loop(g_status);
  g_status.hidReady = g_hid.isReady();
  maybeStartOta();
  if (g_status.otaReady) ArduinoOTA.handle();
  g_web.loop();
  g_input.loop();
  g_auth.loop(g_status, g_input.lastInputMs());

  const uint32_t now = millis();
  if (now - g_lastStatusLogMs >= 5000) {
    g_lastStatusLogMs = now;
    Serial.printf("[status] mode=%s sta=%d ip=%s ota=%d ws=%d hid=%d out=%s ble=%d/%d/%d pressed=%u mouse=%s media=%s err=%s\n",
                  wifiModeToString(g_status.wifiMode),
                  g_status.staConnected ? 1 : 0,
                  g_status.ip.c_str(),
                  g_status.otaReady ? 1 : 0,
                  g_status.wsClientConnected ? 1 : 0,
                  g_status.hidReady ? 1 : 0,
                  HidOutput::modeName(g_status.outputMode),
                  g_status.bleReady ? 1 : 0,
                  g_status.bleAdvertising ? 1 : 0,
                  g_status.bleConnected ? 1 : 0,
                  (unsigned)g_hid.pressedCount(),
                  g_mouse.pressedListCsv().c_str(),
                  g_media.pressedCode().c_str(),
                  g_status.lastError.c_str());
  }
}
