#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "hid_keyboard.h"
#include "hid_media.h"
#include "hid_mouse.h"
#include "status.h"

class HidOutput;

class InputController {
public:
  void begin(HidKeyboard &hid, HidMouse &mouse, HidMedia &media, StatusState &status,
             HidOutput &output);
  void loop();
  // Releases every pressed input before switching the output transport, so a
  // key that only reached USB or BLE does not stay down on the host.
  bool setOutputMode(Config::OutputMode mode, String &errorCode);
  bool claimClient(const String &clientId, String &errorCode);
  bool releaseClient(const String &clientId);
  bool isController(const String &clientId) const;
  bool handleKeyEvent(const String &clientId, const String &event, const String &code, String &errorCode);
  bool handleText(const String &clientId, const String &text, String &errorCode);
  bool handleMouseMove(const String &clientId, int dx, int dy, int wheel, int pan, String &errorCode);
  bool handleMouseButton(const String &clientId, const String &button, const String &action, String &errorCode);
  bool handleReleaseAll(const String &clientId, const char *reason, String &errorCode);
  bool resetAll(const String &clientId, String &errorCode);
  void onCaptureState(const String &clientId, bool active);
  void fillStatus(JsonDocument &doc) const;
  bool hasController() const { return hasController_; }
  uint32_t lastInputMs() const { return lastInputMs_; }

  // Called when auth locks the session (manual or idle timeout).
  void lockSession(const char *reason);

private:
  static constexpr size_t kMaxTextLength = 128;
  void clearController(const char *reason, bool releaseKeys);
  void releaseAllInputs();
  bool anyInputPressed() const;

  HidKeyboard *hid_ = nullptr;
  HidMouse *mouse_ = nullptr;
  HidMedia *media_ = nullptr;
  StatusState *status_ = nullptr;
  HidOutput *output_ = nullptr;
  bool hasController_ = false;
  String controllerId_;
  uint32_t lastSeenMs_ = 0;
  uint32_t lastInputMs_ = 0;
};
