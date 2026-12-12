# AGENTS.md

Guidance for AI coding agents working in this repository.

- **Last updated:** 2026-12-12 (update this field whenever this file changes)

## Purpose

This repo is an ESP32-S3 USB HID bridge (keyboard + mouse + media) controlled by a web UI over Wi-Fi. Changes should be small, safe, and easy to verify on real hardware.

## Read first

- `README.md` — user-facing behavior, setup, API, security notes.
- `CHANGELOG.md` — released/recorded changes (keep in sync with behavior changes).
- `docs/README.md` and `docs/implementation-plan.md` — design/decision record.
- `include/config.h` — firmware version and device defaults.

## Project snapshot

- **Platform:** ESP32-S3 (native USB OTG), PlatformIO + Arduino-ESP32.
- **Environments:** `esp32-s3-devkitc-1` (UART flash) and `esp32-s3-ota` (OTA upload).
- **USB mode:** HID-only (`ARDUINO_USB_CDC_ON_BOOT=0`); native port is for HID, UART port for flashing/logs.
- **Transport:** plain HTTP JSON on a trusted LAN (no TLS, no WebSocket).
- **Auth:** soft control PIN via `X-Control-Pin` on mutating endpoints.
- **UI:** single embedded page in `include/web_ui.h` (HTML/CSS/JS string), served by firmware.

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
  wifi_portal.h      Wi-Fi/AP/STA state machine
  status.h           Shared status state
src/                 Firmware implementation
  main.cpp           Boot/wiring/loop, OTA hooks
  web_app.cpp        HTTP handlers + PIN gate + JSON responses
  input_controller.cpp  Single-controller claim/validation/action dispatch
  hid_keyboard.cpp   Browser code/ASCII -> HID keyboard reports
  hid_mouse.cpp      Relative mouse movement/buttons/wheel
  hid_media.cpp      Consumer/media key mapping
  hid_devices.cpp    Composite HID device instances (construction order matters)
  wifi_portal.cpp    AP/STA transitions, NVS credentials, mDNS
platformio.ini       Build envs and board/build flags
```

## Code structure & boundaries

Keep responsibilities separated; do not blur layers.

- **`web_app` (transport layer):** parse/validate HTTP input, enforce PIN, return JSON errors. No HID logic here.
- **`input_controller` (domain/control layer):** owns the single-controller session, heartbeat/claim rules, input validation, and calls HID devices. No HTTP/Wi-Fi details here.
- **`hid_*` (device layer):** HID mappings and report behavior only. No web/Wi-Fi knowledge.
- **`wifi_portal` (connectivity layer):** Wi-Fi mode transitions, NVS credentials, reconnect/fallback, mDNS. No input/HID logic.
- **`status`/`config`:** shared state and constants. Prefer adding config values to `config.h` instead of scattering literals.
- **`web_ui.h` (frontend):** browser capture/UI only. Keep it consistent with API contracts and error codes.

When adding a feature, follow the existing path: UI/API contract -> `web_app` route/handler -> `input_controller` method -> HID/device implementation -> status/docs.

## Code quality standards

- **DRY (always):** do not duplicate logic, mappings, protocol strings, validation rules, or defaults. Reuse existing helpers/constants; centralize shared behavior. If the same rule appears twice, extract or reference a single source of truth.
- **KISS:** prefer the smallest correct change. This is a single-user embedded prototype.
- **Consistency:** match existing naming, formatting, file layout, and error-code style (`{"ok":false,"error":"..."}`).
- **Safety first:** never leave keys/buttons stuck. Preserve/reuse release-all paths for blur, page hide, disconnect/timeout, reset, and OTA start.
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

CI (`.github/workflows/build.yml`) runs `pio run` on push/PR; it does not prove on-device HID behavior.

## Change checklist

- [ ] Change is scoped and follows existing module boundaries.
- [ ] No duplicated logic/constants/protocol strings (DRY).
- [ ] Input validation and release-all safety paths still work.
- [ ] `config.h` version bumped when firmware behavior changes.
- [ ] Docs/changelog updated when user-visible behavior changes.
- [ ] `pio run` passed (or failure explained).
- [ ] Any untested hardware/browser cases are clearly listed.
- [ ] `AGENTS.md` updated if process/structure/expectations changed (timestamp refreshed).
