#include "input_controller.h"

#include "hid_output.h"

void InputController::begin(HidKeyboard &hid, HidMouse &mouse, HidMedia &media, StatusState &status,
                            HidOutput &output) {
  hid_ = &hid;
  mouse_ = &mouse;
  media_ = &media;
  status_ = &status;
  output_ = &output;
}

bool InputController::setOutputMode(Config::OutputMode mode, String &errorCode) {
  if (!output_ || !status_) {
    errorCode = "not_ready";
    return false;
  }
  releaseAllInputs();
  if (!output_->setMode(mode, *status_)) {
    errorCode = "bad_output_mode";
    return false;
  }
  status_->lastKey = String("output_mode:") + HidOutput::modeName(mode);
  status_->lastKeyMs = millis();
  return true;
}

void InputController::loop() {
  if (!hasController_ || !status_ || !hid_) return;
  uint32_t now = millis();
  if (lastSeenMs_ != 0 && (now - lastSeenMs_ > Config::WS_HEARTBEAT_TIMEOUT_MS) && anyInputPressed()) {
    releaseAllInputs();
    status_->lastError = "controller_timeout_release_all";
    status_->lastKey = "release_all(timeout)";
    clearController("timeout", false); // inputs already released
    status_->wsClientConnected = false;
  }
}

bool InputController::claimClient(const String &clientId, String &errorCode) {
  if (clientId.length() < 8) {
    errorCode = "bad_client_id";
    return false;
  }
  uint32_t now = millis();
  if (hasController_ && controllerId_ == clientId) {
    lastSeenMs_ = now;
    status_->wsClientConnected = true;
    return true;
  }
  if (hasController_) {
    // If old controller timed out, allow takeover.
    if (lastSeenMs_ != 0 && (now - lastSeenMs_ > Config::WS_HEARTBEAT_TIMEOUT_MS)) {
      clearController("stale_controller_takeover", true);
    } else {
      errorCode = "busy";
      return false;
    }
  }
  hasController_ = true;
  controllerId_ = clientId;
  lastSeenMs_ = now;
  status_->wsClientConnected = true;
  status_->lastError = "";
  return true;
}

bool InputController::releaseClient(const String &clientId) {
  if (!hasController_ || controllerId_ != clientId) return false;
  clearController("released", true);
  return true;
}

bool InputController::isController(const String &clientId) const {
  return hasController_ && controllerId_ == clientId;
}

bool InputController::handleKeyEvent(const String &clientId, const String &event, const String &code, String &errorCode) {
  if (!claimClient(clientId, errorCode)) return false;
  if (!hid_ || !status_) { errorCode = "not_ready"; return false; }
  if ((event != "down" && event != "up") || code.length() == 0) {
    errorCode = "bad_key_event";
    return false;
  }

  if (hid_->isSupportedCode(code)) {
    KeyActionResult r = (event == "down") ? hid_->pressCode(code) : hid_->releaseCode(code);
    if (!r.ok) {
      errorCode = r.error ? r.error : "hid_error";
      return false;
    }
  } else if (media_ && media_->isSupportedCode(code)) {
    bool ok = (event == "down") ? media_->pressCode(code) : media_->releaseCode(code);
    if (!ok) {
      errorCode = "media_error";
      return false;
    }
  } else {
    errorCode = "unsupported_code";
    return false;
  }

  status_->lastKey = event + ":" + code;
  status_->lastKeyMs = millis();
  status_->wsClientConnected = true;
  lastSeenMs_ = millis();
  lastInputMs_ = lastSeenMs_;
  return true;
}

bool InputController::handleText(const String &clientId, const String &text, String &errorCode) {
  if (!claimClient(clientId, errorCode)) return false;
  if (!hid_ || !status_) { errorCode = "not_ready"; return false; }
  if (text.length() == 0) {
    errorCode = "empty_text";
    return false;
  }
  if (text.length() > kMaxTextLength) {
    errorCode = "text_too_long";
    return false;
  }
  if (!hid_->typeText(text)) {
    errorCode = "text_failed";
    return false;
  }

  status_->lastKey = "text";
  status_->lastKeyMs = millis();
  status_->wsClientConnected = true;
  lastSeenMs_ = millis();
  lastInputMs_ = lastSeenMs_;
  return true;
}

