#pragma once

#include <Arduino.h>
#include "config.h"

enum class WifiModeState : uint8_t {
  Boot,
  ApConfig,
  StaConnecting,
  StaReady,
  StaFallbackAp,
};

struct StatusState {
  WifiModeState wifiMode = WifiModeState::Boot;
  bool staConnected = false;
  bool apActive = false;
  bool wsClientConnected = false;
  bool hidReady = false;
  bool otaReady = false;
  bool captureEnabled = false; // client-side focus state (reported/derived)
  // Web auth state (PIN/token).
  bool authLocked = true;
  bool authPinIsDefault = true;
  uint32_t authAutoLockMs = Config::AUTO_LOCK_MS;
  // Output routing (USB / Bluetooth) and BLE state.
  Config::OutputMode outputMode = Config::DEFAULT_OUTPUT_MODE;
  bool bleReady = false;
  bool bleAdvertising = false;
  bool bleConnected = false;
  String bleName;
  String bleAddress;
  String ssid;
  String ip;
  String lastError;
  uint32_t lastKeyMs = 0;
  String lastKey;
};

const char *wifiModeToString(WifiModeState mode);