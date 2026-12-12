#include "wifi_portal.h"

#include <ESPmDNS.h>

void WifiPortal::begin(StatusState &status) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(100);
  loadCredentials();
  status.ssid = savedSsid_;
  if (hasCreds_) {
    tryStaConnect(status);
  } else {
    startApMode(status, "no_saved_wifi_credentials");
  }
}

void WifiPortal::loop(StatusState &status) {
  wl_status_t st = WiFi.status();
  status.staConnected = (st == WL_CONNECTED);

  if (status.staConnected) {
    // If we connected while AP fallback was active, switch to STA-only to keep behavior clear.
    if (WiFi.getMode() == WIFI_MODE_APSTA) {
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
    }
    status.ip = WiFi.localIP().toString();
    status.ssid = WiFi.SSID();
    status.wifiMode = WifiModeState::StaReady;
    // Modem sleep adds 100ms+ latency spikes, which makes the HTTP mouse path
    // feel laggy. Keep the radio awake while serving control traffic.
    if (WiFi.getSleep()) WiFi.setSleep(false);
    status.apActive = (WiFi.getMode() == WIFI_MODE_AP || WiFi.getMode() == WIFI_MODE_APSTA);
    staDisconnectedSinceMs_ = 0;
    applyMdns(status);
    return;
  }

  // Not connected
  const uint32_t now = millis();
  if (status.wifiMode == WifiModeState::StaConnecting) {
    if (now - lastRetryMs_ >= Config::WIFI_RETRY_INTERVAL_MS) {
      lastRetryMs_ = now;
      WiFi.disconnect(false, false);
      WiFi.begin(savedSsid_.c_str(), savedPass_.c_str());
    }
    if (connectStartedMs_ != 0 && (now - connectStartedMs_ >= Config::STA_FALLBACK_TO_AP_MS)) {
      startApMode(status, "sta_connect_timeout_fallback_ap");
    }
    return;
  }

  if (status.wifiMode == WifiModeState::StaReady) {
    // Dropped after being connected
    status.wifiMode = WifiModeState::StaConnecting;
    connectStartedMs_ = now;
    lastRetryMs_ = 0;
    staDisconnectedSinceMs_ = now;
    WiFi.mode(WIFI_MODE_STA);
    WiFi.begin(savedSsid_.c_str(), savedPass_.c_str());
    status.lastError = "sta_disconnected_retrying";
    return;
  }

  if (status.wifiMode == WifiModeState::ApConfig && hasCreds_) {
    // Periodically retry STA in background while keeping AP up.
    if (connectStartedMs_ == 0 || (now - connectStartedMs_ >= Config::STA_FALLBACK_TO_AP_MS)) {
      // start a new attempt window
      connectStartedMs_ = now;
      lastRetryMs_ = now;
      WiFi.mode(WIFI_MODE_APSTA);
      WiFi.begin(savedSsid_.c_str(), savedPass_.c_str());
      status.wifiMode = WifiModeState::StaConnecting;
      status.apActive = true;
      status.lastError = "retrying_sta_from_ap";
    }
  }
}

void WifiPortal::loadCredentials() {
  prefs_.begin("kbwifi", true);
  savedSsid_ = prefs_.getString("ssid", "");
  savedPass_ = prefs_.getString("pass", "");
  prefs_.end();
  hasCreds_ = savedSsid_.length() > 0;
}

bool WifiPortal::saveCredentials(const String &ssid, const String &password, StatusState &status) {
  if (ssid.length() == 0 || ssid.length() > 32) {
    status.lastError = "invalid_ssid";
    return false;
  }
  if (password.length() > 63) {
    status.lastError = "invalid_password";
    return false;
  }

  prefs_.begin("kbwifi", false);
  size_t ssidWritten = prefs_.putString("ssid", ssid);
  size_t passWritten = prefs_.putString("pass", password);
  prefs_.end();
  bool ok1 = (ssidWritten == ssid.length());
  bool ok2 = (passWritten == password.length()); // empty allowed

  if (!ok1 || !ok2) {
    status.lastError = "nvs_save_failed";
    return false;
  }
  savedSsid_ = ssid;
  savedPass_ = password;
  hasCreds_ = true;
  status.ssid = savedSsid_;
  status.lastError = "";
  return true;
}

bool WifiPortal::hasSavedCredentials() const { return hasCreds_; }

void WifiPortal::clearCredentials(StatusState &status) {
  prefs_.begin("kbwifi", false);
  prefs_.clear();
  prefs_.end();
  savedSsid_ = "";
  savedPass_ = "";
  hasCreds_ = false;
  status.ssid = "";
  status.staConnected = false;
  status.ip = "";
  status.lastError = "credentials_cleared";
}

void WifiPortal::startApMode(StatusState &status, const char *reason) {
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_AP);
  bool ok = WiFi.softAP(Config::AP_SSID, Config::AP_PASS);
  status.apActive = ok;
  status.wifiMode = WifiModeState::ApConfig;
  status.staConnected = false;
  status.ip = WiFi.softAPIP().toString();
  status.ssid = savedSsid_;
  connectStartedMs_ = 0;
  lastRetryMs_ = 0;
  staDisconnectedSinceMs_ = 0;
  if (reason) status.lastError = reason;
  if (!ok && !status.lastError.length()) status.lastError = "ap_start_failed";
  mdnsStarted_ = false; // mDNS on AP is possible but less useful; keep simple
}

void WifiPortal::tryStaConnect(StatusState &status) {
  if (!hasCreds_) {
    startApMode(status, "no_saved_wifi_credentials");
    return;
  }
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(savedSsid_.c_str(), savedPass_.c_str());
  connectStartedMs_ = millis();
  lastRetryMs_ = connectStartedMs_;
  status.wifiMode = WifiModeState::StaConnecting;
  status.apActive = false;
  status.staConnected = false;
  status.ip = "";
  status.ssid = savedSsid_;
}

void WifiPortal::applyMdns(StatusState &status) {
  if (mdnsStarted_) return;
  if (!status.staConnected) return;
  if (MDNS.begin(Config::MDNS_HOST)) {
    MDNS.addService("http", "tcp", Config::HTTP_PORT);
    mdnsStarted_ = true;
  }
}