bool InputController::handleMouseMove(const String &clientId, int dx, int dy, int wheel, int pan, String &errorCode) {
  if (!claimClient(clientId, errorCode)) return false;
  if (!mouse_ || !status_) { errorCode = "not_ready"; return false; }

  // Guard against absurd values from a malicious/buggy client.
  const int kMax = 4096;
  if (dx > kMax) dx = kMax;
  if (dx < -kMax) dx = -kMax;
  if (dy > kMax) dy = kMax;
  if (dy < -kMax) dy = -kMax;
  if (wheel > kMax) wheel = kMax;
  if (wheel < -kMax) wheel = -kMax;
  if (pan > kMax) pan = kMax;
  if (pan < -kMax) pan = -kMax;

  MouseActionResult r = mouse_->move(dx, dy, wheel, pan);
  if (!r.ok) {
    errorCode = r.error ? r.error : "mouse_error";
    return false;
  }

  status_->lastKey = "mouse_move";
  status_->lastKeyMs = millis();
  status_->wsClientConnected = true;
  lastSeenMs_ = millis();
  lastInputMs_ = lastSeenMs_;
  return true;
}

bool InputController::handleMouseButton(const String &clientId, const String &button, const String &action, String &errorCode) {
  if (!claimClient(clientId, errorCode)) return false;
  if (!mouse_ || !status_) { errorCode = "not_ready"; return false; }

  uint8_t mask = mouse_->buttonMask(button);
  if (!mask) {
    errorCode = "bad_mouse_button";
    return false;
  }

  MouseActionResult r;
  if (action == "down") {
    r = mouse_->setButtons(mouse_->buttonsMask() | mask);
  } else if (action == "up") {
    r = mouse_->setButtons(mouse_->buttonsMask() & (uint8_t)~mask);
  } else if (action == "click") {
    r = mouse_->click(mask);
  } else {
    errorCode = "bad_mouse_action";
    return false;
  }

  if (!r.ok) {
    errorCode = r.error ? r.error : "mouse_error";
    return false;
  }

  status_->lastKey = "mouse_" + button + ":" + action;
  status_->lastKeyMs = millis();
  status_->wsClientConnected = true;
  lastSeenMs_ = millis();
  lastInputMs_ = lastSeenMs_;
  return true;
}

bool InputController::handleReleaseAll(const String &clientId, const char *reason, String &errorCode) {
  if (!claimClient(clientId, errorCode)) return false;
  if (!hid_ || !status_) { errorCode = "not_ready"; return false; }
  releaseAllInputs();
  status_->lastKey = String("release_all(") + (reason ? reason : "manual") + ")";
  status_->lastKeyMs = millis();
  lastSeenMs_ = millis();
  lastInputMs_ = lastSeenMs_;
  return true;
}

bool InputController::resetAll(const String &clientId, String &errorCode) {
  // Panic/reset path: always release every HID input, then drop whichever
  // controller session is active (even if the caller lost its claim). The
  // auth check in the web layer is the authorization boundary.
  (void)clientId;
  if (!hid_ || !status_) { errorCode = "not_ready"; return false; }
  releaseAllInputs();
  clearController("reset_all", false);  // inputs already released above
  status_->lastKey = "reset_all";
  status_->lastKeyMs = millis();
  return true;
}

void InputController::lockSession(const char *reason) {
  releaseAllInputs();
  clearController(reason, false);
  if (status_) {
    status_->captureEnabled = false;
    status_->lastKey = String("release_all(") + (reason ? reason : "lock") + ")";
    status_->lastKeyMs = millis();
  }
}

void InputController::onCaptureState(const String &clientId, bool active) {
  if (!hasController_ || controllerId_ != clientId || !status_ || !hid_) return;
  status_->captureEnabled = active;
  if (!active) {
    releaseAllInputs();
    status_->lastKey = "release_all(capture_inactive)";
  }
  lastSeenMs_ = millis();
}

void InputController::fillStatus(JsonDocument &doc) const {
  doc["ws"]["clientConnected"] = hasController_;
  doc["ws"]["role"] = hasController_ ? "controller" : "none";
  doc["ws"]["transport"] = "http";
  doc["mouse"]["ready"] = mouse_ ? mouse_->isReady() : false;
  doc["mouse"]["buttons"] = mouse_ ? mouse_->pressedListCsv() : String();
  doc["media"]["ready"] = media_ ? media_->isReady() : false;
  doc["media"]["pressed"] = media_ ? media_->pressedCode() : String();
}

void InputController::releaseAllInputs() {
  if (hid_) hid_->releaseAll();
  if (mouse_) mouse_->releaseAll();
  if (media_) media_->releaseAll();
}

bool InputController::anyInputPressed() const {
  if (hid_ && hid_->pressedCount() > 0) return true;
  if (mouse_ && mouse_->buttonsMask() != 0) return true;
  if (media_ && media_->isPressed()) return true;
  return false;
}

void InputController::clearController(const char *reason, bool releaseKeys) {
  if (releaseKeys) releaseAllInputs();
  hasController_ = false;
  controllerId_ = "";
  lastSeenMs_ = 0;
  if (status_) {
    status_->wsClientConnected = false;
    status_->captureEnabled = false;
    if (reason && reason[0]) status_->lastError = reason;
  }
}
