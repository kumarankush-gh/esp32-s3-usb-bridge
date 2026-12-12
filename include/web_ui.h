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
    input { width:100%; box-sizing:border-box; padding:10px; border-radius:8px; border:1px solid var(--line); background:transparent; color:inherit; }
    input[type="range"] { padding:0; }
    button { padding:10px 12px; border-radius:8px; border:1px solid var(--line); background:#2b66f6; color:white; cursor:pointer; font-weight:600; }
    button.secondary { background:transparent; color:inherit; }
    button:disabled { opacity:.6; cursor:not-allowed; }
    .row { display:flex; gap:8px; align-items:center; flex-wrap:wrap; margin-top:10px; }
    #captureBox { margin-top:8px; min-height: 140px; border:2px dashed #5a6aa3; border-radius: 12px; padding:14px; outline:none; background: rgba(127,127,127,.04); }
    #captureBox.active { border-color: var(--ok); background: rgba(47,191,113,.08); }
    #captureBox.inactive { border-color: var(--warn); }
    .mousepad { margin-top:10px; height: 170px; border:2px dashed #5a6aa3; border-radius: 12px; display:flex; align-items:center; justify-content:center; background: rgba(127,127,127,.04); touch-action:none; user-select:none; cursor:crosshair; }
    .mousepad.dragging { border-color: var(--ok); background: rgba(47,191,113,.08); }
    .mousebtn.held { background: var(--ok); border-color: var(--ok); color:#fff; }
    .mono { font-family: ui-monospace, SFMono-Regular, Consolas, monospace; font-size: .85rem; }
    #log { margin-top:10px; max-height: 180px; overflow:auto; border:1px solid var(--line); border-radius:8px; padding:8px; background: rgba(0,0,0,.08); }
    .small { font-size: .8rem; color: var(--muted); }
    .msg { margin-top:8px; min-height: 1.2em; font-size:.9rem; }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>ESP32-S3 USB Keyboard Bridge</h1>
    <div class="sub">Connect this ESP32 to the target device's <b>native USB-OTG</b> port. Open this page on the same Wi-Fi, then use the keyboard capture box and/or the mouse pad.</div>

    <div class="grid">
      <div class="card">
        <h2>Live Keyboard Capture</h2>
        <div class="status">
          <div class="pill"><span class="k">Wi-Fi Mode</span><span id="mode">-</span></div>
          <div class="pill"><span class="k">Wi-Fi / IP</span><span id="wifi">-</span></div>
          <div class="pill"><span class="k">Controller</span><span id="ws">-</span></div>
          <div class="pill"><span class="k">USB HID</span><span id="hid">-</span></div>
          <div class="pill"><span class="k">Mouse</span><span id="mouse">-</span></div>
          <div class="pill"><span class="k">Media Key</span><span id="media">-</span></div>
        </div>

        <p class="small" style="margin:10px 0 6px;">Click the box below to capture keys. Only while focused/active will keystrokes be sent. Press <span class="mono">Esc</span> is also captured.</p>
        <div id="captureBox" class="inactive" tabindex="0">
          <b id="captureLabel">Click here to capture keyboard</b>
          <div class="small" id="captureHint">Focus this box, then type. Use the button below to release all keys if needed.</div>
          <div class="small" style="margin-top:8px;">Last event: <span class="mono" id="lastEvent">none</span></div>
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
      <div class="small">Drag inside the pad to move the pointer. A quick tap sends a left click. Hold the Left/Right/Middle buttons for drag actions, or scroll with the wheel actions.</div>
      <div id="mousePad" class="mousepad">
        <span class="small">Drag here to move &bull; tap for left click</span>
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
        <input id="mouseSpeed" type="range" min="0.5" max="3" step="0.25" value="1.5" style="flex:1; max-width:240px;" />
        <span class="small" id="mouseSpeedVal">1.5x</span>
      </div>
    </div>
  </div>

<script>
(() => {
  const $ = (id) => document.getElementById(id);
  const modeEl = $('mode'), wifiEl = $('wifi'), wsEl = $('ws'), hidEl = $('hid');
  const mouseEl = $('mouse'), mediaEl = $('media');
  const captureBox = $('captureBox'), captureLabel = $('captureLabel'), captureHint = $('captureHint');
  const lastEventEl = $('lastEvent'), pressedEl = $('pressed'), logEl = $('log'), wifiMsg = $('wifiMsg');
  const mousePad = $('mousePad'), mouseStatusEl = $('mouseStatus'), pinMsg = $('pinMsg');
  let ws = null;
  let wsConnected = false;
  let captureActive = false;
  let pressedLocal = new Set();
  let reconnectTimer = null;
  let manualClose = false;
  let busyRejected = false;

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
    // Avoid capturing when typing into form fields
    const t = e.target;
    if (t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.isContentEditable)) return false;
    // Allow page refresh shortcuts only when not in capture? we capture while active; user can unfocus first.
    return true;
  }

  function onKey(e, eventType) {
    if (!shouldCaptureEvent(e)) return;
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

  captureBox.addEventListener('focus', () => setCaptureActive(true));
  captureBox.addEventListener('click', () => captureBox.focus());
  captureBox.addEventListener('blur', () => setCaptureActive(false));

  // Capture on window so keys like Tab are caught when the box is focused.
  window.addEventListener('keydown', (e) => onKey(e, 'down'), { capture: true });
  window.addEventListener('keyup', (e) => onKey(e, 'up'), { capture: true });

  document.addEventListener('visibilitychange', () => {
    if (document.hidden) sendReleaseAll('page_hidden');
  });
  window.addEventListener('pagehide', () => sendReleaseAll('pagehide'));
  window.addEventListener('blur', () => sendReleaseAll('window_blur'));

  // ---------------- Mouse / trackpad ----------------
  let pendingDx = 0, pendingDy = 0, pendingWheel = 0, mouseSending = false;
  let drag = null, tapInfo = null;
  const mouseButtonsDown = new Set();
  const MOUSE_SEND_MS = 40;
  let mouseSpeed = parseFloat(localStorage.getItem('kb_mouse_speed') || '1.5');
  if (!isFinite(mouseSpeed) || mouseSpeed <= 0) mouseSpeed = 1.5;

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

  function flushMouse() {
    if (mouseSending) return;
    if (!wsConnected) { pendingDx = pendingDy = pendingWheel = 0; return; }
    const dx = Math.round(pendingDx), dy = Math.round(pendingDy), wheel = Math.round(pendingWheel);
    if (!dx && !dy && !wheel) return;
    pendingDx -= dx;
    pendingDy -= dy;
    pendingWheel -= wheel;
    mouseSending = true;
    postJson('/api/mouse/move', { clientId, dx, dy, wheel })
      .catch(handleSessionError)
      .finally(() => { mouseSending = false; });
  }
  setInterval(flushMouse, MOUSE_SEND_MS);

  function releaseDrag() {
    drag = null;
    mousePad.classList.remove('dragging');
  }

  mousePad.addEventListener('pointerdown', (e) => {
    if (!wsConnected) { log('Controller not connected'); return; }
    if (e.pointerType === 'mouse' && e.button !== 0) return;
    e.preventDefault();
    try { mousePad.setPointerCapture(e.pointerId); } catch {}
    drag = { x: e.clientX, y: e.clientY, moved: 0 };
    tapInfo = { t: performance.now() };
    mousePad.classList.add('dragging');
  });

  mousePad.addEventListener('pointermove', (e) => {
    if (!drag) return;
    const mx = e.clientX - drag.x;
    const my = e.clientY - drag.y;
    pendingDx += mx * mouseSpeed;
    pendingDy += my * mouseSpeed;
    drag.moved += Math.abs(mx) + Math.abs(my);
    drag.x = e.clientX;
    drag.y = e.clientY;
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
  mousePad.addEventListener('wheel', (e) => {
    if (!wsConnected) return;
    e.preventDefault();
    pendingWheel += e.deltaY > 0 ? 1 : -1;
    flushMouse();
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

  $('wheelUp').addEventListener('click', () => { pendingWheel += 3; flushMouse(); });
  $('wheelDown').addEventListener('click', () => { pendingWheel -= 3; flushMouse(); });

  const speedEl = $('mouseSpeed'), speedVal = $('mouseSpeedVal');  speedEl.value = String(mouseSpeed);
  speedVal.textContent = mouseSpeed + 'x';
  speedEl.addEventListener('input', () => {
    mouseSpeed = parseFloat(speedEl.value) || 1;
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
    mousePad.classList.remove('dragging');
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
            `v${d.version || '?'} | ${d.chip} | up ${mins}m | heap ${Math.round((d.freeHeap || 0) / 1024)} KB | OTA ${msg.ota && msg.ota.ready ? 'ready' : 'off'}`;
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
