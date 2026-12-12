# AGENTS.md

Guidance for AI coding agents working in this repository.

- **Last updated:** 2026-12-12 (update this field whenever this file changes)

## Purpose

This repo is an ESP32-S3 USB/Bluetooth HID bridge (keyboard + mouse + media) controlled by a web UI over Wi-Fi. Changes should be small, safe, and easy to verify on real hardware.

## Read first

- `README.md` — user-facing behavior, setup, API, security notes.
- `CHANGELOG.md` — released/recorded changes (keep in sync with behavior changes).
- `docs/README.md` and `docs/implementation-plan.md` — design/decision record.
- `include/config.h` — firmware version and device defaults.

## Project snapshot

- **Platform:** ESP32-S3 (native USB OTG), PlatformIO + Arduino-ESP32.
- **Environments:** `esp32-s3-devkitc-1` (UART flash) and `esp32-s3-ota` (OTA upload).
- **USB mode:** HID-only (`ARDUINO_USB_CDC_ON_BOOT=0`); native port is for HID, UART port for flashing/logs.
- **Bluetooth output:** BLE HID over GATT (HOGP), composite keyboard + mouse + media; Just Works + bonding, name `Config::BLE_DEVICE_NAME`.
- **Output routing:** `Both` (default) / `USB only` / `Bluetooth only`, persisted in NVS; one mapping/state model fans out to both transports.
- **Transport:** plain HTTP JSON on a trusted LAN (no TLS, no WebSocket), plus BLE HID for output.
- **Auth:** PIN unlock issues a short-lived session token (`X-Session-Token`); `X-Control-Pin` is accepted as a fallback. PIN hash stored in NVS; auto-lock after idle timeout.
- **UI:** single embedded page in `include/web_ui.h` (HTML/CSS/JS string), served by firmware. Unified keyboard+mouse control surface with unlock/lock/change-PIN controls.

## Repo structure

```text
.github/workflows/   CI (PlatformIO build)
docs/                Design notes and implementation plan
include/             Public headers, config, embedded web UI
  config.h           Constants/defaults/version (single source for config values)
  web_ui.h           Embedded frontend (served at /)
  hid_*.h            HID device interfaces
  input_controller.h Controller/session logic
  web_app.h          HTTP route surface
  auth.h             PIN/session auth
  wifi_portal.h      Wi-Fi/AP/STA state machine
  status.h           Shared status state
src/                 Firmware implementation
  main.cpp           Boot/wiring/loop, OTA hooks
  web_app.cpp        HTTP handlers + auth gate + JSON responses
  input_controller.cpp  Single-controller claim/validation/action dispatch + output mode
  ble_hid.cpp        BLE HOGP device, composite report map, advertising/connect state
  hid_output.cpp     Output route (Both/USB/BLE) + NVS persistence
  hid_keyboard.cpp   Browser code/ASCII -> HID keyboard reports (USB and/or BLE)
  hid_mouse.cpp      Relative mouse movement/buttons/wheel (USB and/or BLE)
  hid_media.cpp      Consumer/media key mapping (USB and/or BLE)
  hid_devices.cpp    Composite USB HID device instances (construction order matters)
  auth.cpp           PIN hash, session tokens, auto-lock, rate limiting
  wifi_portal.cpp    AP/STA transitions, NVS credentials, mDNS
platformio.ini       Build envs and board/build flags
```

## Code structure & boundaries

Keep responsibilities separated; do not blur layers.

- **`web_app` (transport layer):** parse/validate HTTP input, enforce auth/session rules, return JSON errors. No HID logic here.
- **`auth` (auth layer):** PIN hash storage (NVS), token issuance/validation, lock/auto-lock, and PIN rate limiting. No HID/Wi-Fi logic.
- **`input_controller` (domain/control layer):** owns the single-controller session, heartbeat/claim rules, input validation, and calls HID devices. No HTTP/Wi-Fi details here.
- **`hid_*` (device layer):** HID mappings and report behavior only. No web/Wi-Fi knowledge. One mapping/pressed-state model; `hid_output` decides whether USB and/or BLE receive a report.
- **`ble_hid` (output backend):** BLE stack, GATT/HOGP setup, advertising, connection flags, report notifications. No browser/HTTP logic.
- **`wifi_portal` (connectivity layer):** Wi-Fi mode transitions, NVS credentials, reconnect/fallback, mDNS. No input/HID logic.
- **`status`/`config`:** shared state and constants. Prefer adding config values to `config.h` instead of scattering literals.
- **`web_ui.h` (frontend):** browser capture/UI only. Keep it consistent with API contracts and error codes.

