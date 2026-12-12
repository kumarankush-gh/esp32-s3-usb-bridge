#pragma once

#include <Arduino.h>

class HidOutput;
class BleHid;

// Media / consumer-control keys (volume, playback, browser keys, ...).
// Browser KeyboardEvent.code values are mapped to HID Consumer usages.
class HidMedia {
public:
  void begin(HidOutput &output, BleHid &ble);
  bool isReady() const;

  bool isSupportedCode(const String &code) const;
  bool pressCode(const String &code);
  bool releaseCode(const String &code);
  void releaseAll();

  bool isPressed() const { return pressed_ != nullptr; }
  String pressedCode() const;

private:
  struct MapEntry {
    const char *code;
    uint16_t usage;
  };

  static const MapEntry kMap[];
  static const size_t kMapSize;

  const MapEntry *find(const String &code) const;
  bool sendBleUsage(uint16_t usage);

  HidOutput *output_ = nullptr;
  BleHid *ble_ = nullptr;
  bool ready_ = false;
  const MapEntry *pressed_ = nullptr;
};
