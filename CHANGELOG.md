# Changelog

All notable changes to this project are documented here.
This project follows [Semantic Versioning](https://semver.org/).

## [0.3.0] - 2026-12-12

### Added
- Android/iOS soft keyboard support: the capture box now focuses a transparent text sink, so the
  on-screen keyboard opens. IME/`beforeinput`/composition text is forwarded to the new
  `POST /api/text` endpoint (printable US ASCII, `\n`/`\t`/`\b`, paste included).
- `HidKeyboard::typeText()` with a US char-to-key table and per-key press/release timing.
- Desktop pointer capture on the mouse pad (Pointer Lock): move/click/scroll with the real mouse;
  `Esc` releases. First click only acquires capture. Falls back to hold-and-drag when blocked.
- Mouse movement is now coalesced per animation frame and re-flushed as soon as the previous
  request finishes (removed the fixed 40 ms send timer); default pointer speed is 2x, max 4x.
- Status polling pauses while the pointer is captured or a mouse request is in flight.

### Fixed
- Mouse input stopped at the pad edge on desktop (movement now uses `movementX`/`movementY`).
- Jitter/lag from the 40 ms batching timer and Wi-Fi modem sleep (`WiFi.setSleep(false)` after
  connecting).
- Android typing was swallowed because `keydown` with `keyCode 229`/empty `code` was
  `preventDefault()`-ed before the IME could commit text.

## [0.2.0] - 2026-12-12

### Added
- Composite USB HID device: keyboard + relative mouse + consumer control in one interface set.
- Mouse support: trackpad-style pad, movement, drag, scroll, and left/right/middle/back/forward buttons.
- Media keys: volume up/down/mute, play/pause, previous, next.
- Control PIN gate (`X-Control-Pin`) on all mutating HTTP endpoints.
- `POST /api/reset` with session reset (release all inputs + drop controller) and factory reset
  (erase saved Wi-Fi, reboot into AP mode).
- Reset controls in the web UI, including confirmation and browser state cleanup.
- OTA updates over Wi-Fi via ArduinoOTA (`esp32-kb.local:3232`) and an `esp32-s3-ota` PlatformIO env.
- Firmware version reporting in `/api/status` and the web UI.
- `Cache-Control: no-store` on `/` so firmware UI updates are not masked by browser cache.

### Fixed
- `X-Control-Pin` was ignored because Arduino-ESP32's `WebServer` drops unregistered custom
  headers. The header is now registered with `collectHeaders()`.
- Held mouse buttons are released on window blur.
- Controller presence is refreshed periodically so the claim does not expire while idle.

## [0.1.0]

### Added
- Initial USB HID keyboard bridge over Wi-Fi.
- Web UI with click-to-capture keyboard input.
- AP provisioning and STA connection with NVS-stored credentials.
- mDNS host (`esp32-kb.local`).
