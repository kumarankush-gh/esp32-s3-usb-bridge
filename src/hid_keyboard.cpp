#include "hid_keyboard.h"

#include <USB.h>
#include <cstring>

#include "ble_hid.h"
#include "hid_devices.h"
#include "hid_output.h"

// HID keycodes from TinyUSB (USB HID Usage Tables). Modifiers use 0xE0-0xE7.
// We use a static map for browser KeyboardEvent.code -> HID usage.
const HidKeyboard::MapEntry HidKeyboard::kMap[] = {
  {"KeyA", 0x04, false}, {"KeyB", 0x05, false}, {"KeyC", 0x06, false}, {"KeyD", 0x07, false},
  {"KeyE", 0x08, false}, {"KeyF", 0x09, false}, {"KeyG", 0x0A, false}, {"KeyH", 0x0B, false},
  {"KeyI", 0x0C, false}, {"KeyJ", 0x0D, false}, {"KeyK", 0x0E, false}, {"KeyL", 0x0F, false},
  {"KeyM", 0x10, false}, {"KeyN", 0x11, false}, {"KeyO", 0x12, false}, {"KeyP", 0x13, false},
  {"KeyQ", 0x14, false}, {"KeyR", 0x15, false}, {"KeyS", 0x16, false}, {"KeyT", 0x17, false},
  {"KeyU", 0x18, false}, {"KeyV", 0x19, false}, {"KeyW", 0x1A, false}, {"KeyX", 0x1B, false},
  {"KeyY", 0x1C, false}, {"KeyZ", 0x1D, false},

  {"Digit1", 0x1E, false}, {"Digit2", 0x1F, false}, {"Digit3", 0x20, false}, {"Digit4", 0x21, false},
  {"Digit5", 0x22, false}, {"Digit6", 0x23, false}, {"Digit7", 0x24, false}, {"Digit8", 0x25, false},
  {"Digit9", 0x26, false}, {"Digit0", 0x27, false},

  {"Enter", 0x28, false}, {"Escape", 0x29, false}, {"Backspace", 0x2A, false}, {"Tab", 0x2B, false},
  {"Space", 0x2C, false}, {"Minus", 0x2D, false}, {"Equal", 0x2E, false}, {"BracketLeft", 0x2F, false},
  {"BracketRight", 0x30, false}, {"Backslash", 0x31, false}, {"IntlBackslash", 0x31, false},
  {"Semicolon", 0x33, false}, {"Quote", 0x34, false}, {"Backquote", 0x35, false}, {"Comma", 0x36, false},
  {"Period", 0x37, false}, {"Slash", 0x38, false}, {"CapsLock", 0x39, false},

  {"F1", 0x3A, false}, {"F2", 0x3B, false}, {"F3", 0x3C, false}, {"F4", 0x3D, false},
  {"F5", 0x3E, false}, {"F6", 0x3F, false}, {"F7", 0x40, false}, {"F8", 0x41, false},
  {"F9", 0x42, false}, {"F10", 0x43, false}, {"F11", 0x44, false}, {"F12", 0x45, false},

  {"PrintScreen", 0x46, false}, {"ScrollLock", 0x47, false}, {"Pause", 0x48, false},
  {"Insert", 0x49, false}, {"Home", 0x4A, false}, {"PageUp", 0x4B, false},
  {"Delete", 0x4C, false}, {"End", 0x4D, false}, {"PageDown", 0x4E, false},
  {"ArrowRight", 0x4F, false}, {"ArrowLeft", 0x50, false}, {"ArrowDown", 0x51, false}, {"ArrowUp", 0x52, false},

  {"NumLock", 0x53, false}, {"NumpadDivide", 0x54, false}, {"NumpadMultiply", 0x55, false},
  {"NumpadSubtract", 0x56, false}, {"NumpadAdd", 0x57, false}, {"NumpadEnter", 0x58, false},
  {"Numpad1", 0x59, false}, {"Numpad2", 0x5A, false}, {"Numpad3", 0x5B, false}, {"Numpad4", 0x5C, false},
  {"Numpad5", 0x5D, false}, {"Numpad6", 0x5E, false}, {"Numpad7", 0x5F, false}, {"Numpad8", 0x60, false},
  {"Numpad9", 0x61, false}, {"Numpad0", 0x62, false}, {"NumpadDecimal", 0x63, false},

  {"ContextMenu", 0x65, false},

  {"ControlLeft", 0xE0, true}, {"ShiftLeft", 0xE1, true}, {"AltLeft", 0xE2, true}, {"MetaLeft", 0xE3, true},
  {"ControlRight", 0xE4, true}, {"ShiftRight", 0xE5, true}, {"AltRight", 0xE6, true}, {"MetaRight", 0xE7, true},
};

