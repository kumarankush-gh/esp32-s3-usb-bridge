#pragma once

#include <USBHID.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <USBHIDConsumerControl.h>

// All USB HID device instances live in one translation unit (hid_devices.cpp)
// so construction order is deterministic: keyboard is registered first (boot
// protocol capable), then mouse, then consumer/media control. Constructing
// them after USB.begin() would fail because TinyUSB only accepts HID devices
// before it starts.
USBHIDKeyboard &hidKeyboardDevice();
USBHIDMouse &hidMouseDevice();
USBHIDConsumerControl &hidConsumerDevice();
