#pragma once

#include <Arduino.h>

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
  String ssid;
  String ip;
  String lastError;
  uint32_t lastKeyMs = 0;
  String lastKey;
};

const char *wifiModeToString(WifiModeState mode);