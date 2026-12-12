# Implementation Plan (v1 Prototype)

This plan implements the project defined in `README.md` (SSOT). Do not duplicate requirements here.

> **Status (2026-12-12):** Implemented through v0.5.0. Mouse, media keys, PIN session auth with
> auto-lock, OTA, soft-keyboard text input, desktop pointer capture, and USB/BLE dual HID output
> are included.
> The planned WebSocket transport was replaced by HTTP POST JSON (see §4). Both PlatformIO
> environments build; on-hardware validation remains pending (no board attached during development).

## 0) Actual stack
- **PlatformIO + Arduino-ESP32 4.x (ESP32-S3)**
- **USB:** native USB-OTG composite HID: `USBHIDKeyboard` + `USBHIDMouse` + `USBHIDConsumerControl`
- **Bluetooth:** BLE HID over GATT (HOGP) composite device via Arduino-ESP32 `BLE`/`BLEHIDDevice`
  (keyboard + 5-button mouse + consumer); Just Works pairing + bonding + LE Secure Connections
- **Output routing:** `HidOutput` (Both/USB-only/BLE-only) persisted with `Preferences`
- **Web server:** Arduino-ESP32 `WebServer` (synchronous, sufficient for a single controller)
- **Transport:** HTTP POST JSON endpoints (no WebSocket), heartbeat via periodic claim
- **Config/storage:** `Preferences` (NVS) for Wi-Fi credentials and output route
- **Wi-Fi:** AP fallback + STA retry
- **mDNS:** `ESPmDNS` (`esp32-kb.local`)
- **OTA:** `ArduinoOTA` on STA (`:3232`)
- **Static UI:** embedded HTML string in `include/web_ui.h`

## 1) Module boundaries (as built)

