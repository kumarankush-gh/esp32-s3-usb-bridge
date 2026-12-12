#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "status.h"

// Central output-routing switch. HID wrappers ask this object which transports
// are active; the selection is persisted in NVS so it survives reboots.
class HidOutput {
public:
  void begin(StatusState &status);
  Config::OutputMode mode() const { return mode_; }
  bool usbEnabled() const { return mode_ != Config::OutputMode::BleOnly; }
  bool bleEnabled() const { return mode_ != Config::OutputMode::UsbOnly; }
  bool setMode(Config::OutputMode mode, StatusState &status);

  static const char *modeName(Config::OutputMode mode);
  static bool parseMode(const String &value, Config::OutputMode &out);

private:
  Preferences prefs_;
  Config::OutputMode mode_ = Config::DEFAULT_OUTPUT_MODE;
};
