#include "hid_output.h"

namespace {
constexpr const char *kNamespace = "hidout";
constexpr const char *kModeKey = "mode";
}  // namespace

void HidOutput::begin(StatusState &status) {
  mode_ = Config::DEFAULT_OUTPUT_MODE;
  if (prefs_.begin(kNamespace, false)) {
    uint8_t saved = prefs_.getUChar(kModeKey, (uint8_t)mode_);
    prefs_.end();
    if (saved <= (uint8_t)Config::OutputMode::BleOnly) {
      mode_ = (Config::OutputMode)saved;
    }
  }
  status.outputMode = mode_;
}

bool HidOutput::setMode(Config::OutputMode mode, StatusState &status) {
  if (mode != Config::OutputMode::Both && mode != Config::OutputMode::UsbOnly &&
      mode != Config::OutputMode::BleOnly) {
    return false;
  }
  mode_ = mode;
  status.outputMode = mode;
  if (prefs_.begin(kNamespace, false)) {
    prefs_.putUChar(kModeKey, (uint8_t)mode);
    prefs_.end();
  }
  return true;
}

const char *HidOutput::modeName(Config::OutputMode mode) {
  switch (mode) {
    case Config::OutputMode::UsbOnly: return "usb";
    case Config::OutputMode::BleOnly: return "ble";
    case Config::OutputMode::Both:
    default: return "both";
  }
}

bool HidOutput::parseMode(const String &value, Config::OutputMode &out) {
  String v = value;
  v.trim();
  v.toLowerCase();
  if (v == "both") {
    out = Config::OutputMode::Both;
    return true;
  }
  if (v == "usb" || v == "usb_only" || v == "usbonly") {
    out = Config::OutputMode::UsbOnly;
    return true;
  }
  if (v == "ble" || v == "ble_only" || v == "bleonly" || v == "bluetooth") {
    out = Config::OutputMode::BleOnly;
    return true;
  }
  return false;
}