```text
src/
  main.cpp                 # boot, OTA wiring, status logging
  ble_hid.cpp              # BLE HOGP device, report map, advertising/connect state
  hid_output.cpp           # output route (Both/USB/BLE) + NVS persistence
  hid_devices.cpp          # owns composite USB HID instances (construction order matters)
  hid_keyboard.cpp         # US map, browser code -> HID, USB/BLE fan-out, press/release/release_all
  hid_mouse.cpp            # relative move (report chunking), buttons, wheel/pan, USB/BLE fan-out
  hid_media.cpp            # consumer-page map + press/release, USB/BLE fan-out
  input_controller.cpp     # single-client lock, validation, output mode, release-all safety
  web_app.cpp              # HTTP routes, PIN gate, JSON handlers
  wifi_portal.cpp          # AP config mode, STA connect/retry/fallback, NVS creds
  status.cpp
include/
  config.h                 # constants (AP creds, PIN, OTA, BLE name, output mode, timeouts)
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
- `GET /api/status` -> status snapshot (open)
- `POST /api/session` -> `{pin}` unlocks and returns a short-lived session token
- `POST /api/lock` -> `{}` locks the session and releases inputs (auth required)
- `POST /api/pin` -> `{currentPin, newPin}` changes the stored PIN (auth required)
- `POST /api/wifi` -> `{ssid, password}` (auth)
- `POST /api/output` -> `{mode:"both"|"usb"|"ble"}` selects the output route; releases all inputs
  before applying and persists the choice in NVS (auth)
- `POST /api/ws/claim` -> `{clientId}`; also used as heartbeat refresh (auth)
- `POST /api/ws/release` -> `{clientId}` (auth)
- `POST /api/ws/release_all` -> `{clientId, reason}` (auth)
- `POST /api/key` -> `{clientId, event:"down"|"up", code}` keyboard or media code (auth)
- `POST /api/text` -> `{clientId, text}` printable US-ASCII text for soft keyboards/paste;
  `\n`/`\t`/`\b` map to Enter/Tab/Backspace; max 128 chars per request (auth)
- `POST /api/mouse/move` -> `{clientId, dx, dy, wheel, pan}` (auth)
- `POST /api/mouse/button` -> `{clientId, button, action:"down"|"up"|"click"}` (auth)
- `POST /api/capture_state` -> `{clientId, active}` (auth)
- `POST /api/reset` -> `{clientId, wipeWifi}`; session reset releases all inputs and drops the
  controller claim, `wipeWifi:true` also erases saved Wi-Fi + stored PIN and reboots into AP mode (auth)

Mutating endpoints require auth: `X-Session-Token` (preferred) or `X-Control-Pin` fallback. The web UI
uses `/api/session`. Arduino-ESP32's `WebServer` only collects a few headers by default, so
`WebApp::begin` registers `X-Control-Pin`, `X-Session-Token`, `Origin`, `Content-Type`, and `Host`.
Mutating JSON requests also enforce a same-host Origin/Host check.

### UI sections
- **Status:** Wi-Fi mode/SSID/IP, controller, USB HID, Bluetooth, auth, mouse, media, device info
  (chip/uptime/heap/OTA/BLE)
- **Unlock/Lock/Change PIN** controls (session token stored in browser sessionStorage)
- **Wi-Fi config form** (auth required)
- **Output Route** selector: Both (default) / USB only / Bluetooth only (auth required)
- **Unified control surface** with a transparent text sink: physical key codes via `/api/key`,
  IME/soft-keyboard text via `/api/text`; desktop Pointer Lock or touch drag for mouse
- **Media buttons:** Vol -, Vol +, Mute, Play/Pause, Prev, Next
- **Release All Inputs** + Reconnect
- **Reset:** Reset Session (release inputs + drop claim) and Factory Reset (erase Wi-Fi + stored PIN + reboot to AP)

### Browser input behavior
- Keyboard only captured while the capture text sink is focused and a controller session exists.
- Physical keys: `preventDefault()`/`stopPropagation()`, then `/api/key` with
  `KeyboardEvent.code`. IME events (`keyCode 229`, empty/`Unidentified` code) are **not**
  prevented; `beforeinput`/`compositionend` forward characters to `/api/text`.
- Pasted text is read from the clipboard event and normalized (`\r\n` -> `\n`).
- `release_all` on capture blur, window blur, `visibilitychange`, `pagehide`, manual button.
- Desktop pad: first click calls `requestPointerLock()` (with `unadjustedMovement`, plain retry);
  `movementX`/`movementY` are coalesced per animation frame and re-flushed on request completion.
  Physical buttons/wheel are forwarded while locked. If lock is unavailable, hold-and-drag remains.
- Touch pad: drag deltas use `setPointerCapture`; a short tap (<350 ms, <8 px) sends a left click.
- Presence refresh POSTs `/api/ws/claim` every 5s; server timeout is 15s.
- `WiFi.setSleep(false)` once STA is connected (modem sleep adds 100 ms-class latency spikes).

## 4) HTTP protocol (replaces the planned WebSocket)

Request bodies (client -> ESP32):
```json
{"clientId":"<uuid>","event":"down","code":"KeyA"}
{"clientId":"<uuid>","event":"up","code":"KeyA"}
{"clientId":"<uuid>","text":"Hello\n"}
{"clientId":"<uuid>","reason":"manual"}
{"clientId":"<uuid>","dx":12,"dy":-4,"wheel":1,"pan":0}
{"clientId":"<uuid>","button":"left","action":"down"}
{"clientId":"<uuid>","active":true}
```

Responses: `{"ok":true,...}` on success; `{"ok":false,"error":"<code>"}` otherwise.
Error codes include `unauthorized`, `pin_required`, `bad_pin`, `pin_length`, `wrong_pin`,
`too_many_attempts`, `bad_origin`, `bad_content_type`, `busy`, `bad_client_id`,
`unsupported_code`, `bad_key_event`, `bad_mouse_button`, `bad_mouse_action`,
`bad_output_mode`, `hid_not_ready`, `not_ready`, `empty_text`, `text_too_long`.

Validation rules:
- Declared `clientId` min length 8; only the claiming client may send input (`busy` otherwise).
- Only known `event`/`action` values; unknown key codes rejected with `unsupported_code`.
- Mouse ints clamped to +/-4096 per request; HID layer splits into +/-127 reports.
- Single controller lock with 15s stale takeover; release-all on timeout/disconnect.

## 5) HID mapping (as built)
- Keyboard: static US map for letters, digits, punctuation, whitespace, arrows, modifiers,
  F1-F12, Insert/Delete/Home/End/PageUp/PageDown, CapsLock, numpad, PrintScreen/ScrollLock/Pause.
- Text: ASCII char -> key + Shift table for `/api/text`; per-key press/release delays; Shift is
  released only if `typeText` pressed it. Unsupported bytes (non-ASCII/emoji) are skipped.
- Media: `KeyboardEvent.code` -> USB consumer usage (volume/mute, transport, browser/launcher,
  brightness, sleep). One consumer usage at a time.
- Mouse: relative X/Y/wheel/pan, 5 buttons (left/right/middle/back/forward), press/hold/click.
- BLE reports: Report ID 1 keyboard (modifiers + reserved + 6 keys), Report ID 2 mouse (5 buttons +
  X/Y/wheel), Report ID 3 consumer (16-bit usage array). Pan is USB-only.
- Pressed state tracked per device; `releaseAllInputs()` releases keyboard, mouse and media.
- One mapping/pressed-state implementation fans out to USB and/or BLE; an action succeeds if any
  enabled transport accepts it. BLE-only input requires a connected host.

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
  controller timeout, controller release, output-route switch, BLE disconnect, OTA start.
- BLE links are re-advertised automatically after disconnect; local pressed state is cleared so a
  reconnect cannot leave a key held on the host.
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
6. Bluetooth: pair on each OS, verify keyboard/mouse/scroll/media, disconnect/reconnect.
7. Output-route switching (Both/USB/BLE) and coexistence (USB + BLE at once).
8. AP config mode + NVS save/reconnect.
9. Disconnect safety (blur/tab close/timeout/BLE drop).
10. OTA update once STA is connected.
11. Cross-OS validation.

## 9) Acceptance tests
Code paths implemented; hardware checks still to be performed:
- [ ] Linux sees composite keyboard + mouse + media device and receives input
- [ ] Windows sees composite device and receives input
- [ ] Android via OTG sees keyboard/mouse and receives input
- [ ] First boot/no creds starts AP `esp32 keyboard` and serves config page
- [ ] Saving Wi-Fi creds stores them and ESP32 connects to STA
- [ ] Control page shows live status (Wi-Fi/controller/HID/mouse/media/device)
- [ ] Click-to-capture box sends keydown/keyup (incl. modifiers/combos where OS allows)
- [ ] Android soft keyboard opens and typed/pasted text reaches the target via `/api/text`
- [ ] Desktop pad captures the pointer and moves smoothly without an edge; `Esc` releases
- [ ] Trackpad moves pointer; tap clicks; hold buttons drag; wheel scrolls
- [ ] Media buttons and real media keys change volume/playback
- [ ] BLE pairs as `ESP32 KB Bridge` on Windows/Linux/Android/iOS/macOS and sends keyboard/mouse/media
- [ ] Output route switches between Both/USB only/Bluetooth only and persists across reboot
- [ ] USB and BLE can both receive input in Both mode
- [ ] BLE disconnect releases held inputs; reconnect works without stuck keys
- [ ] Second browser client is rejected as busy
- [ ] Blur/tab close/timeout releases keys, mouse buttons and media keys
- [ ] Requests without/wrong PIN get `401`
- [ ] OTA update succeeds over Wi-Fi
- [ ] HID-only USB mode (no CDC) in v1 firmware build

## 10) Known limitations
- Browser/OS may intercept some shortcuts before page capture.
- US layout mapping only in v1 (no remapping UI).
- Relative mouse only (no absolute positioning/touch mapping). BLE mouse has no horizontal pan.
- BLE pairing uses Just Works (no passkey) with bonding; anyone in radio range can attempt pairing.
- BLE and Wi-Fi share the radio; heavy traffic may add latency to either.
- Soft-keyboard input is ASCII-only on a US layout; IME composition of non-Latin scripts is skipped.
- Pointer Lock depends on browser support; blocked environments fall back to hold-and-drag.
  The device serves plain HTTP, so browser policy for non-secure origins applies.
- Soft PIN over plain HTTP; trusted LAN only, no TLS.
- Some Android devices need powered OTG/hub for stable power.
- OTA and AP/control credentials are compile-time defaults; change them per deployment.

## 11) Handoff notes
- Build: `pio run` (both envs: `esp32-s3-devkitc-1`, `esp32-s3-ota`).
- Flash over the UART/COM port; native USB is HID-only (CDC disabled).
- The repo is the source of truth; there is no tracked Arduino IDE flat copy.
- Keep protocol strings and mappings centralized; update `README.md` and this plan with changes.
