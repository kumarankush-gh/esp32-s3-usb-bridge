# Implementation Plan (v1 Prototype)

This plan implements the project defined in `README.md` (SSOT). Do not duplicate requirements here.

> **Status (2026-12-12):** Implemented. Mouse, media keys, control PIN and OTA are included.
> The planned WebSocket transport was replaced by HTTP POST JSON (see §4). Both PlatformIO
> environments build; on-hardware validation remains pending (no board attached during development).

## 0) Actual stack
- **PlatformIO + Arduino-ESP32 3.x (ESP32-S3)**
- **USB:** native USB-OTG composite HID: `USBHIDKeyboard` + `USBHIDMouse` + `USBHIDConsumerControl`
- **Web server:** Arduino-ESP32 `WebServer` (synchronous, sufficient for a single controller)
- **Transport:** HTTP POST JSON endpoints (no WebSocket), heartbeat via periodic claim
- **Config/storage:** `Preferences` (NVS) for Wi-Fi credentials
- **Wi-Fi:** AP fallback + STA retry
- **mDNS:** `ESPmDNS` (`esp32-kb.local`)
- **OTA:** `ArduinoOTA` on STA (`:3232`)
- **Static UI:** embedded HTML string in `include/web_ui.h`

## 1) Module boundaries (as built)

```text
src/
  main.cpp                 # boot, OTA wiring, status logging
  hid_devices.cpp          # owns composite HID instances (construction order matters)
  hid_keyboard.cpp         # US map, browser code -> HID, press/release/release_all
  hid_mouse.cpp            # relative move (report chunking), buttons, wheel/pan
  hid_media.cpp            # consumer-page map + press/release
  input_controller.cpp     # single-client lock, validation, release-all safety
  web_app.cpp              # HTTP routes, PIN gate, JSON handlers
  wifi_portal.cpp          # AP config mode, STA connect/retry/fallback, NVS creds
  status.cpp
include/
  config.h                 # constants (AP creds, PIN, OTA, timeouts)
  web_ui.h                 # embedded single-page UI
```

Design rules (kept):
- Transport/handlers validate only; they call `InputController` (no HID logic in web layer).
- `hid_*` modules know HID codes/mappings only; no Wi-Fi/web knowledge.
- `wifi_portal` owns mode transitions and persistence.
- All modules read/write `StatusState` for the UI.

## 2) State machine (v1)
- `BOOT` -> init status + HID -> load Wi-Fi creds from NVS
- `AP_CONFIG` (no creds / connect fail / fallback) -> start AP (`esp32 keyboard` / `ankush007`), serve UI
- `STA_CONNECTING` -> connect, timeout/retry (`WIFI_CONNECT_TIMEOUT_MS`, `WIFI_RETRY_INTERVAL_MS`)
- `STA_READY` -> serve control UI, start mDNS/OTA, accept one controller client, process input
- `STA_DROPPED` -> retry STA; after `STA_FALLBACK_TO_AP_MS` fall back to `AP_CONFIG`

## 3) Web/UI (as built)

### Endpoints
- `GET /` -> single-page UI (open)
- `GET /api/status` -> status snapshot (open, no control capability)
- `POST /api/wifi` -> `{ssid, password}` (PIN)
- `POST /api/ws/claim` -> `{clientId}`; also used as heartbeat refresh (PIN)
- `POST /api/ws/release` -> `{clientId}` (PIN)
- `POST /api/ws/release_all` -> `{clientId, reason}` (PIN)
- `POST /api/key` -> `{clientId, event:"down"|"up", code}` keyboard or media code (PIN)
- `POST /api/mouse/move` -> `{clientId, dx, dy, wheel, pan}` (PIN)
- `POST /api/mouse/button` -> `{clientId, button, action:"down"|"up"|"click"}` (PIN)
- `POST /api/capture_state` -> `{clientId, active}` (PIN)
- `POST /api/reset` -> `{clientId, wipeWifi}`; session reset releases all inputs and drops the
  controller claim, `wipeWifi:true` also erases saved Wi-Fi and reboots into AP mode (PIN)

All mutating endpoints require header `X-Control-Pin` (default `1234`, `Config::CONTROL_PIN`;
empty string disables the check). Arduino-ESP32's `WebServer` only collects `Authorization`/`ETag`
by default, so `WebApp::begin` registers `X-Control-Pin` via `collectHeaders()`; otherwise every
request looks header-less and fails with `pin_required`.

### UI sections
- **Status:** Wi-Fi mode/SSID/IP, controller, HID, mouse, media, device info (chip/uptime/heap/OTA)
- **Wi-Fi config form** (PIN required)
- **Control PIN** card (stored in browser localStorage)
- **Click-to-capture box** for keyboard + real media keys
- **Media buttons:** Vol -, Vol +, Mute, Play/Pause, Prev, Next
- **Trackpad:** drag to move, tap to left-click, hold Left/Right/Middle for drags,
  wheel buttons + mouse wheel, pointer-speed slider
- **Release All Inputs** + Reconnect
- **Reset:** Reset Session (release inputs + drop claim) and Factory Reset (erase Wi-Fi + reboot to AP)

### Browser input behavior
- Keyboard only captured while the capture box is focused and a controller session exists.
- `preventDefault()`/`stopPropagation()` while capturing.
- `release_all` on capture blur, window blur, `visibilitychange`, `pagehide`, manual button.
- Mouse moves are accumulated and sent at most every 40ms; large deltas are chunked by firmware.
- Presence refresh POSTs `/api/ws/claim` every 5s; server timeout is 15s.

