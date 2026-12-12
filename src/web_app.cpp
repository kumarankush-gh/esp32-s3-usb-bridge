#include "web_app.h"

void WebApp::begin(StatusState &status, WifiPortal &wifiPortal, HidKeyboard &hid, InputController &input,
                   HidOutput &output, AuthManager &auth) {
  status_ = &status;
  wifiPortal_ = &wifiPortal;
  hid_ = &hid;
  input_ = &input;
  output_ = &output;
  auth_ = &auth;

  server_.on("/", HTTP_GET, [this]() { handleRoot(); });
  server_.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
  server_.on("/api/session", HTTP_POST, [this]() { handleSession(); });
  server_.on("/api/pin", HTTP_POST, [this]() { handlePin(); });
  server_.on("/api/lock", HTTP_POST, [this]() { handleLock(); });
  server_.on("/api/wifi", HTTP_POST, [this]() { handleWifiSave(); });
  server_.on("/api/output", HTTP_POST, [this]() { handleOutput(); });
  server_.on("/api/ws/claim", HTTP_POST, [this]() { handleWsClaim(); });
  server_.on("/api/ws/release", HTTP_POST, [this]() { handleWsRelease(); });
  server_.on("/api/ws/release_all", HTTP_POST, [this]() { handleWsReleaseAll(); });
  server_.on("/api/key", HTTP_POST, [this]() { handleKey(); });
  server_.on("/api/text", HTTP_POST, [this]() { handleText(); });
  server_.on("/api/mouse/move", HTTP_POST, [this]() { handleMouseMove(); });
  server_.on("/api/mouse/button", HTTP_POST, [this]() { handleMouseButton(); });
  server_.on("/api/capture_state", HTTP_POST, [this]() { handleCaptureState(); });
  server_.on("/api/reset", HTTP_POST, [this]() { handleReset(); });
  server_.onNotFound([this]() { handleNotFound(); });

  // Arduino-ESP32 WebServer only collects Authorization/ETag headers by
  // default. Custom headers are dropped unless registered here.
  static const char *collected[] = {"X-Control-Pin", "X-Session-Token", "Origin", "Content-Type", "Host"};
  server_.collectHeaders(collected, sizeof(collected) / sizeof(collected[0]));

  server_.begin();
}

void WebApp::loop() {
  server_.handleClient();
}

void WebApp::applySecurityHeaders() {
  server_.sendHeader("X-Frame-Options", "DENY");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("Referrer-Policy", "no-referrer");
  server_.sendHeader("Permissions-Policy", "geolocation=(), camera=(), microphone=()");
  server_.sendHeader("Content-Security-Policy",
                     "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; "
                     "img-src 'self' data:; connect-src 'self'; base-uri 'none'; form-action 'none'; "
                     "frame-ancestors 'none'");
  server_.sendHeader("Cache-Control", "no-store");
}

