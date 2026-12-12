#include "hid_mouse.h"
#include "hid_devices.h"

namespace {
// Clamp an axis delta to the HID report range.
int8_t axisStep(int &remaining) {
  if (remaining > 127) {
    remaining -= 127;
    return 127;
  }
  if (remaining < -127) {
    remaining += 127;
    return -127;
  }
  int8_t step = (int8_t)remaining;
  remaining = 0;
  return step;
}
}  // namespace

void HidMouse::begin() {
  // NOTE: USB.begin() is called by HidKeyboard::begin(). All HID device
  // instances are registered at static-init time so the composite descriptor
  // includes keyboard + mouse + consumer control.
  hidMouseDevice().begin();
  ready_ = true;
}

bool HidMouse::isKnownButton(const String &button) const {
  return buttonMask(button) != 0;
}

uint8_t HidMouse::buttonMask(const String &button) const {
  if (button == "left") return MOUSE_LEFT;
  if (button == "right") return MOUSE_RIGHT;
  if (button == "middle") return MOUSE_MIDDLE;
  if (button == "back") return MOUSE_BACKWARD;
  if (button == "forward") return MOUSE_FORWARD;
  return 0;
}

MouseActionResult HidMouse::move(int dx, int dy, int wheel, int pan) {
  MouseActionResult r;
  if (!ready_) {
    r.error = "hid_not_ready";
    return r;
  }

  // Nothing to send: treat as a no-op success (avoids empty reports).
  if (dx == 0 && dy == 0 && wheel == 0 && pan == 0) {
    r.ok = true;
    return r;
  }

  // Split large movements across multiple reports; each report carries
  // int8 deltas for x/y/wheel/pan.
  while (dx != 0 || dy != 0 || wheel != 0 || pan != 0) {
    int8_t sx = axisStep(dx);
    int8_t sy = axisStep(dy);
    int8_t sw = axisStep(wheel);
    int8_t sp = axisStep(pan);
    hidMouseDevice().move(sx, sy, sw, sp);
  }

  r.ok = true;
  return r;
}

MouseActionResult HidMouse::setButtons(uint8_t mask) {
  MouseActionResult r;
  if (!ready_) {
    r.error = "hid_not_ready";
    return r;
  }
  buttons_ = mask & MOUSE_ALL;
  hidMouseDevice().buttons(buttons_);
  r.ok = true;
  return r;
}

MouseActionResult HidMouse::click(uint8_t mask) {
  MouseActionResult r;
  if (!ready_) {
    r.error = "hid_not_ready";
    return r;
  }
  mask &= MOUSE_ALL;
  hidMouseDevice().click(mask);
  buttons_ = 0;
  r.ok = true;
  return r;
}

void HidMouse::releaseAll() {
  if (!ready_) return;
  buttons_ = 0;
  hidMouseDevice().buttons(0);
}

String HidMouse::pressedListCsv() const {
  String out;
  if (buttons_ & MOUSE_LEFT) out += "left";
  if (buttons_ & MOUSE_RIGHT) {
    if (out.length()) out += ",";
    out += "right";
  }
  if (buttons_ & MOUSE_MIDDLE) {
    if (out.length()) out += ",";
    out += "middle";
  }
  if (buttons_ & MOUSE_BACKWARD) {
    if (out.length()) out += ",";
    out += "back";
  }
  if (buttons_ & MOUSE_FORWARD) {
    if (out.length()) out += ",";
    out += "forward";
  }
  return out;
}