const size_t HidKeyboard::kMapSize = sizeof(HidKeyboard::kMap) / sizeof(HidKeyboard::kMap[0]);

namespace {
// Printable US-layout ASCII -> key code. Used for soft-keyboard text input.
struct CharEntry {
  char c;
  const char *code;
  bool shift;
};

const CharEntry kCharMap[] = {
  {' ', "Space", false},       {'\n', "Enter", false},        {'\t', "Tab", false},
  {'\b', "Backspace", false},

  {'`', "Backquote", false},   {'~', "Backquote", true},
  {'1', "Digit1", false},      {'!', "Digit1", true},
  {'2', "Digit2", false},      {'@', "Digit2", true},
  {'3', "Digit3", false},      {'#', "Digit3", true},
  {'4', "Digit4", false},      {'$', "Digit4", true},
  {'5', "Digit5", false},      {'%', "Digit5", true},
  {'6', "Digit6", false},      {'^', "Digit6", true},
  {'7', "Digit7", false},      {'&', "Digit7", true},
  {'8', "Digit8", false},      {'*', "Digit8", true},
  {'9', "Digit9", false},      {'(', "Digit9", true},
  {'0', "Digit0", false},      {')', "Digit0", true},
  {'-', "Minus", false},       {'_', "Minus", true},
  {'=', "Equal", false},       {'+', "Equal", true},
  {'[', "BracketLeft", false}, {'{', "BracketLeft", true},
  {']', "BracketRight", false},{'}', "BracketRight", true},
  {'\\', "Backslash", false},  {'|', "Backslash", true},
  {';', "Semicolon", false},   {':', "Semicolon", true},
  {'\'', "Quote", false},      {'"', "Quote", true},
  {',', "Comma", false},       {'<', "Comma", true},
  {'.', "Period", false},      {'>', "Period", true},
  {'/', "Slash", false},       {'?', "Slash", true},
};

const CharEntry *findChar(char c) {
  for (size_t i = 0; i < sizeof(kCharMap) / sizeof(kCharMap[0]); ++i) {
    if (kCharMap[i].c == c) return &kCharMap[i];
  }
  return nullptr;
}
}  // namespace

void HidKeyboard::begin(HidOutput &output, BleHid &ble) {
  output_ = &output;
  ble_ = &ble;
  // Native USB HID only (CDC disabled by build flags). This makes the board
  // enumerate as a composite HID device (keyboard + mouse + media).
  USB.begin();
  hidKeyboardDevice().begin();
  ready_ = true;
}

bool HidKeyboard::isReady() const {
  const bool usb = !output_ || output_->usbEnabled();
  const bool ble = output_ && output_->bleEnabled() && ble_ && ble_->isReady() &&
                   ble_->isConnected();
  return (usb && ready_) || ble;
}

const HidKeyboard::MapEntry *HidKeyboard::find(const String &code) const {
  for (size_t i = 0; i < kMapSize; ++i) {
    if (code.equals(kMap[i].code)) return &kMap[i];
  }
  return nullptr;
}

bool HidKeyboard::isSupportedCode(const String &code) const {
  return find(code) != nullptr;
}

int HidKeyboard::pressedIndex(uint8_t hid, bool isModifier) const {
  for (size_t i = 0; i < kMaxPressed; ++i) {
    if (pressedUsed_[i] && pressedIsModifier_[i] == isModifier && pressedHid_[i] == hid) return (int)i;
  }
  return -1;
}

bool HidKeyboard::addPressed(uint8_t hid, bool isModifier) {
  if (pressedIndex(hid, isModifier) >= 0) return false;
  for (size_t i = 0; i < kMaxPressed; ++i) {
    if (!pressedUsed_[i]) {
      pressedUsed_[i] = true;
      pressedHid_[i] = hid;
      pressedIsModifier_[i] = isModifier;
      pressedCount_++;
      return true;
    }
  }
  return false; // tracking full; HID press may still be sent
}

bool HidKeyboard::removePressed(uint8_t hid, bool isModifier) {
  int idx = pressedIndex(hid, isModifier);
  if (idx < 0) return false;
  pressedUsed_[idx] = false;
  pressedHid_[idx] = 0;
  pressedIsModifier_[idx] = false;
  if (pressedCount_ > 0) pressedCount_--;
  return true;
}

uint8_t HidKeyboard::modifiersMask() const {
  uint8_t mask = 0;
  for (size_t i = 0; i < kMaxPressed; ++i) {
    if (pressedUsed_[i] && pressedIsModifier_[i] && pressedHid_[i] >= 0xE0 &&
        pressedHid_[i] <= 0xE7) {
      mask |= (uint8_t)(1 << (pressedHid_[i] - 0xE0));
    }
  }
  return mask;
}

