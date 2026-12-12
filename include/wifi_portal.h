#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include "config.h"
#include "status.h"

class WifiPortal {
public:
  void begin(StatusState &status);
  void loop(StatusState &status);
  bool saveCredentials(const String &ssid, const String &password, StatusState &status);
  bool hasSavedCredentials() const;
  String savedSsid() const { return savedSsid_; }
  void clearCredentials(StatusState &status);
  void startApMode(StatusState &status, const char *reason = nullptr);
  void tryStaConnect(StatusState &status);

private:
  void loadCredentials();
  void applyMdns(StatusState &status);

  Preferences prefs_;
  String savedSsid_;
  String savedPass_;
  bool hasCreds_ = false;
  uint32_t connectStartedMs_ = 0;
  uint32_t lastRetryMs_ = 0;
  uint32_t staDisconnectedSinceMs_ = 0;
  bool mdnsStarted_ = false;
};