When adding a feature, follow the existing path: UI/API contract -> `web_app` route/handler -> `input_controller` method -> HID/device implementation -> status/docs.

## Code quality standards

- **DRY (always):** do not duplicate logic, mappings, protocol strings, validation rules, or defaults. Reuse existing helpers/constants; centralize shared behavior. If the same rule appears twice, extract or reference a single source of truth.
- **KISS:** prefer the smallest correct change. This is a single-user embedded prototype.
- **Consistency:** match existing naming, formatting, file layout, and error-code style (`{"ok":false,"error":"..."}`).
- **Safety first:** never leave keys/buttons stuck. Preserve/reuse release-all paths for blur, page hide, BLE disconnect, output-route switch, timeout, reset, auth lock, and OTA start.
- **Validate inputs:** check client/session ownership, required fields, supported codes/actions, and size/range limits before acting.
- **No secrets in logs:** do not log Wi-Fi passwords, PINs, OTA passwords, or raw typed text content.
- **Embedded constraints:** avoid blocking the main loop; keep handlers short; be mindful of RAM/flash and ESP32 single-core/network timing.
- **Browser input edge cases:** keep physical-key (`KeyboardEvent.code`) and soft-keyboard/IME (`beforeinput`/composition, `keyCode 229`) behavior correct; do not regress Android typing or desktop capture.
- **Security posture:** keep plain-HTTP + soft-PIN assumptions explicit. Do not claim this is internet-safe.

## Documentation & update policy

- **Update this file whenever required.** If you change workflows, structure, conventions, verification steps, or agent expectations, update `AGENTS.md` in the same change.
- **Update the timestamp** at the top of this file on every edit.
- **Keep docs in sync (DRY):** when behavior/API/config changes, update the relevant docs together: `README.md`, `CHANGELOG.md`, `docs/README.md`, `docs/implementation-plan.md`, and `include/config.h` version/comments as needed.
- Do not leave stale instructions (old endpoints, old versions, removed files/flows).

## Workflow for agents

1. **Understand before editing.** Read the relevant code/docs and follow existing patterns.
2. **Ask questions when required.** If requirements are ambiguous, conflicting, risky, or missing (UX choice, protocol change, security tradeoff, hardware behavior, breaking change), ask before guessing.
3. **Make minimal, reviewable changes.** Avoid unrelated refactors.
4. **Verify.** Run the smallest relevant checks; report what was and was not verified.
5. **Be explicit about risk.** Call out hardware-dependent behavior that was not tested on a real device.

## Verification

Run from the repo root:

```powershell
& 'C:\Users\ankush\.platformio\penv\Scripts\pio.exe' run
```

Expected: both `esp32-s3-devkitc-1` and `esp32-s3-ota` succeed.

When changing the web UI (`include/web_ui.h`):

- sanity-check the page loads and has no console errors;
- test keyboard capture (physical keys), mouse move/click/scroll, and release-all;
- for touch/IME changes, verify Android soft-keyboard opens and typed text reaches `/api/text`;
- for mouse changes, verify desktop pointer capture/`Esc` release and the touch fallback.

BLE changes are hardware/OS dependent:

- pair `ESP32 KB Bridge` on at least one OS and verify keyboard, mouse, scroll, and media;
- verify disconnect/reconnect does not leave stuck inputs;
- verify output-route switching (Both/USB only/Bluetooth only) and that the choice persists;
- verify USB HID still works in `Both` mode.

CI (`.github/workflows/build.yml`) runs `pio run` on push/PR; it does not prove on-device HID behavior.

## Change checklist

- [ ] Change is scoped and follows existing module boundaries.
- [ ] No duplicated logic/constants/protocol strings (DRY).
- [ ] Input validation and release-all safety paths still work (including BLE disconnect and route switches).
- [ ] `config.h` version bumped when firmware behavior changes.
- [ ] Docs/changelog updated when user-visible behavior changes.
- [ ] `pio run` passed (or failure explained).
- [ ] Any untested hardware/browser cases are clearly listed.
- [ ] `AGENTS.md` updated if process/structure/expectations changed (timestamp refreshed).