void HidKeyboard::fillKeys(uint8_t keys[6]) const {
  memset(keys, 0, 6);
  size_t slot = 0;
  for (size_t i = 0; i < kMaxPressed && slot < 6; ++i) {
    if (!pressedUsed_[i] || pressedIsModifier_[i]) continue;
    keys[slot++] = pressedHid_[i];
  }
}

bool HidKeyboard::sendBleState() {
  if (!output_ || !output_->bleEnabled() || !ble_) return false;
  uint8_t keys[6];
  fillKeys(keys);
  return ble_->sendKeyboardReport(modifiersMask(), keys);
}

KeyActionResult HidKeyboard::pressCode(const String &code) {
  KeyActionResult r;
  const MapEntry *e = find(code);
  if (!e) { r.error = "unsupported_code"; return r; }
  if (!addPressed(e->hid, e->isModifier)) {
    // Already pressed (or tracker full). Avoid duplicate HID press reports.
    r.ok = true;
    r.changed = false;
    return r;
  }

  bool sent = false;
  if (!output_ || output_->usbEnabled()) {
    // pressRaw expects HID keycodes (0x04.. etc) and modifiers (0xE0..0xE7)
    sent = hidKeyboardDevice().pressRaw(e->hid) > 0;
  }
  if (sendBleState()) sent = true;

  r.ok = sent;
  r.changed = sent;
  if (!r.ok) {
    removePressed(e->hid, e->isModifier);
    r.error = "hid_not_ready";
  }
  return r;
}

KeyActionResult HidKeyboard::releaseCode(const String &code) {
  KeyActionResult r;
  const MapEntry *e = find(code);
  if (!e) { r.error = "unsupported_code"; return r; }
  bool wasTracked = removePressed(e->hid, e->isModifier);

  bool sent = false;
  if (!output_ || output_->usbEnabled()) {
    sent = hidKeyboardDevice().releaseRaw(e->hid) > 0;
  }
  if (sendBleState()) sent = true;

  r.ok = sent;
  r.changed = wasTracked;
  if (!r.ok) r.error = "hid_not_ready";
  return r;
}

bool HidKeyboard::typeText(const String &text) {
  if (!isReady()) return false;

  bool typed = false;
  for (size_t i = 0; i < text.length(); ++i) {
    char c = text[i];
    const CharEntry *e = findChar(c);

    String code;
    bool needShift = false;
    if (e) {
      code = e->code;
      needShift = e->shift;
    } else if (c >= 'a' && c <= 'z') {
      code = String("Key") + (char)(c - 'a' + 'A');
    } else if (c >= 'A' && c <= 'Z') {
      code = String("Key") + c;
      needShift = true;
    } else {
      continue;  // non-ASCII / emoji: not representable on a US layout
    }

    // Only release Shift if this call pressed it, so a physically held Shift
    // is not stolen from the user.
    bool shiftAdded = false;
    if (needShift) {
      KeyActionResult sr = pressCode("ShiftLeft");
      if (!sr.ok) continue;
      shiftAdded = sr.changed;
      delay(2);
    }

    KeyActionResult pr = pressCode(code);
    if (pr.ok) {
      delay(5);  // let the host poll the pressed report before releasing
      releaseCode(code);
      typed = true;
    }

    if (shiftAdded) {
      delay(2);
      releaseCode("ShiftLeft");
    }
    delay(5);
  }
  return typed;
}

void HidKeyboard::releaseAll() {
  if (!output_ || output_->usbEnabled()) {
    hidKeyboardDevice().releaseAll();
  }
  if (output_ && output_->bleEnabled() && ble_) {
    uint8_t keys[6] = {0};
    ble_->sendKeyboardReport(0, keys);
  }
  for (size_t i = 0; i < kMaxPressed; ++i) {
    pressedUsed_[i] = false;
    pressedHid_[i] = 0;
    pressedIsModifier_[i] = false;
  }
  pressedCount_ = 0;
}

String HidKeyboard::pressedListCsv() const {
  String out;
  for (size_t i = 0; i < kMaxPressed; ++i) {
    if (!pressedUsed_[i]) continue;
    // Reverse lookup for debug/status (small map so linear scan is fine)
    for (size_t j = 0; j < kMapSize; ++j) {
      if (kMap[j].hid == pressedHid_[i] && kMap[j].isModifier == pressedIsModifier_[i]) {
        if (out.length() > 0) out += ",";
        out += kMap[j].code;
        break;
      }
    }
  }
  return out;
}