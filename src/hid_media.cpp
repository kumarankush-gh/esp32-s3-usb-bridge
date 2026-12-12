#include "hid_media.h"
#include "ble_hid.h"
#include "hid_devices.h"
#include "hid_output.h"

// USB HID Consumer Page usages. Values not defined in
// USBHIDConsumerControl.h are spelled out explicitly.
const HidMedia::MapEntry HidMedia::kMap[] = {
  // Volume / mute
  {"AudioVolumeUp", 0x00E9},
  {"AudioVolumeDown", 0x00EA},
  {"AudioVolumeMute", 0x00E2},
  {"VolumeUp", 0x00E9},
  {"VolumeDown", 0x00EA},
  {"VolumeMute", 0x00E2},

  // Transport controls
  {"MediaPlayPause", 0x00CD},
  {"MediaPlay", 0x00B0},
  {"MediaPause", 0x00B1},
  {"MediaStop", 0x00B7},
  {"MediaTrackNext", 0x00B5},
  {"MediaTrackPrevious", 0x00B6},
  {"MediaRecord", 0x00B2},
  {"MediaFastForward", 0x00B3},
  {"MediaRewind", 0x00B4},
  {"MediaEject", 0x00B8},

  // Browser / application keys
  {"BrowserBack", 0x0224},
  {"BrowserForward", 0x0225},
  {"BrowserRefresh", 0x0227},
  {"BrowserStop", 0x0226},
  {"BrowserSearch", 0x0221},
  {"BrowserHome", 0x0223},
  {"BrowserFavorites", 0x022A},
  {"LaunchMail", 0x018A},
  {"LaunchMediaPlayer", 0x0183},
  {"LaunchApplication1", 0x0192},
  {"LaunchApplication2", 0x0194},

  // Display / power-ish (kept explicitly; no system power off)
  {"BrightnessUp", 0x006F},
  {"BrightnessDown", 0x0070},
  {"Sleep", 0x0032},
};

const size_t HidMedia::kMapSize = sizeof(HidMedia::kMap) / sizeof(HidMedia::kMap[0]);

void HidMedia::begin(HidOutput &output, BleHid &ble) {
  output_ = &output;
  ble_ = &ble;
  hidConsumerDevice().begin();
  ready_ = true;
}

bool HidMedia::isReady() const {
  const bool usb = (!output_ || output_->usbEnabled()) && ready_;
  const bool ble = output_ && output_->bleEnabled() && ble_ && ble_->isReady() &&
                   ble_->isConnected();
  return usb || ble;
}

bool HidMedia::sendBleUsage(uint16_t usage) {
  if (!output_ || !output_->bleEnabled() || !ble_) return false;
  return ble_->sendConsumerUsage(usage);
}

const HidMedia::MapEntry *HidMedia::find(const String &code) const {
  for (size_t i = 0; i < kMapSize; ++i) {
    if (code.equals(kMap[i].code)) return &kMap[i];
  }
  return nullptr;
}

bool HidMedia::isSupportedCode(const String &code) const {
  return find(code) != nullptr;
}

bool HidMedia::pressCode(const String &code) {
  const MapEntry *e = find(code);
  if (!e || !isReady()) return false;

  // Consumer control carries a single usage at a time.
  if (pressed_ == e) return true;
  releaseAll();

  bool sent = false;
  if (!output_ || output_->usbEnabled()) {
    sent = hidConsumerDevice().press(e->usage) > 0;
  }
  if (sendBleUsage(e->usage)) sent = true;

  if (!sent) return false;
  pressed_ = e;
  return true;
}

bool HidMedia::releaseCode(const String &code) {
  if (!isReady() || !pressed_) return false;
  if (!code.equals(pressed_->code)) return false;
  releaseAll();
  return true;
}

void HidMedia::releaseAll() {
  if (pressed_ && (!output_ || output_->usbEnabled())) {
    hidConsumerDevice().release();
  }
  if (output_ && output_->bleEnabled()) {
    // Send a zero usage so a host that missed the release recovers. Harmless
    // when nothing was pressed.
    sendBleUsage(0);
  }
  pressed_ = nullptr;
}

String HidMedia::pressedCode() const {
  return pressed_ ? String(pressed_->code) : String();
}
