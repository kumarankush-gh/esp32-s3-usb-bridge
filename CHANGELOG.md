# Changelog

All notable changes to this project are documented here.
This project follows [Semantic Versioning](https://semver.org/).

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
