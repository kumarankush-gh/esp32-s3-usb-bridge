#pragma once

#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>ESP32 Keyboard Bridge</title>
  <style>
    :root { color-scheme: light dark; --bg:#0b1020; --card:#141a2e; --muted:#9aa4bf; --ok:#2fbf71; --bad:#ff6b6b; --warn:#f5a524; --line:#2a3357; }
    @media (prefers-color-scheme: light) { :root { --bg:#f5f7fb; --card:#ffffff; --muted:#5a647a; --line:#dbe2f2; } body{color:#111;} }
    body { margin:0; font-family: system-ui, -apple-system, Segoe UI, Roboto, sans-serif; background:var(--bg); }
    .wrap { max-width: 980px; margin: 0 auto; padding: 16px; }
    h1 { margin: 0 0 8px; font-size: 1.4rem; }
    .sub { color: var(--muted); margin-bottom: 16px; font-size: .95rem; }
    .grid { display:grid; grid-template-columns: 1.2fr 1fr; gap: 12px; }
    @media (max-width: 860px) { .grid { grid-template-columns: 1fr; } }
    .card { background:var(--card); border:1px solid var(--line); border-radius: 12px; padding: 14px; }
    .card + .card { margin-top: 12px; }
    .card h2 { margin:0 0 10px; font-size: 1rem; }
    .status { display:grid; grid-template-columns: repeat(2, minmax(0,1fr)); gap: 8px; }
    .pill { padding:8px 10px; border:1px solid var(--line); border-radius: 10px; font-size:.9rem; }
    .k { color:var(--muted); display:block; font-size:.78rem; margin-bottom:2px; }
    .ok { color: var(--ok); font-weight: 600; }
    .bad { color: var(--bad); font-weight: 600; }
    .warn { color: var(--warn); font-weight: 600; }
    label { display:block; font-size:.85rem; color:var(--muted); margin:8px 0 4px; }
    input, select { width:100%; box-sizing:border-box; padding:10px; border-radius:8px; border:1px solid var(--line); background:transparent; color:inherit; }
    input[type="range"] { padding:0; }
    button { padding:10px 12px; border-radius:8px; border:1px solid var(--line); background:#2b66f6; color:white; cursor:pointer; font-weight:600; }
    button.secondary { background:transparent; color:inherit; }
    button:disabled { opacity:.6; cursor:not-allowed; }
    .row { display:flex; gap:8px; align-items:center; flex-wrap:wrap; margin-top:10px; }
    #captureBox { position:relative; margin-top:8px; min-height: 140px; border:2px dashed #5a6aa3; border-radius: 12px; padding:14px; outline:none; background: rgba(127,127,127,.04); }
    #captureBox.active { border-color: var(--ok); background: rgba(47,191,113,.08); }
    #captureBox.inactive { border-color: var(--warn); }
    /* Transparent text sink: focusing a real editable element is what raises
       the soft keyboard on Android. Text/selection stay invisible. */
    #kbSink { position:absolute; inset:0; width:100%; height:100%; box-sizing:border-box; margin:0; padding:14px; border:0; outline:none; resize:none; background:transparent; color:transparent; caret-color:transparent; font-size:16px; line-height:1.4; z-index:1; }
    #captureBox > .capContent { position:relative; z-index:2; pointer-events:none; }
    .mousepad { margin-top:10px; height: 170px; border:2px dashed #5a6aa3; border-radius: 12px; display:flex; align-items:center; justify-content:center; text-align:center; padding:8px; background: rgba(127,127,127,.04); touch-action:none; user-select:none; cursor:crosshair; }
    .mousepad.dragging, .mousepad.locked { border-color: var(--ok); background: rgba(47,191,113,.08); }
    .mousepad.locked { cursor:none; }
    .mousebtn.held { background: var(--ok); border-color: var(--ok); color:#fff; }
    .mono { font-family: ui-monospace, SFMono-Regular, Consolas, monospace; font-size: .85rem; }
    #log { margin-top:10px; max-height: 180px; overflow:auto; border:1px solid var(--line); border-radius:8px; padding:8px; background: rgba(0,0,0,.08); }
    .small { font-size: .8rem; color: var(--muted); }
    .msg { margin-top:8px; min-height: 1.2em; font-size:.9rem; }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>ESP32-S3 Keyboard Bridge</h1>
    <div class="sub">Send input from this page to the target device over <b>USB</b>, <b>Bluetooth</b>, or both. For USB, connect the ESP32 to the target's <b>native USB-OTG</b> port. Open this page on the same Wi-Fi, then use the keyboard capture box and/or the mouse pad.</div>

    <div class="grid">
      <div class="card">
        <h2>Live Keyboard Capture</h2>
        <div class="status">
          <div class="pill"><span class="k">Wi-Fi Mode</span><span id="mode">-</span></div>
          <div class="pill"><span class="k">Wi-Fi / IP</span><span id="wifi">-</span></div>
          <div class="pill"><span class="k">Controller</span><span id="ws">-</span></div>
          <div class="pill"><span class="k">USB HID</span><span id="hid">-</span></div>
          <div class="pill"><span class="k">Bluetooth</span><span id="ble">-</span></div>
          <div class="pill"><span class="k">Mouse</span><span id="mouse">-</span></div>
          <div class="pill"><span class="k">Media Key</span><span id="media">-</span></div>
        </div>

        <p class="small" style="margin:10px 0 6px;">Click the box below to capture keys. On Android this opens the on-screen keyboard. Only while focused/active will keystrokes be sent. <span class="mono">Esc</span> is also captured.</p>
        <div id="captureBox" class="inactive">
          <textarea id="kbSink" rows="1" inputmode="text" autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" enterkeyhint="enter" aria-label="Keyboard capture"></textarea>
          <div class="capContent">
            <b id="captureLabel">Click here to capture keyboard</b>
            <div class="small" id="captureHint">Focus this box, then type. Use the button below to release all keys if needed.</div>
            <div class="small" style="margin-top:8px;">Last event: <span class="mono" id="lastEvent">none</span></div>
          </div>
        </div>
        <div class="row">
          <button id="releaseBtn" class="secondary" type="button">Release All Inputs</button>
          <button id="reconnectBtn" class="secondary" type="button">Reconnect</button>
          <span class="small" id="pressed">Pressed: none</span>
        </div>
        <div class="row">
          <span class="small">Media keys:</span>
          <button class="secondary mediaKey" data-media="AudioVolumeDown" type="button">Vol -</button>
          <button class="secondary mediaKey" data-media="AudioVolumeUp" type="button">Vol +</button>
          <button class="secondary mediaKey" data-media="AudioVolumeMute" type="button">Mute</button>
          <button class="secondary mediaKey" data-media="MediaPlayPause" type="button">Play/Pause</button>
          <button class="secondary mediaKey" data-media="MediaTrackPrevious" type="button">Prev</button>
          <button class="secondary mediaKey" data-media="MediaTrackNext" type="button">Next</button>
        </div>
        <div id="log" class="mono small"></div>
      </div>

      <div class="card">
        <h2>Wi-Fi Setup</h2>
        <div class="small">Save a Wi-Fi network for station mode. The device may restart AP/STA networking after saving.</div>
        <label for="ssid">SSID</label>
        <input id="ssid" maxlength="32" placeholder="Wi-Fi name" />
        <label for="pass">Password</label>
        <input id="pass" maxlength="63" placeholder="Wi-Fi password (leave blank for open)" />
        <div class="row">
          <button id="saveWifiBtn" type="button">Save Wi-Fi</button>
          <span class="small">AP setup: <span class="mono">esp32 keyboard</span> / <span class="mono">ankush007</span></span>
        </div>
        <div id="wifiMsg" class="msg"></div>

        <hr style="border:none;border-top:1px solid var(--line);margin:14px 0;" />
        <h2>Output Route</h2>
        <div class="small">Choose where key/mouse/media input is sent. Bluetooth pairs as <span class="mono">ESP32 KB Bridge</span> with no PIN (Just Works). Switching releases all pressed inputs first.</div>
        <div class="row">
          <select id="outputMode" style="flex:1; min-width:150px;">
            <option value="both">Both (USB + Bluetooth)</option>
            <option value="usb">USB only</option>
            <option value="ble">Bluetooth only</option>
          </select>
          <button id="saveOutputBtn" class="secondary" type="button">Apply</button>
        </div>
        <div id="outputMsg" class="msg"></div>

        <hr style="border:none;border-top:1px solid var(--line);margin:14px 0;" />
        <h2>Control PIN</h2>
        <div class="small">Required for control actions (keys, mouse, Wi-Fi config). Default: <span class="mono">1234</span>. Stored only in this browser.</div>
        <div class="row">
          <input id="pin" maxlength="32" placeholder="Control PIN" style="flex:1; min-width:120px;" />
          <button id="savePinBtn" class="secondary" type="button">Save PIN</button>
        </div>
        <div id="pinMsg" class="msg"></div>

        <hr style="border:none;border-top:1px solid var(--line);margin:14px 0;" />
        <h2>Reset</h2>
        <div class="small">Use <b>Reset Session</b> to release all inputs and drop the controller claim. Use <b>Factory Reset</b> to also erase saved Wi-Fi and reboot into AP mode.</div>
        <div class="row">
          <button id="resetSessionBtn" class="secondary" type="button">Reset Session</button>
          <button id="factoryResetBtn" class="secondary" type="button">Factory Reset</button>
        </div>
        <div id="resetMsg" class="msg"></div>

        <hr style="border:none;border-top:1px solid var(--line);margin:14px 0;" />
        <h2>Notes</h2>
        <div class="small">
          - Single active controller client only.<br/>
          - Control actions require the PIN above (API header <span class="mono">X-Control-Pin</span>).<br/>
          - If keys/buttons get stuck, click <span class="mono">Release All Inputs</span>.<br/>
          - Media keys also work from a real keyboard when the capture box is focused.<br/>
          - Some OS/browser shortcuts may be intercepted before the page sees them.
        </div>
        <div class="small" id="deviceInfo" style="margin-top:8px;">-</div>
      </div>
    </div>

    <div class="card">
      <h2>Mouse / Trackpad</h2>
      <div class="small">On desktop, click the pad to capture the mouse: move, click and scroll with your real mouse, then press <span class="mono">Esc</span> to release. On touch, drag to move, tap for a left click, and use the wheel buttons.</div>
      <div id="mousePad" class="mousepad">
        <span class="small" id="padHint">Click to capture mouse &bull; Esc to release &bull; tap for left click</span>
      </div>
      <div class="row">
        <button id="mouseLeft" class="secondary mousebtn" type="button">Left</button>
        <button id="mouseRight" class="secondary mousebtn" type="button">Right</button>
        <button id="mouseMiddle" class="secondary mousebtn" type="button">Middle</button>
        <button id="wheelUp" class="secondary" type="button">Scroll Up</button>
        <button id="wheelDown" class="secondary" type="button">Scroll Down</button>
        <span class="small" id="mouseStatus">Buttons: none</span>
      </div>
      <div class="row">
        <label for="mouseSpeed" class="small" style="margin:0;">Pointer speed</label>
        <input id="mouseSpeed" type="range" min="0.5" max="4" step="0.25" value="2" style="flex:1; max-width:240px;" />
        <span class="small" id="mouseSpeedVal">2x</span>
      </div>
    </div>
  </div>

<script>
(() => {
  const $ = (id) => document.getElementById(id);
  const modeEl = $('mode'), wifiEl = $('wifi'), wsEl = $('ws'), hidEl = $('hid');
  const bleEl = $('ble');
  const outputModeEl = $('outputMode'), outputMsg = $('outputMsg');
  const mouseEl = $('mouse'), mediaEl = $('media');
  const captureBox = $('captureBox'), captureLabel = $('captureLabel'), captureHint = $('captureHint');
  const kbSink = $('kbSink');
  const lastEventEl = $('lastEvent'), pressedEl = $('pressed'), logEl = $('log'), wifiMsg = $('wifiMsg');
  const mousePad = $('mousePad'), mouseStatusEl = $('mouseStatus'), pinMsg = $('pinMsg'), padHint = $('padHint');
  let ws = null;
  let wsConnected = false;
  let captureActive = false;
  let pressedLocal = new Set();
  let reconnectTimer = null;
  let manualClose = false;
  let busyRejected = false;
  let recentPhysicalKey = { code: '', at: 0 };

  const pinInput = $('pin');
  pinInput.value = localStorage.getItem('kb_pin') || '1234';
  function currentPin() { return pinInput.value.trim(); }

  function log(line) {
    const t = new Date().toLocaleTimeString();
    const div = document.createElement('div');
    div.textContent = `[${t}] ${line}`;
    logEl.prepend(div);
    while (logEl.childNodes.length > 80) logEl.removeChild(logEl.lastChild);
  }

  function setWsStatus(text, cls) {
    wsEl.textContent = text;
    wsEl.className = cls || '';
  }

  function renderPressed() {
    pressedEl.textContent = 'Pressed: ' + (pressedLocal.size ? Array.from(pressedLocal).join(', ') : 'none');
  }

  function setCaptureActive(active) {
    captureActive = active;
    captureBox.classList.toggle('active', active);
    captureBox.classList.toggle('inactive', !active);
    captureLabel.textContent = active ? 'Keyboard capture ACTIVE' : 'Click here to capture keyboard';
    captureHint.textContent = active
      ? 'Typing is being captured and sent to the ESP32. Click outside or switch tab to stop.'
      : 'Focus this box, then type. Use the button below to release all keys if needed.';
    if (wsConnected) send({ type: 'capture_state', active });
    if (!active && (pressedLocal.size || mouseButtonsDown.size)) {
      // Safety: release locally and remotely when leaving capture.
      sendReleaseAll('capture_inactive');
    }
  }

  const clientId = (localStorage.getItem("kb_client_id") || (() => {
    const id = (crypto.randomUUID ? crypto.randomUUID() : ("c_" + Math.random().toString(16).slice(2) + Date.now().toString(16)));
    localStorage.setItem("kb_client_id", id);
    return id;
  })());

  function pinError(e) {
    if (!e || (e.code !== 'pin_required' && e.code !== 'bad_pin')) return false;
    pinMsg.textContent = e.code === 'pin_required'
      ? 'PIN required. Enter the control PIN and click Save PIN.'
      : 'Incorrect control PIN. Update it and click Save PIN.';
    pinMsg.className = 'msg bad';
    wsConnected = false;
    setWsStatus('PIN required', 'bad');
    return true;
  }

  function handleSessionError(e) {
    if (pinError(e)) return;
    if (e.code === 'busy') {
      busyRejected = true;
      wsConnected = false;
      setWsStatus("busy (another controller connected)", "bad");
      log("Another controller is already active");
      return;
    }
    wsConnected = false;
    setWsStatus("disconnected", "bad");
    log("Request failed: " + (e.message || e));
    scheduleReconnect();
  }

  async function postJson(url, body) {
    const resp = await fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json", "X-Control-Pin": currentPin() },
      body: JSON.stringify(body)
    });
    const data = await resp.json().catch(() => ({}));
    if (!resp.ok || data.ok === false) {
      const err = new Error(data.error || ("HTTP " + resp.status));
      err.code = data.error || "";
      throw err;
    }
    return data;
  }

  async function connectWs() {
    clearTimeout(reconnectTimer);
    busyRejected = false;
    setWsStatus("connecting...", "warn");
    try {
      const data = await postJson("/api/ws/claim", { clientId });
      wsConnected = true;
      setWsStatus(data.role === "controller" ? "connected (controller)" : "connected", "ok");
      pinMsg.textContent = '';
      pinMsg.className = 'msg';
      log("Controller session claimed");
      await postJson("/api/capture_state", { clientId, active: captureActive }).catch(() => {});
    } catch (e) {
      wsConnected = false;
      if (pinError(e)) return;
      if (e.code === "busy") {
        busyRejected = true;
        setWsStatus("busy (another controller connected)", "bad");
        log("Another controller is already active");
        return;
      }
      setWsStatus("disconnected", "bad");
      log("Connect failed: " + (e.message || e));
      scheduleReconnect();
    }
  }

  function scheduleReconnect() {
    clearTimeout(reconnectTimer);
    reconnectTimer = setTimeout(connectWs, 1500);
  }

  async function send(obj) {
    if (!wsConnected) return false;
    try {
      if (obj.type === "ping") return true;
      if (obj.type === "hello") return true;
      if (obj.type === "capture_state") {
        await postJson("/api/capture_state", { clientId, active: !!obj.active });
        return true;
      }
      if (obj.type === "release_all") {
        await postJson("/api/ws/release_all", { clientId, reason: obj.reason || "manual" });
        return true;
      }
      if (obj.type === "key") {
        await postJson("/api/key", { clientId, event: obj.event, code: obj.code });
        return true;
      }
      return false;
    } catch (e) {
      handleSessionError(e);
      return false;
    }
  }

  function sendReleaseAll(reason) {
    if (pressedLocal.size) {
      pressedLocal.clear();
      renderPressed();
    }
    mousePad.classList.remove('dragging');
    mouseButtonsDown.clear();
    renderMouseButtons();
    send({ type: 'release_all', reason: reason || 'manual' });
    log(`release_all (${reason || 'manual'})`);
  }

  function isModifierCode(code) {
    return ['ShiftLeft','ShiftRight','ControlLeft','ControlRight','AltLeft','AltRight','MetaLeft','MetaRight'].includes(code);
  }

  function shouldCaptureEvent(e) {
    if (!captureActive) return false;
    if (!wsConnected) return false;
    const t = e.target;
    // The capture textarea is our own sink, not a form field to ignore.
    if (t === kbSink) return true;
    // Avoid capturing when typing into form fields
    if (t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.isContentEditable)) return false;
    return true;
  }

  function onKey(e, eventType) {
    if (!shouldCaptureEvent(e)) return;
    // Android soft keyboards report keyCode 229 (or an empty/unidentified
    // code) and commit the actual characters through input events. Let the
    // IME write into the textarea; beforeinput forwards it as text.
    if (e.keyCode === 229 || !e.code || e.code === 'Unidentified') return;
    // Prevent browser default to make capture box behave like a keyboard sink.
    e.preventDefault();
    e.stopPropagation();

    const code = e.code || '';
    if (!code) return;
    if (eventType === 'down') {
      if (pressedLocal.has(code) && e.repeat) {
        // still forward repeat if desired; for now forward repeats as downs
      }
      pressedLocal.add(code);
      renderPressed();
      recentPhysicalKey = { code, at: performance.now() };
    } else {
      pressedLocal.delete(code);
      renderPressed();
    }

    const msg = {
      type: 'key',
      event: eventType,
      code,
      key: e.key || '',
      repeat: !!e.repeat,
      shift: !!e.shiftKey,
      ctrl: !!e.ctrlKey,
      alt: !!e.altKey,
      meta: !!e.metaKey
    };
    send(msg);
    lastEventEl.textContent = `${eventType} ${code}${e.repeat ? ' (repeat)' : ''}`;
  }

  kbSink.addEventListener('focus', () => {
    setCaptureActive(true);
    // On phones, bring the box above the soft keyboard.
    if (window.matchMedia && window.matchMedia('(pointer: coarse)').matches) {
      try { kbSink.scrollIntoView({ block: 'center', behavior: 'smooth' }); } catch { kbSink.scrollIntoView(); }
    }
  });
  kbSink.addEventListener('blur', () => setCaptureActive(false));
  captureBox.addEventListener('click', () => { if (document.activeElement !== kbSink) kbSink.focus(); });

  // Capture on window so keys like Tab are caught when the box is focused.
  window.addEventListener('keydown', (e) => onKey(e, 'down'), { capture: true });
  window.addEventListener('keyup', (e) => onKey(e, 'up'), { capture: true });

  // ---------------- Soft-keyboard text path ----------------
  // Physical keyboards keep using /api/key with real KeyboardEvent.code.
  // IMEs (Android Gboard/SwiftKey) hand us characters instead, so we forward
  // them as text and let the device map them to US-layout HID reports.
  let composing = false;
  let pendingText = '';
  let textSending = false;

  function normalizeText(str) {
    return String(str || '').replace(/\r\n?/g, '\n');
  }

  function enqueueText(str) {
    const clean = normalizeText(str);
    if (!clean || !wsConnected) return;
    pendingText += clean;
    flushText();
  }

  function flushText() {
    if (textSending || !pendingText || !wsConnected) return;
    // Keep under InputController's 128-character request cap.
    const chunk = pendingText.slice(0, 120);
    pendingText = pendingText.slice(chunk.length);
    textSending = true;
    postJson('/api/text', { clientId, text: chunk })
      .catch((e) => {
        if (e && (e.code === 'not_found' || /^HTTP 404/.test(e.message || ''))) {
          captureHint.textContent = 'This firmware is too old for soft-keyboard input. Update to firmware v0.3.0 or newer.';
          log('Text input unavailable: update firmware');
          pendingText = '';
          return;
        }
        handleSessionError(e);
      })
      .finally(() => {
        textSending = false;
        if (pendingText) flushText();
      });
  }

  function sendKeyTap(code) {
    send({ type: 'key', event: 'down', code });
    setTimeout(() => send({ type: 'key', event: 'up', code }), 40);
  }

  kbSink.addEventListener('compositionstart', () => { composing = true; });
  kbSink.addEventListener('compositionend', (e) => {
    composing = false;
    enqueueText(e.data || kbSink.value || '');
    kbSink.value = '';
  });
  kbSink.addEventListener('beforeinput', (e) => {
    if (!captureActive || !wsConnected) return;
    if (composing) return;
    const type = e.inputType || '';
    if (type === 'insertText' || type === 'insertReplacementText') {
      if (e.data) enqueueText(e.data);
    } else if (type === 'insertLineBreak' || type === 'insertParagraph') {
      if (recentPhysicalKey.code === 'Enter' && performance.now() - recentPhysicalKey.at < 250) return;
      enqueueText('\n');
    } else if (type === 'deleteContentBackward' || type === 'deleteWordBackward' || type === 'deleteSoftLineBackward') {
      if (recentPhysicalKey.code === 'Backspace' && performance.now() - recentPhysicalKey.at < 250) return;
      enqueueText('\b');
    } else if (type === 'deleteContentForward' || type === 'deleteWordForward' || type === 'deleteSoftLineForward') {
      sendKeyTap('Delete');
    }
  });
  // Paste does not carry text in InputEvent.data; read the clipboard directly
  // and prevent the sink from growing.
  kbSink.addEventListener('paste', (e) => {
    if (!captureActive || !wsConnected) return;
    e.preventDefault();
    const text = (e.clipboardData && (e.clipboardData.getData('text/plain') || e.clipboardData.getData('text'))) || '';
    if (text) enqueueText(text);
  });
  kbSink.addEventListener('input', () => {
    // Keep the sink empty so repeated IME commits don't resend old text.
    if (!composing) kbSink.value = '';
  });

  document.addEventListener('visibilitychange', () => {
    if (document.hidden) sendReleaseAll('page_hidden');
  });
  window.addEventListener('pagehide', () => sendReleaseAll('pagehide'));
  window.addEventListener('blur', () => sendReleaseAll('window_blur'));

  // ---------------- Mouse / trackpad ----------------
  let pendingDx = 0, pendingDy = 0, pendingWheel = 0, mouseSending = false;
  let drag = null, tapInfo = null;
  let pointerLocked = false, pointerLockFailed = false;
  let rafPending = false;
  const mouseButtonsDown = new Set();
  // Maps MouseEvent.button -> /api/mouse/button names.
  const BUTTON_MAP = { 0: 'left', 1: 'middle', 2: 'right', 3: 'back', 4: 'forward' };
  let mouseSpeed = parseFloat(localStorage.getItem('kb_mouse_speed') || '2');
  if (!isFinite(mouseSpeed) || mouseSpeed <= 0) mouseSpeed = 2;

  function renderMouseButtons() {
    mouseStatusEl.textContent = 'Buttons: ' + (mouseButtonsDown.size ? Array.from(mouseButtonsDown).join(', ') : 'none');
  }

  function mouseButton(button, action) {
    if (!wsConnected) return Promise.resolve(false);
    if (action === 'down') { mouseButtonsDown.add(button); renderMouseButtons(); }
    if (action === 'up') { mouseButtonsDown.delete(button); renderMouseButtons(); }
    return postJson('/api/mouse/button', { clientId, button, action })
      .then(() => true)
      .catch((e) => { handleSessionError(e); return false; });
  }

  function mouseClick(button) {
    mouseButton(button, 'down');
    setTimeout(() => mouseButton(button, 'up'), 40);
  }

  // Coalesce all movement that arrives between frames into a single request,
  // then flush again as soon as the previous request completes. This keeps
  // latency low without flooding the single-connection ESP32 server.
  function scheduleMouse() {
    if (rafPending) return;
    rafPending = true;
    requestAnimationFrame(flushMouse);
  }

  function flushMouse() {
    rafPending = false;
    if (mouseSending) return; // completion handler re-schedules if needed
    if (!wsConnected) { pendingDx = pendingDy = pendingWheel = 0; return; }
    const dx = Math.round(pendingDx), dy = Math.round(pendingDy), wheel = Math.round(pendingWheel);
    if (!dx && !dy && !wheel) return;
    pendingDx -= dx;
    pendingDy -= dy;
    pendingWheel -= wheel;
    mouseSending = true;
    postJson('/api/mouse/move', { clientId, dx, dy, wheel })
      .catch(handleSessionError)
      .finally(() => {
        mouseSending = false;
        if (pendingDx || pendingDy || pendingWheel) scheduleMouse();
      });
  }

  function resetPendingMouse() { pendingDx = pendingDy = pendingWheel = 0; }

  function releaseDrag() {
    drag = null;
    mousePad.classList.remove('dragging');
  }

  function padIdleHint() {
    padHint.textContent = pointerLockFailed
      ? 'Pointer lock blocked - hold and drag to move (tap = left click)'
      : 'Click to capture mouse \u2022 Esc to release \u2022 tap for left click';
  }

  function exitPointerLock() {
    try { if (document.pointerLockElement) document.exitPointerLock(); } catch {}
  }

  function onPointerLockLost() {
    pointerLocked = false;
    mousePad.classList.remove('locked');
    padIdleHint();
    resetPendingMouse();
    releaseDrag();
    tapInfo = null;
    // Release any remote buttons that were held via the physical mouse.
    const held = Array.from(mouseButtonsDown);
    mouseButtonsDown.clear();
    renderMouseButtons();
    held.forEach((b) => mouseButton(b, 'up'));
  }

  function onPointerLockChange() {
    const gained = document.pointerLockElement === mousePad;
    if (gained) {
      pointerLocked = true;
      resetPendingMouse();
      releaseDrag();
      tapInfo = null;
      mousePad.classList.add('locked');
      padHint.innerHTML = 'Mouse captured \u2022 move / click / scroll with your mouse \u2022 <b>Esc</b> to release';
      log('Mouse captured (Esc to release)');
    } else if (pointerLocked) {
      onPointerLockLost();
      log('Mouse released');
    }
  }

  function requestCapture() {
    if (typeof mousePad.requestPointerLock !== 'function') {
      pointerLockFailed = true;
      return false;
    }
    try {
      const req = mousePad.requestPointerLock({ unadjustedMovement: true });
      // Chrome returns a Promise; older engines fire pointerlockerror instead.
      if (req && typeof req.catch === 'function') {
        req.catch(() => {
          // Some platforms reject unadjustedMovement; retry with defaults.
          try {
            const retry = mousePad.requestPointerLock();
            if (retry && typeof retry.catch === 'function') {
              retry.catch(() => {
                pointerLockFailed = true;
                padIdleHint();
                log('Pointer lock blocked; using hold-and-drag');
              });
            }
          } catch {
            pointerLockFailed = true;
          }
        });
      }
      return true;
    } catch {
      pointerLockFailed = true;
      return false;
    }
  }

  document.addEventListener('pointerlockchange', onPointerLockChange);
  document.addEventListener('pointerlockerror', () => {
    pointerLockFailed = true;
    pointerLocked = false;
    mousePad.classList.remove('locked');
    padIdleHint();
    log('Pointer lock unavailable; using hold-and-drag');
  });

  mousePad.addEventListener('pointerdown', (e) => {
    if (!wsConnected) { log('Controller not connected'); return; }
    // While locked, mouse buttons are handled by the document listeners so
    // that the pad hint stays inert.
    if (pointerLocked) return;
    if (e.pointerType === 'mouse') {
      if (e.button !== 0) return;
      e.preventDefault();
      // First click acquires the lock; it is not forwarded as a remote click.
      if (!pointerLockFailed && document.pointerLockElement !== mousePad && requestCapture()) return;
    } else {
      e.preventDefault();
    }
    try { mousePad.setPointerCapture(e.pointerId); } catch {}
    drag = { x: e.clientX, y: e.clientY, moved: 0 };
    tapInfo = { t: performance.now() };
    mousePad.classList.add('dragging');
  });

  // Desktop: pointer-locked relative movement (cursor never reaches an edge).
  document.addEventListener('mousemove', (e) => {
    if (!pointerLocked) return;
    if (!e.movementX && !e.movementY) return;
    pendingDx += e.movementX * mouseSpeed;
    pendingDy += e.movementY * mouseSpeed;
    scheduleMouse();
  });

  // Desktop: the physical mouse buttons drive the remote buttons while locked.
  document.addEventListener('mousedown', (e) => {
    if (!pointerLocked) return;
    const b = BUTTON_MAP[e.button];
    if (!b) return;
    e.preventDefault();
    if (mouseButtonsDown.has(b)) return;
    mouseButton(b, 'down');
  });
  document.addEventListener('mouseup', (e) => {
    if (!pointerLocked) return;
    const b = BUTTON_MAP[e.button];
    if (!b) return;
    e.preventDefault();
    if (!mouseButtonsDown.has(b)) return;
    mouseButton(b, 'up');
  });

  // Touch / unlocked desktop fallback: drag inside the pad.
  mousePad.addEventListener('pointermove', (e) => {
    if (!drag) return;
    const mx = e.clientX - drag.x;
    const my = e.clientY - drag.y;
    pendingDx += mx * mouseSpeed;
    pendingDy += my * mouseSpeed;
    drag.moved += Math.abs(mx) + Math.abs(my);
    drag.x = e.clientX;
    drag.y = e.clientY;
    scheduleMouse();
  });

  function endDrag() {
    if (!drag) return;
    const wasTap = tapInfo && (performance.now() - tapInfo.t) < 350 && drag.moved < 8;
    releaseDrag();
    tapInfo = null;
    if (wasTap) mouseClick('left');
  }
  mousePad.addEventListener('pointerup', endDrag);
  mousePad.addEventListener('pointercancel', () => { releaseDrag(); tapInfo = null; });
  mousePad.addEventListener('contextmenu', (e) => e.preventDefault());

  document.addEventListener('contextmenu', (e) => { if (pointerLocked) e.preventDefault(); });
  document.addEventListener('wheel', (e) => {
    if (!pointerLocked) return;
    e.preventDefault();
    pendingWheel += e.deltaY > 0 ? 1 : -1;
    scheduleMouse();
  }, { passive: false });

  mousePad.addEventListener('wheel', (e) => {
    if (pointerLocked || !wsConnected) return;
    e.preventDefault();
    pendingWheel += e.deltaY > 0 ? 1 : -1;
    scheduleMouse();
  }, { passive: false });

  function bindHoldButton(el, button) {
    const down = (e) => { e.preventDefault(); el.classList.add('held'); try { el.setPointerCapture(e.pointerId); } catch {} mouseButton(button, 'down'); };
    const up = (e) => { if (e) { e.preventDefault(); } el.classList.remove('held'); mouseButton(button, 'up'); };
    el.addEventListener('pointerdown', down);
    el.addEventListener('pointerup', up);
    el.addEventListener('pointercancel', up);
  }
  bindHoldButton($('mouseLeft'), 'left');
  bindHoldButton($('mouseRight'), 'right');
  bindHoldButton($('mouseMiddle'), 'middle');

  $('wheelUp').addEventListener('click', () => { pendingWheel += 3; scheduleMouse(); });
  $('wheelDown').addEventListener('click', () => { pendingWheel -= 3; scheduleMouse(); });

  const speedEl = $('mouseSpeed'), speedVal = $('mouseSpeedVal');  speedEl.value = String(mouseSpeed);
  speedVal.textContent = mouseSpeed + 'x';
  speedEl.addEventListener('input', () => {
    mouseSpeed = parseFloat(speedEl.value) || 2;
    localStorage.setItem('kb_mouse_speed', String(mouseSpeed));
    speedVal.textContent = mouseSpeed + 'x';
  });

  // ---------------- Media keys ----------------
  document.querySelectorAll('.mediaKey').forEach((btn) => {
    btn.addEventListener('click', () => {
      const code = btn.dataset.media;
      send({ type: 'key', event: 'down', code });
      setTimeout(() => send({ type: 'key', event: 'up', code }), 60);
      lastEventEl.textContent = `media ${code}`;
    });
  });

  // ---------------- Buttons / PIN ----------------
  $('releaseBtn').addEventListener('click', () => sendReleaseAll('button'));
  $('reconnectBtn').addEventListener('click', () => { log('Manual reconnect'); busyRejected = false; connectWs(); });

  $('savePinBtn').addEventListener('click', () => {
    localStorage.setItem('kb_pin', currentPin());
    pinMsg.textContent = 'PIN saved in this browser.';
    pinMsg.className = 'msg ok';
    log('Control PIN saved');
    connectWs();
  });

  $('saveOutputBtn').addEventListener('click', async () => {
    const mode = outputModeEl.value;
    const label = mode === 'both' ? 'USB + Bluetooth' : (mode === 'usb' ? 'USB only' : 'Bluetooth only');
    outputMsg.textContent = 'Applying...';
    outputMsg.className = 'msg warn';
    try {
      await postJson('/api/output', { mode });
      outputMsg.textContent = `Output route: ${label}. All inputs were released.`;
      outputMsg.className = 'msg ok';
      clearLocalInputState();
      log(`Output route -> ${mode}`);
    } catch (e) {
      if (pinError(e)) {
        outputMsg.textContent = 'PIN required or incorrect. Update the PIN and try again.';
        outputMsg.className = 'msg bad';
        return;
      }
      outputMsg.textContent = 'Apply failed: ' + (e.message || e);
      outputMsg.className = 'msg bad';
    }
  });

  // ---------------- Reset ----------------
  function clearLocalInputState() {
    captureActive = false;
    captureBox.classList.remove('active');
    captureBox.classList.add('inactive');
    captureLabel.textContent = 'Click here to capture keyboard';
    captureHint.textContent = 'Focus this box, then type. Use the button below to release all keys if needed.';
    pressedLocal.clear();
    renderPressed();
    mouseButtonsDown.clear();
    renderMouseButtons();
    pendingDx = pendingDy = pendingWheel = 0;
    drag = null;
    tapInfo = null;
    pendingText = '';
    if (document.pointerLockElement) exitPointerLock();
    pointerLocked = false;
    mousePad.classList.remove('dragging', 'locked');
    padIdleHint();
  }

  async function resetDevice(wipeWifi) {
    const resetMsg = $('resetMsg');
    if (wipeWifi && !confirm('Erase saved Wi-Fi credentials and reboot the device into AP mode?')) return;
    resetMsg.textContent = (wipeWifi ? 'Factory reset' : 'Session reset') + ' in progress...';
    resetMsg.className = 'msg warn';
    try {
      await postJson('/api/reset', { clientId, wipeWifi: !!wipeWifi });
      clearLocalInputState();
      wsConnected = false;
      if (wipeWifi) {
        localStorage.removeItem('kb_pin');
        localStorage.removeItem('kb_client_id');
        localStorage.removeItem('kb_mouse_speed');
        setWsStatus('reset - join AP "esp32 keyboard"', 'warn');
        resetMsg.textContent = 'Device reset. Reconnect to Wi-Fi "esp32 keyboard" (password ankush007), reload this page, then set the control PIN.';
        resetMsg.className = 'msg ok';
        log('Factory reset requested; device rebooting into AP mode');
      } else {
        setWsStatus('session reset', 'warn');
        resetMsg.textContent = 'Session reset. Rejoining...';
        resetMsg.className = 'msg ok';
        log('Session reset requested');
        await connectWs();
      }
    } catch (e) {
      if (pinError(e)) {
        resetMsg.textContent = 'Reset failed: control PIN is required or incorrect.';
        resetMsg.className = 'msg bad';
        return;
      }
      resetMsg.textContent = 'Reset failed: ' + (e.message || e);
      resetMsg.className = 'msg bad';
    }
  }

  $('resetSessionBtn').addEventListener('click', () => resetDevice(false));
  $('factoryResetBtn').addEventListener('click', () => resetDevice(true));

  $('saveWifiBtn').addEventListener('click', async () => {
    const ssid = $('ssid').value.trim();
    const pass = $('pass').value;
    wifiMsg.textContent = 'Saving...';
    wifiMsg.className = 'msg warn';
    try {
      const resp = await fetch('/api/wifi', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json', 'X-Control-Pin': currentPin() },
        body: JSON.stringify({ ssid, password: pass })
      });
      const data = await resp.json().catch(() => ({}));
      if (!resp.ok || !data.ok) {
        if (data.error === 'pin_required' || data.error === 'bad_pin') pinError({ code: data.error });
        throw new Error(data.error || ('HTTP ' + resp.status));
      }
      wifiMsg.textContent = 'Saved. Device will try connecting to the Wi-Fi network. If it switches networks, reconnect to that Wi-Fi and reload this page.';
      wifiMsg.className = 'msg ok';
      log(`Wi-Fi credentials saved for SSID "${ssid}"`);
    } catch (err) {
      wifiMsg.textContent = 'Save failed: ' + (err.message || err);
      wifiMsg.className = 'msg bad';
    }
  });

  // Initial status fetch (works even before controller claim)
  async function pollStatus() {
    // Mouse input has priority: don't queue status requests in front of deltas.
    if (pointerLocked || mouseSending) return;
    try {
      const r = await fetch('/api/status', { cache: 'no-store' });
      if (r.ok) {
        const msg = await r.json();
        modeEl.textContent = msg.mode || '-';
        const ssid = msg.wifi?.ssid ? ` (${msg.wifi.ssid})` : '';
        const ip = msg.wifi?.ip ? ` ${msg.wifi.ip}` : '';
        wifiEl.textContent = `${msg.wifi?.connected ? 'connected' : 'not connected'}${ssid}${ip}`;
        wifiEl.className = msg.wifi?.connected ? 'ok' : 'warn';
        hidEl.textContent = msg.hid?.ready ? 'ready' : 'not ready';
        hidEl.className = msg.hid?.ready ? 'ok' : 'bad';
        const ble = msg.ble || {};
        bleEl.textContent = !ble.ready ? 'not ready'
          : (ble.connected ? 'connected' : (ble.advertising ? 'advertising' : 'idle'));
        bleEl.className = ble.connected ? 'ok' : (ble.ready ? 'warn' : 'bad');
        if (document.activeElement !== outputModeEl && msg.output?.mode) {
          outputModeEl.value = msg.output.mode;
        }
        const m = msg.mouse || {};
        mouseEl.textContent = (m.ready ? 'ready' : 'not ready') + (m.buttons ? ` (${m.buttons})` : '');
        mouseEl.className = m.ready ? 'ok' : 'bad';
        if (m.buttons) mouseStatusEl.textContent = 'Buttons: ' + m.buttons;
        mediaEl.textContent = (msg.media && msg.media.pressed) ? msg.media.pressed : 'idle';
        mediaEl.className = (msg.media && msg.media.pressed) ? 'ok' : '';
        const d = msg.device || {};
        if (d.chip) {
          const mins = Math.floor((d.uptimeMs || 0) / 60000);
          $('deviceInfo').textContent =
            `v${d.version || '?'} | ${d.chip} | up ${mins}m | heap ${Math.round((d.freeHeap || 0) / 1024)} KB | OTA ${msg.ota && msg.ota.ready ? 'ready' : 'off'} | BLE ${ble.ready ? (ble.connected ? 'connected' : (ble.advertising ? 'advertising' : 'idle')) : 'off'}`;
        }
        if ($('ssid').value.trim() === '' && msg.wifi?.savedSsid) $('ssid').value = msg.wifi.savedSsid;
      }
    } catch {}
  }

  renderMouseButtons();
  pollStatus();
  setInterval(pollStatus, 2500);
  connectWs();
  // Refresh the controller presence timestamp on the ESP32. This keeps the
  // 15s heartbeat timeout from expiring during idle periods and prevents
  // another browser from stealing the session while this tab is still open.
  setInterval(() => {
    if (!wsConnected) return;
    postJson('/api/ws/claim', { clientId }).catch(() => {});
  }, 5000);
})();
</script>
</body>
</html>
)HTML";
