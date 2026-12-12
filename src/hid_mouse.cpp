#include "hid_mouse.h"
#include "ble_hid.h"
#include "hid_devices.h"
#include "hid_output.h"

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

void HidMouse::begin(HidOutput &output, BleHid &ble) {
  output_ = &output;
  ble_ = &ble;
  // NOTE: USB.begin() is called by HidKeyboard::begin(). All HID device
  // instances are registered at static-init time so the composite descriptor
  // includes keyboard + mouse + consumer control.
  hidMouseDevice().begin();
  ready_ = true;
}

bool HidMouse::isReady() const {
  const bool usb = (!output_ || output_->usbEnabled()) && ready_;
  const bool ble = output_ && output_->bleEnabled() && ble_ && ble_->isReady() &&
                   ble_->isConnected();
  return usb || ble;
}

bool HidMouse::sendBle(uint8_t mask, int8_t dx, int8_t dy, int8_t wheel) {
  if (!output_ || !output_->bleEnabled() || !ble_) return false;
  return ble_->sendMouseReport(mask, dx, dy, wheel);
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
  if (!isReady()) {
    r.error = "hid_not_ready";
    return r;
  }

  // Nothing to send: treat as a no-op success (avoids empty reports).
  if (dx == 0 && dy == 0 && wheel == 0 && pan == 0) {
    r.ok = true;
    return r;
  }

  const bool usb = !output_ || output_->usbEnabled();
  bool sent = false;

  // Split large movements across multiple reports; each report carries
  // int8 deltas for x/y/wheel/pan.
  while (dx != 0 || dy != 0 || wheel != 0 || pan != 0) {
    int8_t sx = axisStep(dx);
    int8_t sy = axisStep(dy);
    int8_t sw = axisStep(wheel);
    int8_t sp = axisStep(pan);
    if (usb) {
      hidMouseDevice().move(sx, sy, sw, sp);
      sent = true;
    }
    // BLE mouse report has no pan axis; horizontal pan is USB-only.
    if (sendBle(buttons_, sx, sy, sw)) sent = true;
  }

  r.ok = sent;
  if (!r.ok) r.error = "hid_not_ready";
  return r;
}

MouseActionResult HidMouse::setButtons(uint8_t mask) {
  MouseActionResult r;
  if (!isReady()) {
    r.error = "hid_not_ready";
    return r;
  }
  buttons_ = mask & MOUSE_ALL;
  bool sent = false;
  if (!output_ || output_->usbEnabled()) {
    hidMouseDevice().buttons(buttons_);
    sent = true;
  }
  if (sendBle(buttons_, 0, 0, 0)) sent = true;
  r.ok = sent;
  if (!r.ok) r.error = "hid_not_ready";
  return r;
}

MouseActionResult HidMouse::click(uint8_t mask) {
  MouseActionResult r;
  if (!isReady()) {
    r.error = "hid_not_ready";
    return r;
  }
  mask &= MOUSE_ALL;
  bool sent = false;
  if (!output_ || output_->usbEnabled()) {
    hidMouseDevice().click(mask);
    sent = true;
  }
  if (sendBle(mask, 0, 0, 0)) {
    delay(5);  // let the host poll the pressed state before releasing
    if (sendBle(0, 0, 0, 0)) sent = true;
  }
  buttons_ = 0;
  r.ok = sent;
  if (!r.ok) r.error = "hid_not_ready";
  return r;
}

void HidMouse::releaseAll() {
  buttons_ = 0;
  if (!output_ || output_->usbEnabled()) {
    hidMouseDevice().buttons(0);
  }
  sendBle(0, 0, 0, 0);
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
