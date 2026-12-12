# Changelog

All notable changes to this project are documented here.
This project follows [Semantic Versioning](https://semver.org/).

## [0.5.0] - 2026-12-12

### Added
- PIN-backed web auth: `POST /api/session` exchanges the control PIN for a short-lived bearer token;
  mutating endpoints accept `X-Session-Token` (or `X-Control-Pin` as a fallback for scripts).
- Stored PIN hash in NVS (`auth` namespace) using salted PBKDF2-HMAC-SHA256; bootstrap default is
  `Config::DEFAULT_PIN` (`1234`) until changed from the web UI.
- `POST /api/pin` to change the PIN (requires current PIN) and `POST /api/lock` to lock the session.
- Auto-lock after 10 minutes without input (`Config::AUTO_LOCK_MS`); lock/manual lock/token expiry
  releases all HID inputs and drops the controller claim.
- Basic auth hardening: per-IP PIN failure rate limiting, Origin/Host check for mutating JSON
  requests, and security response headers on web/API responses.
- Unified web control surface for keyboard + mouse, with explicit Unlock/Lock and default-PIN warning.

### Changed
- Factory reset now also erases the stored PIN/auth state and reboots into AP mode.
- `/api/status` now reports `auth.locked`, `auth.pinIsDefault`, and `auth.autoLockMs`.
- Firmware version is `0.5.0`.

## [0.4.0] - 2026-12-12

### Added
- Bluetooth HID output (HID over GATT/HOGP): the ESP32-S3 now exposes a composite BLE device with
  keyboard, 5-button relative mouse, and consumer/media controls. USB HID remains available.
- 3-way output route: `Both` (default), `USB only`, `Bluetooth only`. The selection is persisted in
  NVS and exposed as `POST /api/output` (PIN-gated) plus a selector in the web UI.
- BLE pairing with Just Works + bonding + LE Secure Connections (no passkey yet), device name
  `ESP32 KB Bridge`.
- Automatic re-advertising after disconnect, and release-all of pressed inputs when the BLE link
  drops so hosts cannot keep a stuck key.
- `/api/status` now reports `output.mode`/`output.usb`/`output.ble` and BLE state
  (`ready`, `connected`, `advertising`, `name`, `address`); the UI shows a Bluetooth status pill.

### Changed
- HID keyboard/mouse/media wrappers fan out one mapping/pressed-state model to USB and/or BLE;
  an action succeeds if any enabled transport accepts it.
- Switching output route releases all pressed inputs before applying the new route.
- Firmware version is `0.4.0`.

### Notes
- BLE mouse reports carry X/Y and vertical wheel; horizontal pan remains USB-only.
- BLE and Wi-Fi share the radio; both continue to run concurrently.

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
