#pragma once

#include <Arduino.h>

class HidOutput;
class BleHid;

struct KeyActionResult {
  bool ok = false;
  bool changed = false;
  const char *error = nullptr;
};

class HidKeyboard {
public:
  void begin(HidOutput &output, BleHid &ble);
  bool isReady() const;

  bool isSupportedCode(const String &code) const;
  KeyActionResult pressCode(const String &code);
  KeyActionResult releaseCode(const String &code);
  // Types printable US-layout ASCII. '\n' -> Enter, '\t' -> Tab, '\b' -> Backspace.
  // Unsupported (non-ASCII) bytes are skipped. Returns true if anything was typed.
  bool typeText(const String &text);
  void releaseAll();

  size_t pressedCount() const { return pressedCount_; }
  String pressedListCsv() const;

private:
  struct MapEntry {
    const char *code;
    uint8_t hid; // TinyUSB HID_KEY_* for keys, or 0xE0-0xE7 for modifiers
    bool isModifier;
  };

  static const MapEntry kMap[];
  static const size_t kMapSize;

  const MapEntry *find(const String &code) const;
  int pressedIndex(uint8_t hid, bool isModifier) const;
  bool addPressed(uint8_t hid, bool isModifier);
  bool removePressed(uint8_t hid, bool isModifier);
  uint8_t modifiersMask() const;
  void fillKeys(uint8_t keys[6]) const;
  bool sendBleState();

  HidOutput *output_ = nullptr;
  BleHid *ble_ = nullptr;
  bool ready_ = false;
  static constexpr size_t kMaxPressed = 16;
  uint8_t pressedHid_[kMaxPressed] = {0};
  bool pressedIsModifier_[kMaxPressed] = {false};
  bool pressedUsed_[kMaxPressed] = {false};
  size_t pressedCount_ = 0;
};