## 4) HTTP protocol (replaces the planned WebSocket)

Request bodies (client -> ESP32):
```json
{"clientId":"<uuid>","event":"down","code":"KeyA"}
{"clientId":"<uuid>","event":"up","code":"KeyA"}
{"clientId":"<uuid>","reason":"manual"}
{"clientId":"<uuid>","dx":12,"dy":-4,"wheel":1,"pan":0}
{"clientId":"<uuid>","button":"left","action":"down"}
{"clientId":"<uuid>","active":true}
```

Responses: `{"ok":true,...}` on success; `{"ok":false,"error":"<code>"}` otherwise.
Error codes include `pin_required`, `bad_pin`, `busy`, `bad_client_id`, `unsupported_code`,
`bad_key_event`, `bad_mouse_button`, `bad_mouse_action`, `hid_not_ready`, `not_ready`.

Validation rules:
- Declared `clientId` min length 8; only the claiming client may send input (`busy` otherwise).
- Only known `event`/`action` values; unknown key codes rejected with `unsupported_code`.
- Mouse ints clamped to +/-4096 per request; HID layer splits into +/-127 reports.
- Single controller lock with 15s stale takeover; release-all on timeout/disconnect.

## 5) HID mapping (as built)
- Keyboard: static US map for letters, digits, punctuation, whitespace, arrows, modifiers,
  F1-F12, Insert/Delete/Home/End/PageUp/PageDown, CapsLock, numpad, PrintScreen/ScrollLock/Pause.
- Media: `KeyboardEvent.code` -> USB consumer usage (volume/mute, transport, browser/launcher,
  brightness, sleep). One consumer usage at a time.
- Mouse: relative X/Y/wheel/pan, 5 buttons (left/right/middle/back/forward), press/hold/click.
- Pressed state tracked per device; `releaseAllInputs()` releases keyboard, mouse and media.

## 6) Wi-Fi config & persistence
- NVS keys: `wifi_ssid`, `wifi_pass`.
- First boot / missing creds -> AP mode.
- Config POST saves creds, then attempts STA connect.
- STA connect timeout ~20s + 5s retry; fallback to AP after ~60s without STA.
- AP credentials fixed for v1 (`esp32 keyboard` / `ankush007`).
- OTA password fixed for v1 (`ankush007`, `Config::OTA_PASSWORD`); change before real use.

## 7) Safety / reliability
- Single controller lock; heartbeat/presence timeout; stale takeover after 15s.
- `release_all` on: explicit request, capture blur, page hidden/unload, window blur,
  controller timeout, controller release, OTA start.
- `reset_all` (Reset Session / Factory Reset) always releases every HID input and drops any
  controller claim; Factory Reset clears the `kbwifi` NVS namespace and restarts to AP mode.
- Reject second controller with explicit `busy`.
- Non-blocking loop; short handlers.
- Do not log Wi-Fi password; PIN/OTA password are compile-time constants (not logged except PIN at boot).

## 8) Bring-up / test order (de-risk USB first)
1. HID-only smoke test (enumerate as keyboard/mouse/media, type/point on Linux/Windows).
2. Confirm which USB-C port is native OTG.
3. Android OTG test.
4. Wi-Fi STA + page over HTTP; mDNS.
5. Controller claim + key/mouse/media capture; status.
6. AP config mode + NVS save/reconnect.
7. Disconnect safety (blur/tab close/timeout).
8. OTA update once STA is connected.
9. Cross-OS validation.

## 9) Acceptance tests
Code paths implemented; hardware checks still to be performed:
- [ ] Linux sees composite keyboard + mouse + media device and receives input
- [ ] Windows sees composite device and receives input
- [ ] Android via OTG sees keyboard/mouse and receives input
- [ ] First boot/no creds starts AP `esp32 keyboard` and serves config page
- [ ] Saving Wi-Fi creds stores them and ESP32 connects to STA
- [ ] Control page shows live status (Wi-Fi/controller/HID/mouse/media/device)
- [ ] Click-to-capture box sends keydown/keyup (incl. modifiers/combos where OS allows)
- [ ] Trackpad moves pointer; tap clicks; hold buttons drag; wheel scrolls
- [ ] Media buttons and real media keys change volume/playback
- [ ] Second browser client is rejected as busy
- [ ] Blur/tab close/timeout releases keys, mouse buttons and media keys
- [ ] Requests without/wrong PIN get `401`
- [ ] OTA update succeeds over Wi-Fi
- [ ] HID-only USB mode (no CDC) in v1 firmware build

## 10) Known limitations
- Browser/OS may intercept some shortcuts before page capture.
- US layout mapping only in v1 (no remapping UI).
- Relative mouse only (no absolute positioning/touch mapping).
- Soft PIN over plain HTTP; trusted LAN only, no TLS.
- Some Android devices need powered OTG/hub for stable power.
- OTA and AP/control credentials are compile-time defaults; change them per deployment.

## 11) Handoff notes
- Build: `pio run` (both envs: `esp32-s3-devkitc-1`, `esp32-s3-ota`).
- Flash over the UART/COM port; native USB is HID-only (CDC disabled).
- Arduino IDE flat copy lives in `esp32_s3_keyboard_bridge/`; keep it in sync and do not add
  a duplicate `main.cpp` there (the `.ino` provides `setup()`/`loop()`).
- Keep protocol strings and mappings centralized; update `README.md` and this plan with changes.