void WebApp::handleRoot() {
  // Always serve fresh UI after a firmware update (embedded HTML changes).
  applySecurityHeaders();
  server_.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void WebApp::handleStatus() {
  if (!status_ || !wifiPortal_ || !hid_ || !input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument doc;
  doc["ok"] = true;
  doc["mode"] = wifiModeToString(status_->wifiMode);
  doc["wifi"]["connected"] = status_->staConnected;
  doc["wifi"]["ssid"] = status_->ssid;
  doc["wifi"]["savedSsid"] = wifiPortal_->savedSsid();
  doc["wifi"]["ip"] = status_->ip;
  doc["wifi"]["apActive"] = status_->apActive;
  doc["hid"]["ready"] = hid_->isReady();
  doc["output"]["mode"] = output_ ? HidOutput::modeName(status_->outputMode) : "both";
  doc["output"]["usb"] = output_ ? output_->usbEnabled() : false;
  doc["output"]["ble"] = output_ ? output_->bleEnabled() : false;
  doc["ble"]["ready"] = status_->bleReady;
  doc["ble"]["connected"] = status_->bleConnected;
  doc["ble"]["advertising"] = status_->bleAdvertising;
  doc["ble"]["name"] = status_->bleName;
  doc["ble"]["address"] = status_->bleAddress;
  doc["ota"]["ready"] = status_->otaReady;
  doc["device"]["version"] = Config::FIRMWARE_VERSION;
  doc["device"]["chip"] = ESP.getChipModel();
  doc["device"]["uptimeMs"] = millis();
  doc["device"]["freeHeap"] = ESP.getFreeHeap();
  doc["device"]["sketchSize"] = ESP.getSketchSize();
  doc["capture"] = status_->captureEnabled;
  doc["pressedCount"] = (uint32_t)hid_->pressedCount();
  doc["pressed"] = hid_->pressedListCsv();
  doc["lastKey"] = status_->lastKey;
  doc["auth"]["locked"] = status_->authLocked;
  doc["auth"]["pinIsDefault"] = status_->authPinIsDefault;
  doc["auth"]["autoLockMs"] = status_->authAutoLockMs;
  input_->fillStatus(doc);
  if (status_->lastError.length()) doc["lastError"] = status_->lastError;
  sendJson(200, doc);
}

bool WebApp::readJsonBody(JsonDocument &doc) {
  if (!server_.hasArg("plain")) return false;
  DeserializationError err = deserializeJson(doc, server_.arg("plain"));
  return !err;
}

String WebApp::clientIp() {
  IPAddress ip = server_.client().remoteIP();
  String out = ip.toString();
  return out.length() ? out : String("unknown");
}

bool WebApp::requireJsonRequest() {
  // CSRF defence: when a browser sends Origin, it must match the Host header.
  if (server_.hasHeader("Origin")) {
    String origin = server_.header("Origin");
    if (origin.length() && origin != "null") {
      const int scheme = origin.indexOf("://");
      String originHost = scheme >= 0 ? origin.substring(scheme + 3) : origin;
      const int slash = originHost.indexOf('/');
      if (slash >= 0) originHost = originHost.substring(0, slash);
      String host = server_.hasHeader("Host") ? server_.header("Host") : String("");
      if (host.length() && !originHost.equalsIgnoreCase(host)) {
        sendError(403, "bad_origin");
        return false;
      }
    }
  }
  // Reject non-JSON bodies, but allow an omitted Content-Type for empty bodies.
  if (server_.hasHeader("Content-Type")) {
    String ct = server_.header("Content-Type");
    if (ct.length() && ct.indexOf("application/json") < 0) {
      sendError(415, "json_required");
      return false;
    }
  }
  return true;
}

bool WebApp::requireAuth() {
  if (!auth_) {
    sendError(500, "not_initialized");
    return false;
  }
  if (server_.hasHeader("X-Session-Token")) {
    if (auth_->validateToken(server_.header("X-Session-Token"))) return true;
    sendError(401, "unauthorized");
    return false;
  }
  // PIN fallback keeps curl and the bootstrap flow working. PIN failures are
  // rate-limited by AuthManager.
  String pin;
  if (server_.hasHeader("X-Control-Pin")) pin = server_.header("X-Control-Pin");
  if (pin.length() == 0) {
    sendError(401, "unauthorized");
    return false;
  }
  uint32_t retryAfterMs = 0;
  const AuthManager::PinResult result = auth_->verifyPin(pin, clientIp(), retryAfterMs);
  if (result == AuthManager::PinResult::Ok) return true;
  if (result == AuthManager::PinResult::LockedOut) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = "too_many_attempts";
    out["retryAfterMs"] = retryAfterMs;
    sendJson(429, out);
    return false;
  }
  sendError(401, "unauthorized");
  return false;
}

void WebApp::handleSession() {
  if (!requireJsonRequest()) return;
  if (!auth_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String pin = String((const char *)(body["pin"] | ""));
  uint32_t retryAfterMs = 0;
  String token;
  String error;
  if (!auth_->issueToken(pin, clientIp(), token, retryAfterMs, error)) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = error;
    if (retryAfterMs) out["retryAfterMs"] = retryAfterMs;
    sendJson(error == "too_many_attempts" ? 429 : 401, out);
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["token"] = token;
  out["expiresInMs"] = AuthManager::tokenTtlMs();
  out["pinIsDefault"] = auth_->pinIsDefault();
  sendJson(200, out);
}

void WebApp::handlePin() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String currentPin = String((const char *)(body["currentPin"] | ""));
  String newPin = String((const char *)(body["newPin"] | ""));
  uint32_t retryAfterMs = 0;
  String error;
  if (!auth_->changePin(currentPin, newPin, clientIp(), retryAfterMs, error)) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = error;
    if (retryAfterMs) out["retryAfterMs"] = retryAfterMs;
    sendJson(error == "too_many_attempts" ? 429 : 400, out);
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["message"] = "pin_changed_relogin";
  sendJson(200, out);
}

void WebApp::handleLock() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  auth_->lock("manual");
  JsonDocument out;
  out["ok"] = true;
  sendJson(200, out);
}

void WebApp::handleWifiSave() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!status_ || !wifiPortal_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument doc;
  if (!readJsonBody(doc)) {
    sendError(400, "invalid_json");
    return;
  }

  String ssid = String((const char *)(doc["ssid"] | ""));
  String pass = String((const char *)(doc["password"] | ""));
  ssid.trim();
  if (ssid.length() == 0) {
    sendError(400, "ssid_required");
    return;
  }

  bool ok = wifiPortal_->saveCredentials(ssid, pass, *status_);
  if (!ok) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = status_->lastError.length() ? status_->lastError : "save_failed";
    sendJson(400, out);
    return;
  }

  JsonDocument out;
  out["ok"] = true;
  out["message"] = "saved_connecting";
  out["savedSsid"] = ssid;
  sendJson(200, out);

  delay(100);
  wifiPortal_->tryStaConnect(*status_);
}

