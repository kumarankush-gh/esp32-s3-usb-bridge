#pragma once

#include <Arduino.h>

struct MouseActionResult {
  bool ok = false;
  const char *error = nullptr;
};

// Thin wrapper around the Arduino-ESP32 USB HID relative mouse.
// All functions are safe to call even if USB HID is not ready (they return
// an error instead of crashing).
class HidMouse {
public:
  void begin();
  bool isReady() const { return ready_; }

  // Button names are the same strings used by the web API:
  // "left", "right", "middle", "back", "forward".
  bool isKnownButton(const String &button) const;
  uint8_t buttonMask(const String &button) const;

  // Relative movement. Values outside the HID report range are split into
  // multiple reports (each axis is limited to -127..127 per report).
  MouseActionResult move(int dx, int dy, int wheel = 0, int pan = 0);
  MouseActionResult setButtons(uint8_t mask);
  MouseActionResult click(uint8_t mask);
  void releaseAll();

  uint8_t buttonsMask() const { return buttons_; }
  String pressedListCsv() const;

private:
  bool ready_ = false;
  uint8_t buttons_ = 0;
};
