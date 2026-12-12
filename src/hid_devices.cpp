#include "hid_devices.h"

// Declaration order matters: the first constructed USBHID instance defines the
// shared HID interface (keyboard boot protocol) for the composite device.
static USBHIDKeyboard g_keyboard;
static USBHIDMouse g_mouse;
static USBHIDConsumerControl g_consumer;

USBHIDKeyboard &hidKeyboardDevice() { return g_keyboard; }
USBHIDMouse &hidMouseDevice() { return g_mouse; }
USBHIDConsumerControl &hidConsumerDevice() { return g_consumer; }