void WebApp::handleWsClaim() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_ || !status_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  String err;
  if (!input_->claimClient(clientId, err)) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = err;
    sendJson(err == "busy" ? 409 : 400, out);
    return;
  }
  status_->wsClientConnected = true;
  JsonDocument out;
  out["ok"] = true;
  out["role"] = "controller";
  sendJson(200, out);
}

void WebApp::handleWsRelease() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  bool ok = input_->releaseClient(clientId);
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = "not_controller";
  sendJson(ok ? 200 : 403, out);
}

void WebApp::handleWsReleaseAll() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  const char *reason = body["reason"] | "manual";
  String err;
  bool ok = input_->handleReleaseAll(clientId, reason, err);
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = err;
  sendJson(ok ? 200 : (err == "busy" ? 409 : 400), out);
}

void WebApp::handleKey() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  String event = String((const char *)(body["event"] | ""));
  String code = String((const char *)(body["code"] | ""));
  String err;
  bool ok = input_->handleKeyEvent(clientId, event, code, err);
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = err;
  sendJson(ok ? 200 : (err == "busy" ? 409 : 400), out);
}

void WebApp::handleText() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  String text = String((const char *)(body["text"] | ""));
  String err;
  bool ok = input_->handleText(clientId, text, err);
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = err;
  sendJson(ok ? 200 : (err == "busy" ? 409 : 400), out);
}

void WebApp::handleOutput() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_ || !status_ || !output_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String modeValue = String((const char *)(body["mode"] | ""));
  Config::OutputMode mode;
  if (!HidOutput::parseMode(modeValue, mode)) {
    sendError(400, "bad_output_mode");
    return;
  }
  String err;
  if (!input_->setOutputMode(mode, err)) {
    sendError(400, err.c_str());
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["mode"] = HidOutput::modeName(mode);
  out["usb"] = output_->usbEnabled();
  out["ble"] = output_->bleEnabled();
  sendJson(200, out);
}

void WebApp::handleCaptureState() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  bool active = body["active"] | false;
  String err;
  if (!input_->claimClient(clientId, err)) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = err;
    sendJson(err == "busy" ? 409 : 400, out);
    return;
  }
  input_->onCaptureState(clientId, active);
  JsonDocument out;
  out["ok"] = true;
  sendJson(200, out);
}

void WebApp::handleMouseMove() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  int dx = body["dx"] | 0;
  int dy = body["dy"] | 0;
  int wheel = body["wheel"] | 0;
  int pan = body["pan"] | 0;
  String err;
  bool ok = input_->handleMouseMove(clientId, dx, dy, wheel, pan, err);
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = err;
  sendJson(ok ? 200 : (err == "busy" ? 409 : 400), out);
}

void WebApp::handleMouseButton() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_) {
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  if (!readJsonBody(body)) {
    sendError(400, "invalid_json");
    return;
  }
  String clientId = String((const char *)(body["clientId"] | ""));
  String button = String((const char *)(body["button"] | ""));
  String action = String((const char *)(body["action"] | "down"));
  String err;
  bool ok = input_->handleMouseButton(clientId, button, action, err);
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = err;
  sendJson(ok ? 200 : (err == "busy" ? 409 : 400), out);
}

void WebApp::handleReset() {
  if (!requireJsonRequest()) return;
  if (!requireAuth()) return;
  if (!input_ || !status_) {
    sendError(500, "not_initialized");
    return;
  }
  if (!wifiPortal_) {
    // Needed only for factory reset, but keep the handler's dependencies explicit.
    sendError(500, "not_initialized");
    return;
  }
  JsonDocument body;
  // Body is optional for a plain session reset.
  if (server_.hasArg("plain")) readJsonBody(body);
  String clientId = String((const char *)(body["clientId"] | ""));
  bool wipeWifi = body["wipeWifi"] | false;

  String err;
  bool ok = input_->resetAll(clientId, err);
  if (!ok) {
    sendError(400, err.c_str());
    return;
  }

  if (wipeWifi && auth_) auth_->factoryReset(*status_);

  JsonDocument out;
  out["ok"] = true;
  out["reset"] = wipeWifi ? "factory" : "session";
  if (wipeWifi) {
    wifiPortal_->clearCredentials(*status_);
    out["wifiCleared"] = true;
    out["pinCleared"] = true;
    out["message"] = "credentials_cleared_rebooting_to_ap";
  }
  sendJson(200, out);

  if (wipeWifi) {
    // Give the HTTP response time to leave the socket before restarting.
    delay(400);
    Serial.println("[reset] factory reset requested; restarting into AP mode");
    ESP.restart();
  }
}

void WebApp::handleNotFound() {
  if (status_ && status_->apActive && !status_->staConnected) {
    handleRoot();
    return;
  }
  sendError(404, "not_found");
}

void WebApp::sendError(int code, const char *error) {
  JsonDocument out;
  out["ok"] = false;
  out["error"] = error ? error : "error";
  sendJson(code, out);
}

void WebApp::sendJson(int code, const JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  applySecurityHeaders();
  server_.send(code, "application/json; charset=utf-8", out);
}
