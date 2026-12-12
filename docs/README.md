# ESP32-S3 Keyboard Bridge (Plan / SSOT)

> **Status:** v1 implemented, plus mouse, media keys, PIN session auth with auto-lock, OTA, soft-keyboard text,
> desktop pointer capture, and USB/BLE dual output (v0.5.0, 2026-12-12).
>
> **This file is the single source of truth (SSOT)** for goal, confirmed requirements, decisions, and open questions. Other docs should link here instead of duplicating requirements.

## 0) Implementation status (2026-12-12)

Delivered in this repository (PlatformIO, builds for both `esp32-s3-devkitc-1` and `esp32-s3-ota`):

- **Composite USB HID**: keyboard + relative mouse + consumer/media control (HID-only, CDC disabled).
- **Bluetooth HID**: HID over GATT (HOGP) composite keyboard + 5-button mouse + consumer control;
  Just Works pairing + bonding + LE Secure Connections, device name `ESP32 KB Bridge`.
- **Output routing**: `Both` (default), `USB only`, `Bluetooth only`; persisted in NVS, PIN-gated
  `POST /api/output`, and a selector in the web UI. Switching releases all inputs first.
- **Keyboard**: full US map, keydown/keyup, modifiers, stuck-key safety.
- **Soft keyboard**: transparent text sink raises the Android/iOS keyboard; IME/`beforeinput`
  characters and pastes go to `POST /api/text` (printable US ASCII).
- **Mouse**: relative move (split into HID-sized reports), left/right/middle/back/forward, wheel/pan,
  Desktop Pointer Lock capture (real mouse move/click/scroll, `Esc` to release) with a touch
  drag/tap fallback, and rAF-coalesced low-latency sending. BLE has no pan axis.
- **Media keys**: volume/mute, play/pause/stop/next/prev, browser/launcher keys; real media keys work while capture box is focused, plus on-screen buttons. Sent over USB and/or BLE consumer control.
- **Transport**: HTTP POST JSON endpoints rather than WebSocket. The planned WebSocket transport was replaced after Arduino-ESP32 3.x / WebSockets library header mismatches; single-controller claim/lock and heartbeat semantics were kept via `/api/ws/*`.
- **Auth**: PIN unlock issues a short-lived session token (`POST /api/session`, `X-Session-Token`); `X-Control-Pin` is accepted as a fallback. PIN hash stored in NVS (`auth` namespace), change via `POST /api/pin`, lock via `POST /api/lock`, auto-lock after 10 minutes idle (`Config::AUTO_LOCK_MS`). Mutating endpoints also enforce Origin/Host checks and PIN rate limiting.
- **Reset**: UI + `POST /api/reset` for session reset (release all + drop controller) and factory reset (erase Wi-Fi + stored PIN, reboot to AP).
- **OTA**: ArduinoOTA over Wi-Fi once STA is connected (`esp32-kb.local:3232`, password `ankush007`); PlatformIO `esp32-s3-ota` env added.
- **mDNS**: `http://esp32-kb.local/` when connected to STA.
- **Device info**: status API/UI shows chip, uptime, free heap, OTA state, output route, and BLE state.
- **Repo layout**: the Git repository is the source of truth; no separate Arduino IDE flat copy is tracked.
- **Debug env**: intentionally not added (user decision).

## 1) Goal
Build a prototype ESP32-S3 firmware + local web UI that lets a user type/press keys in a browser (Device B) and forwards those keystrokes to Device A as **real USB HID and/or Bluetooth LE HID input**.

### Example flow
1. ESP32-S3 is connected to **Device A** over USB-C (data + power) and/or paired over Bluetooth LE.
2. ESP32-S3 connects to Wi-Fi network `abc` (station mode).
3. **Device B** is on the same Wi-Fi (`abc`) and opens a webpage hosted by the ESP32-S3.
4. User types/presses keys in a **click-to-capture** box on that webpage.
5. ESP32-S3 sends corresponding HID keyboard events to Device A over the selected output route(s) — USB, Bluetooth, or both.

## 2) Confirmed requirements (user)

### Hardware / target
- Board: **ESP32-S3 N16R8 (USB-C), generic** (has **2 USB ports**; user unsure which to use — see §4)
- ESP32 connected to Device A via **USB and/or Bluetooth LE**
- USB-C used for **both power and data** when USB output is enabled; Bluetooth output needs only power

### Device A (controlled device)
- Must work with: **Linux, Windows, Android, iOS, macOS**
- Android will use **OTG adapter** and act as USB host; Bluetooth output works without OTG
- Input type seen by Device A: **real HID keyboard/mouse** (USB HID or BLE HOGP)

### Input scope
- Keyboard: **emulate complete keyboard** (standard keys)
- Key event model: **keydown + keyup** (recommended; supports modifiers/combos/hold)
- Layout: **US (default) only** for v1
- Mouse: **not now**, but design should allow adding later
- Media/consumer keys: **later**
- Delivery style: **live key capture** (as keys are pressed)
- Latency: **instant if possible**

### Web UI / UX
- Hosted by ESP32 on local network (plain **HTTP**)
- Unified control surface for keyboard + mouse (click to arm; desktop pointer lock / touch drag; Esc releases mouse only)
- **Single active client only** (reject additional clients with "busy")
- **PIN auth + session token** (unlock/lock/change PIN; auto-lock after idle timeout)
- Must show **connection status** (Wi-Fi, controller, USB HID, BLE, auth, capture/mouse/media state)

