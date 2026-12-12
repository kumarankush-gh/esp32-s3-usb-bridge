# esp32-s3-usb-bridge

Turn an **ESP32-S3** into a **USB and/or Bluetooth HID keyboard, mouse, and media remote** that you
control from a web page over Wi-Fi. The target machine sees a normal HID device over USB, Bluetooth
LE, or both — no drivers, no software on the host.

[![build](https://github.com/kumarankush-gh/esp32-s3-usb-bridge/actions/workflows/build.yml/badge.svg)](https://github.com/kumarankush-gh/esp32-s3-usb-bridge/actions/workflows/build.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![version](https://img.shields.io/badge/version-0.4.0-informational.svg)](CHANGELOG.md)
[![platform](https://img.shields.io/badge/platform-ESP32--S3-orange.svg)](https://www.espressif.com/en/products/socs/esp32-s3)

> **Status:** working prototype, single-user, trusted-LAN only. Not hardened for the open internet.

---

## Features

| Feature | Details |
| --- | --- |
| **Keyboard** | Full US-layout typing via browser `keydown`/`keyup`, including modifiers, arrows, function keys, and shortcuts |
| **Soft keyboard** | On phones/tablets the capture box raises the on-screen keyboard; typed text (including paste) is sent through `/api/text` |
| **Mouse** | Desktop click-to-capture (Pointer Lock) with real mouse move/click/scroll; touch drag fallback, 5 buttons (left/right/middle/back/forward) |
| **Media keys** | Volume ±, mute, play/pause, previous, next (USB and Bluetooth consumer control) |
| **Composite HID** | Keyboard + mouse + consumer control in **one** USB device and one BLE HID device |
| **Output routing** | Choose **Both** (default), **USB only**, or **Bluetooth only** from the web UI; the choice persists in NVS |
| **Bluetooth HID** | HID over GATT (HOGP) with keyboard, 5-button mouse, and media; default name `ESP32 KB Bridge` |
| **Web UI** | Served from the ESP32 itself; embedded HTML/CSS/JS, no build step |
| **Wi-Fi setup** | Captive-style AP mode on first boot, then STA with NVS-stored credentials |
| **Control PIN** | All mutating API calls require an `X-Control-Pin` header |
| **Single controller** | One browser owns input at a time; others get `busy` |
| **Safety releases** | Inputs are released on blur, page hide, timeout, BLE disconnect, or on demand |
| **Reset** | Session reset (release inputs + drop claim) and factory reset (erase Wi-Fi, reboot to AP) |
| **OTA updates** | ArduinoOTA over Wi-Fi (`esp32-kb.local:3232`) |

---

## Hardware

- **ESP32-S3** board with native USB-OTG (tested on a generic **N16R8**: 16 MB flash / 8 MB PSRAM)
- Two USB-C ports are common:
  - **Native USB / OTG** (`USB`, `OTG`, `NATIVE`) → **this is the HID port, connect it to the target**
  - **UART / USB-serial** (`UART`, `COM`, `CH340`, `CP210x`) → used for flashing and logs

Power and HID both come from the native port. If the target does not see a keyboard, you are almost
certainly plugged into the UART port — or you are in Bluetooth-only mode with no BLE host connected.

Bluetooth output needs only **power** (any USB port or a charger); the ESP32-S3 does not support
Bluetooth Classic, so the target must support **Bluetooth LE HID (HOGP)**. Android, Windows, Linux,
iOS, and macOS do.

> Android targets may need a **powered OTG adapter/hub** — the ESP32 can draw more current than a
> phone supplies.

---

## Quick start

### 1. Build and flash

```bash
git clone git@github.com:kumarankush-gh/esp32-s3-usb-bridge.git
cd esp32-s3-usb-bridge
pio run -t upload
```

Requires [PlatformIO](https://platformio.org/) (CLI or the VS Code extension). The default env is
`esp32-s3-devkitc-1`; adjust `board` / `board_build.flash_size` in `platformio.ini` for other boards.

USB CDC is disabled (`ARDUINO_USB_CDC_ON_BOOT=0`) so the native port is HID-only. Flash through the
**UART port**. If your board only exposes the native port, enter ROM boot mode (hold **BOOT**, tap
**RESET**, release **BOOT**) or temporarily enable CDC.

### 2. Join the device's network

On first boot (or after a factory reset) the ESP32 has no saved Wi-Fi and starts an AP:

| Setting | Value |
| --- | --- |
| SSID | `esp32 keyboard` |
| Password | `ankush007` |
| URL | `http://192.168.4.1/` |

Open the page, enter your home Wi-Fi credentials, and save. The device switches to STA mode. If it
cannot connect within 60 s it falls back to AP mode. Once connected it is reachable at its LAN IP
or at `http://esp32-kb.local/` (mDNS, network-dependent).

### 3. Connect the target

Choose how input reaches the target:

- **USB:** plug the **native USB port** into the target machine. It should enumerate as a composite
  keyboard/mouse/consumer device.
- **Bluetooth:** pair the target with **`ESP32 KB Bridge`**. Pairing uses BLE Just Works (no PIN) and
  bonds for reconnects. The ESP32 needs power only.
- **Both:** do both; the **Output Route** selector in the web UI controls which transports receive
  input. The default is **Both**.

### 4. Control it

1. Open the web UI from a second device on the same network.
2. Enter the control PIN (default `1234`) and click **Save PIN**.
3. Tap/click the **"Click here to capture keyboard"** box. On desktop, type with your keyboard; on
   Android/iOS the on-screen keyboard opens and typed or pasted text is forwarded to the target.
4. In the **Mouse / Trackpad** card, click the pad on a desktop to capture the pointer (move, click
   and scroll with your real mouse; press **Esc** to release). On touch, drag to move, tap to
   left-click, and use the wheel buttons.
5. Use the **Output Route** selector to send input to USB, Bluetooth, or both. Switching releases
   all pressed inputs first.
6. Use **Release All Inputs** if anything sticks.

---

## Bluetooth pairing

- **Device name:** `ESP32 KB Bridge` (`Config::BLE_DEVICE_NAME` in `include/config.h`).
- **Security:** BLE Just Works + bonding + LE Secure Connections. There is **no PIN/passkey yet**;
  a future version can add BLE security (see Roadmap).
- The ESP32 advertises whenever no host is connected and automatically re-advertises after a
  disconnect. Up to one BLE host is connected at a time.
- On the target, open Bluetooth settings, scan, and select **`ESP32 KB Bridge`**. It appears as a
  keyboard with mouse and media controls.
- If the BLE link drops, all pressed inputs are released so the host cannot keep a key stuck.
- Bluetooth mouse reports carry X/Y and the vertical wheel; horizontal **pan is USB-only**.
- Bluetooth output does not require a data connection to the target; power the ESP32 from any port.

---

## Control PIN

Every mutating endpoint requires the header `X-Control-Pin`. The UI stores the PIN in that
browser's `localStorage` (`kb_pin`).

```cpp
// include/config.h
constexpr const char *CONTROL_PIN = "1234";  // "" disables the check (not recommended)
```

Missing header → `401 {"ok":false,"error":"pin_required"}`. Wrong value → `401 ... "bad_pin"`.

> **Note:** Arduino-ESP32's `WebServer` does not collect custom headers by default.
> `WebApp::begin()` registers `X-Control-Pin` with `collectHeaders()`; without that, every request
> looks header-less and fails with `pin_required`.

---

## Reset

| Button | What it does |
| --- | --- |
| **Reset Session** | Releases all keyboard/mouse/media inputs and drops the active controller claim. The page reconnects automatically. Safe to use anytime. |
| **Factory Reset** | Everything above **plus** erases the saved Wi-Fi credentials from NVS and reboots into AP mode. Also clears the browser's saved PIN and client id. |

Both are backed by `POST /api/reset` (`{clientId, wipeWifi}`).

---

## HTTP API

Base URL is `http://<device-ip>/` (port 80). Requests are JSON; all `/api/*` endpoints **except**
`/api/status` require `X-Control-Pin`.

| Method | Path | Body | Notes |
| --- | --- | --- | --- |
| `GET` | `/` | — | Web UI |
| `GET` | `/api/status` | — | Status snapshot (open, no PIN) |
| `POST` | `/api/wifi` | `{ssid, password}` | Save credentials and reconnect |
| `POST` | `/api/output` | `{mode:"both"\|"usb"\|"ble"}` | Select output route; releases all inputs first. Persists in NVS |
| `POST` | `/api/ws/claim` | `{clientId}` | Become the controller (`409 busy` if taken) |
| `POST` | `/api/ws/release` | `{clientId}` | Give up control |
| `POST` | `/api/ws/release_all` | `{clientId, reason}` | Release every held key/button |
| `POST` | `/api/key` | `{clientId, event:"down"\|"up", code}` | `code` is a browser `KeyboardEvent.code` (e.g. `KeyA`, `ShiftLeft`, `ArrowUp`) or a media code such as `AudioVolumeUp` |
| `POST` | `/api/text` | `{clientId, text}` | Types printable US-layout text; `\n` = Enter, `\t` = Tab, `\b` = Backspace; max 128 chars per request |
| `POST` | `/api/mouse/move` | `{clientId, dx, dy, wheel, pan}` | Relative movement |
| `POST` | `/api/mouse/button` | `{clientId, button, action}` | `button`: `left`\|`right`\|`middle`\|`back`\|`forward`; `action`: `down`\|`up`\|`click` |
| `POST` | `/api/capture_state` | `{clientId, active}` | Tells the device whether the capture box is focused |
| `POST` | `/api/reset` | `{clientId, wipeWifi}` | `wipeWifi:true` erases Wi-Fi and reboots to AP |

Example — press and release `A`:

```bash
curl -s -X POST http://esp32-kb.local/api/key \
  -H 'Content-Type: application/json' \
  -H 'X-Control-Pin: 1234' \
  -d '{"clientId":"demo","event":"down","code":"KeyA"}'

curl -s -X POST http://esp32-kb.local/api/key \
  -H 'Content-Type: application/json' \
  -H 'X-Control-Pin: 1234' \
  -d '{"clientId":"demo","event":"up","code":"KeyA"}'
```

Example — mouse click:

```bash
curl -s -X POST http://esp32-kb.local/api/mouse/button \
  -H 'Content-Type: application/json' \
  -H 'X-Control-Pin: 1234' \
  -d '{"clientId":"demo","button":"left","action":"click"}'
```

Example — type text (soft-keyboard transport):

```bash
curl -s -X POST http://esp32-kb.local/api/text \
  -H 'Content-Type: application/json' \
  -H 'X-Control-Pin: 1234' \
  -d '{"clientId":"demo","text":"Hello, world!\n"}'
```

Errors are `{"ok":false,"error":"<code>"}`. Common codes: `pin_required`, `bad_pin`, `busy`,
`invalid_json`, `not_controller`, `not_ready`, `empty_text`, `text_too_long`, `bad_output_mode`.

`GET /api/status` includes `hid.ready`, `output.mode`/`output.usb`/`output.ble`, and BLE state under
`ble` (`ready`, `connected`, `advertising`, `name`, `address`).

Example — switch to Bluetooth-only output and back to both:

```bash
curl -s -X POST http://esp32-kb.local/api/output \
  -H 'Content-Type: application/json' \
  -H 'X-Control-Pin: 1234' \
  -d '{"mode":"ble"}'

curl -s -X POST http://esp32-kb.local/api/output \
  -H 'Content-Type: application/json' \
  -H 'X-Control-Pin: 1234' \
  -d '{"mode":"both"}'
```

---

## OTA updates

Once the device is on your Wi-Fi, ArduinoOTA is available:

- Host: `esp32-kb.local` (or the IP), **port `3232`**
- Password: `Config::OTA_PASSWORD` in `include/config.h`

```bash
pio run -e esp32-s3-ota -t upload
# or, if mDNS does not resolve:
pio run -e esp32-s3-ota -t upload --upload-port <device-ip>
```

The OTA environment uses `espota` and releases all HID inputs before an update starts.

---

## Troubleshooting

**UI says "PIN required. Enter the control PIN…"**
- You are likely running firmware older than `0.2.0`. Check the Notes card for the version.
- Hard-reload the page (**Ctrl+F5**) — old UI is cached client-side.
- Re-enter the PIN and click **Save PIN**.

**Android on-screen keyboard does not open, or typed text does nothing**
- Tap directly inside the dashed capture box; the keyboard opens only for the focused text sink.
- If the hint says the firmware is too old, update to `v0.3.0` or newer — soft-keyboard text uses
  the new `POST /api/text` endpoint.
- Non-US characters and emoji cannot be typed on a US layout and are skipped.

**Desktop pointer stops at the mouse-pad edge**
- Click the pad once to capture the pointer; the cursor is hidden until you press **Esc**.
- If the browser blocks Pointer Lock (some kiosk/embedded browsers), the pad falls back to
  hold-and-drag: keep the left button down while dragging inside the pad.

**Target does not see a keyboard/mouse**
- Confirm you used the **native USB/OTG** port, not UART.
- In the web UI, check that the **Output Route** is `Both` or `USB only`, and that **USB HID** says
  `ready`.
- Unplug and replug the native cable after flashing so the host re-enumerates.
- On Android, use a powered OTG adapter.

**Bluetooth device does not appear, or input does nothing over Bluetooth**
- Check the **Bluetooth** status pill: it should say `advertising` (waiting for a host) or
  `connected`. `not ready` means BLE failed to start — reboot and check the UART log at `115200`.
- Set the **Output Route** to `Both` or `Bluetooth only`; `USB only` deliberately skips BLE.
- Remove/forget `ESP32 KB Bridge` on the host and pair again if it connected before a firmware
  change. BLE bonds are stored on both sides.
- Bluetooth mouse input has no horizontal pan; use USB if you need pan.

**`esp32-kb.local` does not resolve**
- Use the device IP from your router instead; many networks block or don't forward mDNS.

**Device is stuck / Wi-Fi is broken**
- Open the UI and choose **Factory Reset**, or hold the board in ROM boot mode and re-flash over UART.

**Nothing on the serial monitor**
- Expected: USB CDC is disabled. Use the UART port to see logs at `115200`.

**`pio run` fails on flash size**
- The config assumes **16 MB** flash with `default_16MB.csv`. Change `board_build.flash_size` and
  `board_build.partitions` for 4 MB/8 MB boards.

---

## Security

This is a **soft-PIN** device that speaks **plain HTTP**. Anyone who can reach the device and knows
the PIN can type on the target machine.

Before real use, change all defaults in `include/config.h`:

```cpp
AP_PASS       = "ankush007";  // Wi-Fi AP password
CONTROL_PIN   = "1234";       // web/API control PIN
OTA_PASSWORD  = "ankush007";  // OTA password (also in platformio.ini --auth)
```

Use it only on a **trusted LAN**. Do not port-forward the device. Treat it like a remote keyboard
plugged into your computer — because that is exactly what it is.

Bluetooth pairing currently uses **Just Works** (no BLE PIN/passkey) with bonding and LE Secure
Connections. Anyone in radio range can attempt to pair, so only enable Bluetooth output where that is
acceptable; a future version can add a BLE passkey/security gate.

Known limitations (v1): US layout only, relative mouse only, one controller at a time, no TLS, no
per-device token, no BLE passkey. Soft-keyboard input is limited to printable ASCII. Horizontal pan
is USB-only.

Wi-Fi modem sleep is disabled once the device connects to your network to keep mouse latency low;
expect slightly higher idle power draw. BLE and Wi-Fi share the radio, so heavy traffic on one may
slightly affect the other.

---

## Project structure

```
src/
  main.cpp              boot, wiring, status loop, OTA
  ble_hid.cpp           BLE HID (HOGP) device, composite report map, advertising
  hid_devices.cpp       composite USB HID device instances
  hid_output.cpp        output route (Both/USB/BLE) + NVS persistence
  hid_keyboard.cpp      browser key code -> HID report (US layout) + text typing
  hid_mouse.cpp         relative movement, buttons, wheel
  hid_media.cpp         consumer/media key mapping
  input_controller.cpp  single-controller claim + validated actions
  web_app.cpp           HTTP routes and JSON handlers
  wifi_portal.cpp       AP/STA state machine + NVS credentials
include/
  config.h              pins, defaults, PIN, OTA, BLE name, output mode, timings
  web_ui.h              embedded web UI (HTML/CSS/JS)
  ...
docs/
  README.md             design overview
  implementation-plan.md  architecture, decisions, and roadmap
```

Further design notes live in [`docs/README.md`](docs/README.md) and
[`docs/implementation-plan.md`](docs/implementation-plan.md).

---

## Roadmap

- Layout support / key remapping (non-US layouts)
- Absolute pointer / touchpad mapping and more media keys
- BLE passkey/LESC gate instead of Just Works, plus per-host management
- Stronger auth (per-device token instead of a shared PIN)
- Diagnostics page and structured logs
- Optional WebSocket transport for lower latency

---

## License

[MIT](LICENSE) © 2026 Ankush Kumar