### Network / setup
- Same LAN only (no internet/cloud)
- Wi-Fi must be **configurable on webpage**
- First-time setup via **AP mode**
- AP credentials (v1): **SSID:** `esp32 keyboard` / **Password:** `ankush007`
- After saving Wi-Fi credentials: connect to STA (reboot or restart networking)
- If STA disconnects later: **retry STA; fall back to AP config mode after timeout** (assumed default; confirm if you prefer STA-only retry forever)
- **mDNS:** maybe/add if easy (recommended: `esp32-kb.local`)

### Software preferences / constraints
- Framework: **any** (Arduino / ESP-IDF / PlatformIO acceptable)
- Language: **any**
- Web assets: **any** (embedded in firmware or SPIFFS/LittleFS)
- USB mode: **HID-only USB** for prototype (no USB serial composite)
- Scope: **first prototype**, but structure should be **clean/extensible for production-ready evolution**

## 3) Finalized design decisions (v1)

- **Firmware baseline (recommended):** Arduino-ESP32 on PlatformIO (fastest prototype path). ESP-IDF + TinyUSB is acceptable alternative.
- **USB:** ESP32-S3 native USB OTG in **USB HID Keyboard** mode only.
- **Bluetooth:** BLE HID over GATT (HOGP); ESP32-S3 has no Bluetooth Classic. Composite keyboard + mouse + consumer report map with Just Works pairing/bonding (no passkey yet).
- **Output routing:** runtime `Both`/`USB only`/`Bluetooth only`, NVS-persisted; release all inputs before switching.
- **Transport:** HTTP POST JSON for live key/mouse/text events + status; HTTP for page/config endpoints (the planned WebSocket transport was dropped for build compatibility).
- **Client policy:** first WebSocket client becomes controller; others get `busy` and are rejected; controller disconnect releases all keys.
- **Key mapping:** browser `code` + `keydown`/`keyup` -> HID usage map (US layout). Maintain pressed-key set to prevent stuck/repeat issues and support `release_all`.
- **Safety:** send/release all pressed keys on WS disconnect, capture blur, page `visibilitychange`/`pagehide`, and server-side heartbeat timeout.
- **Config storage:** Wi-Fi credentials in NVS (Preferences/NVS). 
- **Web assets:** embedded static assets for v1 (simplest); can move to LittleFS later.
- **Status model:** AP/STA mode, STA connected/disconnected, IP, WS client connected/busy, USB HID ready (best-effort), capture active.

## 4) Critical hardware note (which USB port to use)
The user has a generic ESP32-S3 board with **2 USB-C ports** and is unsure which one to plug into Device A.

**Use the ESP32-S3 native USB (OTG) port for Device A/HID.** The other port is usually a USB-to-UART port for flashing/logs and will **not** act as a USB keyboard.

How to identify (common generic boards):
- **Native USB / OTG port** labels: `USB`, `OTG`, `NATIVE USB`, sometimes `USB-OTG` (often connected directly to ESP32-S3 GPIO19/20 internally).
- **UART port** labels: `UART`, `COM`, `USB-SERIAL`, `CH340`, `CP210x`.
- If unlabeled: test safely by plugging one port into a PC and checking whether it enumerates as the expected device when HID firmware is flashed; prefer the port marked USB/OTG on silkscreen.
- **For this project:** plug the **native USB/OTG port** into Device A (this also provides power). Use the UART port only for development flashing/logs if needed during build (but v1 runtime is HID-only).

**Plan note:** implementation should include a short README note and serial boot log message (during development builds) indicating HID mode; but final v1 is HID-only.

## 5) Open questions / assumptions (small)
- **Assumption (from "yup", please confirm if wrong):** on STA Wi-Fi drop, retry STA for ~30-60s then fall back to AP mode; after boot, prefer saved STA.
- **Board exact pinout/port labeling unknown:** first bring-up step must confirm correct USB port.
- **Android host power:** some phones may limit power via OTG; if unstable, use powered OTG/hub (hardware issue, not firmware).

## 6) Decisions log
- 2026-12-12: User confirmed core requirements (see §2).
- 2026-12-12: User confirmed: generic 2-port board (port unknown), Android OTG host, keydown+keyup, US only, full standard keys (media later), click-to-capture box, reject busy client, AP=`esp32 keyboard`/`ankush007`, HID-only USB.
- 2026-12-12: User prioritized: (1) add mouse, then media keys; ignore keymap options for now; (2) control PIN (debug env not required, OTA can be added); (3) follow recommendations.
- 2026-12-12: Transport switched from WebSocket to HTTP POST JSON after ESP32 Arduino core 3.x/WebSockets build incompatibility; API and single-controller semantics preserved.
- 2026-12-12: v0.3.0: soft-keyboard text via `POST /api/text`, desktop Pointer Lock mouse capture, rAF-coalesced mouse sending, Wi-Fi modem sleep disabled while connected.
- 2026-12-12: v0.4.0: BLE HID (HOGP) composite keyboard + mouse + media, 3-way output route (`Both`/`USB only`/`Bluetooth only`) persisted in NVS, `POST /api/output`, BLE status in the API/UI, release-all on BLE disconnect.
- 2026-12-12: v0.5.0: PIN auth hardened into session-token flow (`/api/session`, `/api/lock`, `/api/pin`), NVS-stored salted PBKDF2 PIN hash, 10-minute idle auto-lock, Origin/Host checks, rate limiting, and unified web control surface.
- 2026-12-12: Assumed STA-retry-then-AP-fallback on disconnect (needs confirmation only if different behavior wanted).

## 7) Related docs (DRY)
- `research-notes.md` - validation notes/risks/checklist (no requirement duplication)
- `architecture-options.md` - architecture options/tradeoffs
- `implementation-plan.md` - step-by-step build plan, protocol draft, acceptance tests
