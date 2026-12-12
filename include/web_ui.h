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
    .wrap { max-width: 1040px; margin: 0 auto; padding: 16px; }
    h1 { margin: 0 0 8px; font-size: 1.4rem; }
    .sub { color: var(--muted); margin-bottom: 16px; font-size: .95rem; }
    .grid { display:grid; grid-template-columns: 1.35fr 1fr; gap: 12px; align-items:start; }
    @media (max-width: 900px) { .grid { grid-template-columns: 1fr; } }
    .card { background:var(--card); border:1px solid var(--line); border-radius: 12px; padding: 14px; }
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

    /* Unified control surface: one element is the keyboard sink, the pointer
       lock target and the trackpad. */
    .surface { position:relative; margin-top:10px; min-height:280px; border:2px dashed #5a6aa3; border-radius:14px; background:rgba(127,127,127,.04); touch-action:none; user-select:none; overflow:hidden; }
    .surface.armed { border-color: var(--ok); background: rgba(47,191,113,.08); }
    .surface.locked { cursor:none; }
    .surface.dragging { border-style:solid; }
    #sink { position:absolute; inset:0; width:100%; height:100%; margin:0; padding:0; border:0; outline:none; resize:none; background:transparent; color:transparent; caret-color:transparent; font-size:16px; z-index:1; }
    #sink::selection { background:transparent; }
    .surface-ui { position:absolute; inset:0; z-index:2; display:flex; flex-direction:column; justify-content:space-between; padding:14px; pointer-events:none; }
    .surface-ui button { pointer-events:auto; }
    .surface-head b { display:block; font-size:1.02rem; margin-bottom:4px; }
    .keychip { background:rgba(43,102,246,.12); color:inherit; border:1px solid var(--line); padding:9px 13px; border-radius:9px; font-weight:700; }
    .keychip:active { background:var(--ok); border-color:var(--ok); color:#fff; }

    .mousepad { margin-top:0; }
    .mousebtn.held { background: var(--ok); border-color: var(--ok); color:#fff; }
    .mono { font-family: ui-monospace, SFMono-Regular, Consolas, monospace; font-size: .85rem; }
    #log { margin-top:10px; max-height: 160px; overflow:auto; border:1px solid var(--line); border-radius:8px; padding:8px; background: rgba(0,0,0,.08); }
    .small { font-size: .8rem; color: var(--muted); }
    .msg { margin-top:8px; min-height: 1.2em; font-size:.9rem; }
    details { margin-top:10px; }
    summary { cursor:pointer; color:var(--muted); font-size:.85rem; }
    .banner { margin-top:8px; padding:8px 10px; border-radius:8px; border:1px solid var(--warn); color:var(--warn); font-size:.85rem; }
    hr { border:none; border-top:1px solid var(--line); margin:14px 0; }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>ESP32-S3 Keyboard Bridge</h1>
    <div class="sub">One surface drives the keyboard and mouse together over <b>USB</b>, <b>Bluetooth</b>, or both. Open this page on the same Wi-Fi, unlock it, then click the surface once to arm both inputs.</div>

    <div class="grid">
      <div class="card">
        <h2>Control Surface <span class="small" id="transportPill" style="float:right;">HTTP</span></h2>
        <div class="status">
          <div class="pill"><span class="k">Wi-Fi Mode</span><span id="mode">-</span></div>
          <div class="pill"><span class="k">Wi-Fi / IP</span><span id="wifi">-</span></div>
          <div class="pill"><span class="k">Controller</span><span id="ws">-</span></div>
          <div class="pill"><span class="k">USB HID</span><span id="hid">-</span></div>
          <div class="pill"><span class="k">Bluetooth</span><span id="ble">-</span></div>
          <div class="pill"><span class="k">Auth</span><span id="authState">locked</span></div>
          <div class="pill"><span class="k">Mouse</span><span id="mouse">-</span></div>
          <div class="pill"><span class="k">Media Key</span><span id="media">-</span></div>
        </div>

        <div id="surface" class="surface">
          <textarea id="sink" rows="1" inputmode="none" autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" aria-label="Unified keyboard and mouse control surface"></textarea>
          <div class="surface-ui">
            <div class="surface-head">
              <b id="surfaceTitle">Click to arm keyboard + mouse</b>
              <div class="small" id="surfaceHint">Keyboard and mouse are active together. On desktop, Esc releases the mouse while the keyboard stays captured. Click outside to end the session.</div>
              <div class="small" style="margin-top:6px;">Last: <span class="mono" id="lastEvent">none</span></div>
            </div>
            <div class="row" style="justify-content:space-between; align-items:flex-end; margin:0;">
              <div class="row" style="margin:0;">
                <button id="escKey" class="keychip" type="button" title="Send Escape to the target">Esc</button>
                <button id="kbBtn" class="keychip" type="button" title="Open the on-screen keyboard">&#9000; Type</button>
              </div>
              <span class="small mono" id="surfaceState">idle</span>
            </div>
          </div>
        </div>

        <div class="row">
          <button id="releaseBtn" class="secondary" type="button">Release All</button>
          <button id="reconnectBtn" class="secondary" type="button">Reconnect</button>
          <button id="lockBtn" class="secondary" type="button">Lock</button>
          <span class="small" id="pressed">Pressed: none</span>
        </div>

        <div class="row">
          <span class="small">Media keys:</span>
          <button class="secondary mediaKey keepFocus" data-media="AudioVolumeDown" type="button">Vol -</button>
          <button class="secondary mediaKey keepFocus" data-media="AudioVolumeUp" type="button">Vol +</button>
          <button class="secondary mediaKey keepFocus" data-media="AudioVolumeMute" type="button">Mute</button>
          <button class="secondary mediaKey keepFocus" data-media="MediaPlayPause" type="button">Play/Pause</button>
          <button class="secondary mediaKey keepFocus" data-media="MediaTrackPrevious" type="button">Prev</button>
          <button class="secondary mediaKey keepFocus" data-media="MediaTrackNext" type="button">Next</button>
        </div>

        <div class="row mousepad">
          <button id="mouseLeft" class="secondary mousebtn keepFocus" type="button">Left</button>
          <button id="mouseRight" class="secondary mousebtn keepFocus" type="button">Right</button>
          <button id="mouseMiddle" class="secondary mousebtn keepFocus" type="button">Middle</button>
          <button id="wheelUp" class="secondary keepFocus" type="button">Scroll Up</button>
          <button id="wheelDown" class="secondary keepFocus" type="button">Scroll Down</button>
          <span class="small" id="mouseStatus">Buttons: none</span>
        </div>
        <div class="row">
          <label for="mouseSpeed" class="small" style="margin:0;">Pointer speed</label>
          <input id="mouseSpeed" type="range" min="0.5" max="4" step="0.25" value="2" style="flex:1; max-width:240px;" />
          <span class="small" id="mouseSpeedVal">2x</span>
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

        <hr />
        <h2>Output Route</h2>
        <div class="small">Choose where key/mouse/media input is sent. Switching releases all pressed inputs first.</div>
        <div class="row">
          <select id="outputMode" style="flex:1; min-width:150px;">
            <option value="both">Both (USB + Bluetooth)</option>
            <option value="usb">USB only</option>
            <option value="ble">Bluetooth only</option>
          </select>
          <button id="saveOutputBtn" class="secondary" type="button">Apply</button>
        </div>
        <div id="outputMsg" class="msg"></div>

        <hr />
        <h2>Security</h2>
        <div class="small">Status: <span id="lockState" class="bad">Locked</span>. Sessions auto-lock after 10 minutes without input.</div>
        <div class="row">
          <input id="pin" type="password" maxlength="32" inputmode="numeric" placeholder="Control PIN" style="flex:1; min-width:120px;" />
          <button id="unlockBtn" type="button">Unlock</button>
        </div>
        <div id="pinDefaultWarn" class="banner" hidden>The default PIN is active. Set a new PIN below.</div>
        <details>
          <summary>Change PIN</summary>
          <label for="curPin">Current PIN</label>
          <input id="curPin" type="password" maxlength="32" inputmode="numeric" placeholder="Current PIN" />
          <label for="newPin">New PIN (4-32 characters)</label>
          <input id="newPin" type="password" maxlength="32" inputmode="numeric" placeholder="New PIN" />
          <div class="row"><button id="changePinBtn" class="secondary" type="button">Change PIN</button></div>
        </details>
        <div id="securityMsg" class="msg"></div>

        <hr />
        <h2>Reset</h2>
        <div class="small">Use <b>Reset Session</b> to release all inputs and drop the controller claim. Use <b>Factory Reset</b> to also erase saved Wi-Fi and the PIN, then reboot into AP mode.</div>
        <div class="row">
          <button id="resetSessionBtn" class="secondary" type="button">Reset Session</button>
          <button id="factoryResetBtn" class="secondary" type="button">Factory Reset</button>
        </div>
        <div id="resetMsg" class="msg"></div>

        <hr />
        <h2>Notes</h2>
        <div class="small">
          - Only one controller client is active at a time.<br/>
          - API calls use a short-lived session token from your PIN.<br/>
          - If keys/buttons get stuck, click <span class="mono">Release All</span>.<br/>
          - Pressing Esc releases pointer lock, not the keyboard capture.<br/>
          - Some OS/browser shortcuts may be intercepted before the page sees them.
        </div>
        <div class="small" id="deviceInfo" style="margin-top:8px;">-</div>
      </div>
    </div>
  </div>

<script>
(() => {
  const $ = (id) => document.getElementById(id);
  const modeEl = $('mode'), wifiEl = $('wifi'), ctrlEl = $('ws'), hidEl = $('hid');
  const bleEl = $('ble'), mouseEl = $('mouse'), mediaEl = $('media'), authEl = $('authState');
  const surface = $('surface'), sink = $('sink');
  const surfaceTitle = $('surfaceTitle'), surfaceHint = $('surfaceHint'), surfaceState = $('surfaceState');
  const lastEventEl = $('lastEvent'), pressedEl = $('pressed'), logEl = $('log');
  const outputModeEl = $('outputMode'), outputMsg = $('outputMsg');
  const mouseStatusEl = $('mouseStatus'), pinMsg = $('securityMsg');
  const pinInput = $('pin'), unlockBtn = $('unlockBtn');
  const lockStateEl = $('lockState'), pinDefaultWarn = $('pinDefaultWarn');
  const transportPill = $('transportPill');

  let token = localStorage.getItem('kb_token') || '';
  let authLocked = true;
  let pinIsDefault = true;
  let controllerClaimed = false;
  let captureActive = false;
  let pointerLocked = false, pointerLockFailed = false;
  let ending = false;
  let softKeyboard = false;
  let drag = null, tapInfo = null;
  let recentPhysicalKey = { code: '', at: 0 };

  const clientId = (localStorage.getItem("kb_client_id") || (() => {
    const id = ((window.crypto && crypto.randomUUID) ? crypto.randomUUID() : ("c_" + Math.random().toString(16).slice(2) + Date.now().toString(16)));
    localStorage.setItem("kb_client_id", id);
    return id;
  })());

  function log(line) {
    const t = new Date().toLocaleTimeString();
    const div = document.createElement('div');
    div.textContent = `[${t}] ${line}`;
    logEl.prepend(div);
    while (logEl.childNodes.length > 80) logEl.removeChild(logEl.lastChild);
  }

  function setPill(el, text, cls) { el.textContent = text; el.className = cls || ''; }

  // ---------------- Auth / session ----------------
  function authHeaders() {
    const h = { 'Content-Type': 'application/json' };
    if (token) h['X-Session-Token'] = token;
    return h;
  }

  async function postJson(url, body) {
    const resp = await fetch(url, { method: 'POST', headers: authHeaders(), body: JSON.stringify(body || {}) });
    const data = await resp.json().catch(() => ({}));
    if (!resp.ok || data.ok === false) {
      const err = new Error(data.error || ('HTTP ' + resp.status));
      err.code = data.error || '';
      err.status = resp.status;
      err.retryAfterMs = data.retryAfterMs || 0;
      throw err;
    }
    return data;
  }

  function isAuthError(e) {
    return !!e && (e.status === 401 || e.code === 'unauthorized' || e.code === 'pin_required' || e.code === 'bad_pin');
  }

  function handleError(e, context) {
    if (isAuthError(e)) { dropSession('Session expired. Unlock again.'); return; }
    if (e && e.code === 'too_many_attempts') {
      const secs = Math.ceil((e.retryAfterMs || 0) / 1000);
      showLocked('Too many attempts. Try again in ' + secs + 's.');
      return;
    }
    if (e && e.code === 'busy') {
      controllerClaimed = false;
      setPill(ctrlEl, 'busy', 'bad');
      log('Another controller is already connected');
      return;
    }
    log((context ? context + ': ' : '') + (e && e.message ? e.message : e));
  }

  function showLocked(message) {
    authLocked = true;
    setPill(authEl, 'locked', 'bad');
    lockStateEl.textContent = 'Locked';
    lockStateEl.className = 'bad';
    if (message) { pinMsg.textContent = message; pinMsg.className = 'msg bad'; }
  }

  function showUnlocked() {
    authLocked = false;
    setPill(authEl, pinIsDefault ? 'default PIN' : 'unlocked', pinIsDefault ? 'warn' : 'ok');
    lockStateEl.textContent = 'Unlocked';
    lockStateEl.className = 'ok';
    pinDefaultWarn.hidden = !pinIsDefault;
    pinMsg.textContent = '';
    pinMsg.className = 'msg';
  }

  function dropSession(message) {
    token = '';
    localStorage.removeItem('kb_token');
    controllerClaimed = false;
    endSession('auth', false);
    setPill(ctrlEl, 'disconnected', 'bad');
    showLocked(message);
  }

  async function unlock() {
    const pin = pinInput.value.trim();
    if (!pin) { pinMsg.textContent = 'Enter the control PIN.'; pinMsg.className = 'msg bad'; return; }
    unlockBtn.disabled = true;
    try {
      const resp = await fetch('/api/session', {
        method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ pin })
      });
      const data = await resp.json().catch(() => ({}));
      if (!resp.ok || !data.ok) {
        const secs = data.retryAfterMs ? Math.ceil(data.retryAfterMs / 1000) : 0;
        pinMsg.textContent = data.error === 'too_many_attempts'
          ? 'Too many attempts. Try again in ' + secs + 's.'
          : (data.error === 'bad_pin' ? 'Incorrect PIN.' : 'Unlock failed: ' + (data.error || resp.status));
        pinMsg.className = 'msg bad';
        return;
      }
      token = data.token;
      localStorage.setItem('kb_token', token);
      pinIsDefault = !!data.pinIsDefault;
      pinInput.value = '';
      showUnlocked();
      log('Session unlocked');
      await connectController();
    } catch (e) {
      pinMsg.textContent = 'Unlock failed: ' + (e.message || e);
      pinMsg.className = 'msg bad';
    } finally {
      unlockBtn.disabled = false;
    }
  }

  async function connectController() {
    if (!token) { showLocked('Enter the control PIN to unlock.'); return false; }
    if (controllerClaimed) return true;
    try {
      await postJson('/api/ws/claim', { clientId });
      controllerClaimed = true;
      authLocked = false;
      setPill(ctrlEl, 'connected (controller)', 'ok');
      await postJson('/api/capture_state', { clientId, active: captureActive }).catch(() => {});
      if (document.activeElement === sink && !captureActive) armCapture();
      log('Controller session claimed');
      return true;
    } catch (e) {
      if (isAuthError(e)) { dropSession('Session expired. Unlock again.'); return false; }
      if (e.code === 'busy') {
        setPill(ctrlEl, 'busy', 'bad');
        log('Another controller is already connected');
        return false;
      }
      setPill(ctrlEl, 'disconnected', 'bad');
      handleError(e, 'connect');
      return false;
    }
  }

  // ---------------- Unified surface state ----------------
  function updateSurface() {
    surface.classList.toggle('armed', captureActive && !pointerLocked);
    surface.classList.toggle('locked', pointerLocked);
    if (pointerLocked) {
      surfaceTitle.textContent = 'Mouse captured - move / click / scroll';
      surfaceHint.innerHTML = 'Press <b>Esc</b> to release the mouse. The keyboard stays captured; click the surface to lock the mouse again.';
      surfaceState.textContent = 'mouse locked';
    } else if (captureActive) {
      surfaceTitle.textContent = 'Keyboard + mouse active';
      surfaceHint.innerHTML = 'Type on your keyboard, or lock the mouse and move it. <b>Esc</b> releases only the mouse. Click outside to end the session.';
      surfaceState.textContent = 'armed';
    } else {
      surfaceTitle.textContent = 'Click to arm keyboard + mouse';
      surfaceHint.innerHTML = 'Keyboard and mouse share this surface. On touch devices use <b>&#9000; Type</b> for the on-screen keyboard; dragging never opens it.';
      surfaceState.textContent = authLocked ? 'locked' : 'idle';
    }
  }

  function armCapture() {
    if (captureActive) return;
    captureActive = true;
    updateSurface();
    if (controllerClaimed) {
      postJson('/api/capture_state', { clientId, active: true }).catch((e) => handleError(e, 'capture'));
    }
  }

  function endSession(reason, notify) {
    if (ending) return;
    ending = true;
    const wasActive = captureActive || pointerLocked || !!drag;
    if (document.pointerLockElement) { try { document.exitPointerLock(); } catch {} }
    pointerLocked = false;
    if (document.activeElement === sink) sink.blur();
    captureActive = false;
    resetLocalInputs();
    updateSurface();
    if (notify !== false && wasActive && controllerClaimed) {
      postJson('/api/capture_state', { clientId, active: false }).catch(() => {});
      postJson('/api/ws/release_all', { clientId, reason: reason || 'manual' }).catch(() => {});
    }
    ending = false;
  }

  function resetLocalInputs() {
    pressedLocal.clear();
    renderPressed();
    mouseButtonsDown.clear();
    renderMouseButtons();
    pendingDx = pendingDy = pendingWheel = 0;
    drag = null;
    tapInfo = null;
    pendingText = '';
    softKeyboard = false;
    sink.inputMode = 'none';
    surface.classList.remove('dragging');
  }

  // ---------------- Keyboard ----------------
  let pressedLocal = new Set();
  function renderPressed() {
    pressedEl.textContent = 'Pressed: ' + (pressedLocal.size ? Array.from(pressedLocal).join(', ') : 'none');
  }

  function isFormField(t) {
    return t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.isContentEditable);
  }

  function shouldCaptureKey(e) {
    if (!captureActive || authLocked || !controllerClaimed) return false;
    const t = e.target;
    if (t === sink) return true;
    if (isFormField(t)) return false;
    return t === document.body || t === document.documentElement;
  }

  function onKey(e, type) {
    if (!shouldCaptureKey(e)) return;
    if (e.keyCode === 229 || !e.code || e.code === 'Unidentified') return;
    // The host OS already auto-repeats held keys; forwarding browser repeats
    // doubles the rate and adds latency.
    if (e.repeat) { e.preventDefault(); return; }
    if (e.code === 'Escape' && pointerLocked && type === 'down') {
      e.preventDefault();
      exitPointerLock();
      return;
    }
    e.preventDefault();
    e.stopPropagation();
    const code = e.code;
    if (type === 'down') {
      pressedLocal.add(code);
      recentPhysicalKey = { code, at: performance.now() };
    } else {
      pressedLocal.delete(code);
    }
    renderPressed();
    send({ type: 'key', event: type, code });
    lastEventEl.textContent = type + ' ' + code;
  }

  window.addEventListener('keydown', (e) => onKey(e, 'down'), { capture: true });
  window.addEventListener('keyup', (e) => onKey(e, 'up'), { capture: true });

  // ---------------- Text / IME path ----------------
  let composing = false;
  let pendingText = '';
  let textSending = false;

  function normalizeText(str) { return String(str || '').replace(/\r\n?/g, '\n'); }

  function enqueueText(str) {
    const clean = normalizeText(str);
    if (!clean || !controllerClaimed || authLocked) return;
    pendingText += clean;
    flushText();
  }

  function flushText() {
    if (textSending || !pendingText || !controllerClaimed || authLocked) return;
    const chunk = pendingText.slice(0, 120);
    pendingText = pendingText.slice(chunk.length);
    textSending = true;
    postJson('/api/text', { clientId, text: chunk })
      .catch((e) => handleError(e, 'text'))
      .finally(() => { textSending = false; if (pendingText) flushText(); });
  }

  function sendKeyTap(code) {
    send({ type: 'key', event: 'down', code });
    setTimeout(() => send({ type: 'key', event: 'up', code }), 40);
  }

  sink.addEventListener('compositionstart', () => { composing = true; });
  sink.addEventListener('compositionend', (e) => {
    composing = false;
    enqueueText(e.data || sink.value || '');
    sink.value = '';
  });
  sink.addEventListener('beforeinput', (e) => {
    if (!captureActive || authLocked || !controllerClaimed) return;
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
  sink.addEventListener('paste', (e) => {
    if (!captureActive || authLocked || !controllerClaimed) return;
    e.preventDefault();
    const text = (e.clipboardData && (e.clipboardData.getData('text/plain') || e.clipboardData.getData('text'))) || '';
    if (text) enqueueText(text);
  });
  sink.addEventListener('input', () => { if (!composing) sink.value = ''; });

  // ---------------- Send helpers ----------------
  async function send(obj) {
    if (!controllerClaimed || authLocked) return false;
    try {
      if (obj.type === 'key') { await postJson('/api/key', { clientId, event: obj.event, code: obj.code }); return true; }
      if (obj.type === 'release_all') { await postJson('/api/ws/release_all', { clientId, reason: obj.reason || 'manual' }); return true; }
      if (obj.type === 'capture_state') { await postJson('/api/capture_state', { clientId, active: !!obj.active }); return true; }
      return false;
    } catch (e) { handleError(e, 'input'); return false; }
  }

  function sendReleaseAll(reason) {
    pressedLocal.clear();
    renderPressed();
    mouseButtonsDown.clear();
    renderMouseButtons();
    resetPendingMouse();
    if (controllerClaimed) send({ type: 'release_all', reason: reason || 'manual' });
    log(`release_all (${reason || 'manual'})`);
  }

  // ---------------- Pointer lock ----------------
  function exitPointerLock() {
    try { if (document.pointerLockElement) document.exitPointerLock(); } catch {}
  }

  function resetPendingMouse() { pendingDx = pendingDy = pendingWheel = 0; }

  function releaseDrag() {
    drag = null;
    surface.classList.remove('dragging');
  }

  function requestLock() {
    if (typeof sink.requestPointerLock !== 'function') { pointerLockFailed = true; return false; }
    try {
      const req = sink.requestPointerLock({ unadjustedMovement: true });
      if (req && typeof req.catch === 'function') {
        req.catch(() => {
          try {
            const retry = sink.requestPointerLock();
            if (retry && typeof retry.catch === 'function') {
              retry.catch(() => { pointerLockFailed = true; updateSurface(); log('Pointer lock blocked; using drag'); });
            }
          } catch { pointerLockFailed = true; }
        });
      }
      return true;
    } catch { pointerLockFailed = true; return false; }
  }

  document.addEventListener('pointerlockchange', () => {
    const gained = document.pointerLockElement === sink;
    if (gained) {
      pointerLocked = true;
      resetPendingMouse();
      releaseDrag();
      tapInfo = null;
      updateSurface();
      log('Mouse locked');
    } else if (pointerLocked) {
      pointerLocked = false;
      resetPendingMouse();
      releaseDrag();
      tapInfo = null;
      const held = Array.from(mouseButtonsDown);
      mouseButtonsDown.clear();
      renderMouseButtons();
      held.forEach((b) => mouseButton(b, 'up'));
      updateSurface();
      log('Mouse released; keyboard still active');
    }
  });

  document.addEventListener('pointerlockerror', () => {
    pointerLockFailed = true;
    pointerLocked = false;
    updateSurface();
    log('Pointer lock unavailable; using drag');
  });

  sink.addEventListener('focus', async () => {
    if (authLocked) { sink.blur(); showLocked('Enter the control PIN to unlock the control surface.'); return; }
    if (!controllerClaimed) {
      const ok = await connectController();
      if (!ok) return;
    }
    if (document.activeElement !== sink) return;
    armCapture();
  });

  sink.addEventListener('blur', () => {
    setTimeout(() => {
      if (document.activeElement === sink) return;
      if (pointerLocked || drag) return;
      endSession('blur', true);
    }, 0);
  });

  // ---------------- Touch / trackpad ----------------
  const touches = new Map();
  let scrollAnchor = null;
  const mouseButtonsDown = new Set();
  const BUTTON_MAP = { 0: 'left', 1: 'middle', 2: 'right', 3: 'back', 4: 'forward' };
  let mouseSpeed = parseFloat(localStorage.getItem('kb_mouse_speed') || '2');
  if (!isFinite(mouseSpeed) || mouseSpeed <= 0) mouseSpeed = 2;

  function renderMouseButtons() {
    mouseStatusEl.textContent = 'Buttons: ' + (mouseButtonsDown.size ? Array.from(mouseButtonsDown).join(', ') : 'none');
  }

  function avgTouchY() {
    let sum = 0;
    for (const t of touches.values()) sum += t.y;
    return touches.size ? sum / touches.size : 0;
  }

  function startDrag(e) {
    try { surface.setPointerCapture(e.pointerId); } catch {}
    drag = { x: e.clientX, y: e.clientY, moved: 0 };
    tapInfo = { t: performance.now() };
    surface.classList.add('dragging');
    updateSurface();
  }

  function onTouchDown(e) {
    touches.set(e.pointerId, { x: e.clientX, y: e.clientY });
    try { surface.setPointerCapture(e.pointerId); } catch {}
    if (touches.size === 1) {
      startDrag(e);
    } else {
      releaseDrag();
      tapInfo = null;
      scrollAnchor = avgTouchY();
    }
  }

  surface.addEventListener('pointerdown', (e) => {
    if (e.target.closest && e.target.closest('button')) return;
    if (authLocked) { showLocked('Enter the control PIN to unlock the control surface.'); return; }
    if (e.pointerType === 'mouse') {
      if (pointerLocked) return;
      if (e.button !== 0) return;
      e.preventDefault();
      if (document.activeElement !== sink) sink.focus();
      if (!pointerLockFailed && requestLock()) return;
      startDrag(e);
    } else {
      e.preventDefault();
      if (softKeyboard) return;
      if (document.activeElement !== sink) sink.focus();
      onTouchDown(e);
    }
  }, { passive: false });

  surface.addEventListener('pointermove', (e) => {
    if (e.pointerType !== 'mouse') {
      if (!touches.has(e.pointerId)) return;
      touches.set(e.pointerId, { x: e.clientX, y: e.clientY });
      if (touches.size >= 2) {
        const y = avgTouchY();
        if (scrollAnchor != null) {
          const d = y - scrollAnchor;
          if (Math.abs(d) >= 8) { pendingWheel += d > 0 ? 1 : -1; scrollAnchor = y; scheduleMouse(); }
        }
        return;
      }
    }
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

  surface.addEventListener('pointerup', (e) => {
    if (e.pointerType !== 'mouse') {
      touches.delete(e.pointerId);
      if (touches.size < 2) scrollAnchor = null;
      if (touches.size > 0) return;
    }
    endDrag();
  });
  surface.addEventListener('pointercancel', (e) => {
    if (e.pointerType !== 'mouse') {
      touches.delete(e.pointerId);
      if (touches.size < 2) scrollAnchor = null;
      if (touches.size > 0) return;
    }
    releaseDrag();
    tapInfo = null;
  });

  // Desktop pointer-locked movement uses relative deltas.
  document.addEventListener('mousemove', (e) => {
    if (!pointerLocked) return;
    if (!e.movementX && !e.movementY) return;
    pendingDx += e.movementX * mouseSpeed;
    pendingDy += e.movementY * mouseSpeed;
    scheduleMouse();
  });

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
    if (mouseButtonsDown.has(b)) mouseButton(b, 'up');
  });

  document.addEventListener('contextmenu', (e) => { if (pointerLocked) e.preventDefault(); });

  document.addEventListener('wheel', (e) => {
    if (!pointerLocked) return;
    e.preventDefault();
    pendingWheel += e.deltaY > 0 ? 1 : -1;
    scheduleMouse();
  }, { passive: false });

  surface.addEventListener('wheel', (e) => {
    if (pointerLocked || authLocked) return;
    e.preventDefault();
    pendingWheel += e.deltaY > 0 ? 1 : -1;
    scheduleMouse();
  }, { passive: false });

  // ---------------- Mouse move / buttons ----------------
  let pendingDx = 0, pendingDy = 0, pendingWheel = 0, mouseSending = false;

  // Leading-edge flush: the first delta goes out immediately, then deltas are
  // coalesced while a request is in flight.
  function scheduleMouse() { flushMouse(); }

  function flushMouse() {
    if (mouseSending) return;
    if (!controllerClaimed || authLocked) { resetPendingMouse(); return; }
    const dx = Math.round(pendingDx), dy = Math.round(pendingDy), wheel = Math.round(pendingWheel);
    if (!dx && !dy && !wheel) return;
    pendingDx -= dx;
    pendingDy -= dy;
    pendingWheel -= wheel;
    mouseSending = true;
    postJson('/api/mouse/move', { clientId, dx, dy, wheel })
      .catch((e) => handleError(e, 'mouse'))
      .finally(() => {
        mouseSending = false;
        if (pendingDx || pendingDy || pendingWheel) setTimeout(flushMouse, 0);
      });
  }

  function mouseButton(button, action) {
    if (!controllerClaimed || authLocked) return Promise.resolve(false);
    if (action === 'down') { mouseButtonsDown.add(button); renderMouseButtons(); }
    if (action === 'up') { mouseButtonsDown.delete(button); renderMouseButtons(); }
    return postJson('/api/mouse/button', { clientId, button, action })
      .then(() => true)
      .catch((e) => { handleError(e, 'mouse'); return false; });
  }

  function mouseClick(button) {
    mouseButton(button, 'down');
    setTimeout(() => mouseButton(button, 'up'), 40);
  }

  function bindHoldButton(el, button) {
    const down = (e) => { e.preventDefault(); e.stopPropagation(); el.classList.add('held'); try { el.setPointerCapture(e.pointerId); } catch {} mouseButton(button, 'down'); };
    const up = (e) => { if (e) { e.preventDefault(); } el.classList.remove('held'); mouseButton(button, 'up'); };
    el.addEventListener('pointerdown', down);
    el.addEventListener('pointerup', up);
    el.addEventListener('pointercancel', up);
    el.addEventListener('pointerleave', up);
  }
  bindHoldButton($('mouseLeft'), 'left');
  bindHoldButton($('mouseRight'), 'right');
  bindHoldButton($('mouseMiddle'), 'middle');

  $('wheelUp').addEventListener('click', () => { pendingWheel += 3; scheduleMouse(); });
  $('wheelDown').addEventListener('click', () => { pendingWheel -= 3; scheduleMouse(); });

  const speedEl = $('mouseSpeed'), speedVal = $('mouseSpeedVal');
  speedEl.value = String(mouseSpeed);
  speedVal.textContent = mouseSpeed + 'x';
  speedEl.addEventListener('input', () => {
    mouseSpeed = parseFloat(speedEl.value) || 2;
    localStorage.setItem('kb_mouse_speed', String(mouseSpeed));
    speedVal.textContent = mouseSpeed + 'x';
  });

  // ---------------- Keep-focus buttons ----------------
  // Pointerdown default would blur the sink and end the session. Buttons that
  // belong to the surface must not steal focus.
  document.querySelectorAll('.keepFocus, #escKey, #kbBtn, #releaseBtn, #reconnectBtn, #lockBtn, #saveOutputBtn, #resetSessionBtn, #factoryResetBtn').forEach((el) => {
    el.addEventListener('pointerdown', (e) => { e.preventDefault(); e.stopPropagation(); });
  });

  $('escKey').addEventListener('click', () => { sendKeyTap('Escape'); lastEventEl.textContent = 'tap Escape'; });
  $('kbBtn').addEventListener('click', () => {
    if (authLocked) { showLocked('Enter the control PIN to unlock the control surface.'); return; }
    softKeyboard = true;
    sink.inputMode = 'text';
    try { sink.focus({ preventScroll: false }); } catch { sink.focus(); }
    if (window.matchMedia && window.matchMedia('(pointer: coarse)').matches) {
      setTimeout(() => { try { sink.scrollIntoView({ block: 'center', behavior: 'smooth' }); } catch { sink.scrollIntoView(); } }, 50);
    }
  });

  // Media keys
  document.querySelectorAll('.mediaKey').forEach((btn) => {
    btn.addEventListener('click', () => {
      const code = btn.dataset.media;
      send({ type: 'key', event: 'down', code });
      setTimeout(() => send({ type: 'key', event: 'up', code }), 60);
      lastEventEl.textContent = `media ${code}`;
    });
  });

  // ---------------- Buttons / auth UI ----------------
  $('releaseBtn').addEventListener('click', () => sendReleaseAll('button'));
  $('reconnectBtn').addEventListener('click', async () => {
    log('Manual reconnect');
    controllerClaimed = false;
    await connectController();
  });
  $('lockBtn').addEventListener('click', async () => {
    try { await postJson('/api/lock', {}); } catch (e) { if (!isAuthError(e)) handleError(e, 'lock'); }
    token = '';
    localStorage.removeItem('kb_token');
    controllerClaimed = false;
    endSession('lock', false);
    showLocked('Locked.');
  });

  unlockBtn.addEventListener('click', unlock);
  pinInput.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); unlock(); } });

  $('changePinBtn').addEventListener('click', async () => {
    const currentPin = $('curPin').value.trim();
    const newPin = $('newPin').value.trim();
    if (!currentPin || !newPin) { pinMsg.textContent = 'Enter the current and new PIN.'; pinMsg.className = 'msg bad'; return; }
    try {
      await postJson('/api/pin', { currentPin, newPin });
      $('curPin').value = '';
      $('newPin').value = '';
      token = '';
      localStorage.removeItem('kb_token');
      controllerClaimed = false;
      endSession('pin_changed', false);
      pinIsDefault = false;
      pinDefaultWarn.hidden = true;
      pinInput.value = newPin;
      pinMsg.textContent = 'PIN changed. Unlocking with the new PIN...';
      pinMsg.className = 'msg ok';
      await unlock();
    } catch (e) {
      if (isAuthError(e)) { dropSession('Session expired. Unlock again.'); return; }
      pinMsg.textContent = e.code === 'pin_length' ? 'PIN must be 4-32 characters.' : ('Change failed: ' + (e.message || e));
      pinMsg.className = 'msg bad';
    }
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
      resetLocalInputs();
      log(`Output route -> ${mode}`);
    } catch (e) {
      if (isAuthError(e)) { dropSession('Session expired. Unlock again.'); return; }
      outputMsg.textContent = 'Apply failed: ' + (e.message || e);
      outputMsg.className = 'msg bad';
    }
  });

  $('saveWifiBtn').addEventListener('click', async () => {
    const ssid = $('ssid').value.trim();
    const pass = $('pass').value;
    wifiMsg.textContent = 'Saving...';
    wifiMsg.className = 'msg warn';
    try {
      const data = await postJson('/api/wifi', { ssid, password: pass });
      wifiMsg.textContent = 'Saved. The device will try connecting. If it switches networks, reconnect to that Wi-Fi and reload this page.';
      wifiMsg.className = 'msg ok';
      log(`Wi-Fi credentials saved for SSID "${data.savedSsid || ssid}"`);
    } catch (e) {
      if (isAuthError(e)) { dropSession('Session expired. Unlock again.'); return; }
      wifiMsg.textContent = 'Save failed: ' + (e.message || e);
      wifiMsg.className = 'msg bad';
    }
  });

  // ---------------- Reset ----------------
  function clearLocalInputState() {
    endSession('reset', false);
    controllerClaimed = false;
    setPill(ctrlEl, 'disconnected', 'bad');
  }

  async function resetDevice(wipeWifi) {
    const resetMsg = $('resetMsg');
    if (wipeWifi && !confirm('Erase saved Wi-Fi credentials and the PIN, then reboot into AP mode?')) return;
    resetMsg.textContent = (wipeWifi ? 'Factory reset' : 'Session reset') + ' in progress...';
    resetMsg.className = 'msg warn';
    try {
      await postJson('/api/reset', { clientId, wipeWifi: !!wipeWifi });
      clearLocalInputState();
      if (wipeWifi) {
        localStorage.removeItem('kb_token');
        localStorage.removeItem('kb_client_id');
        localStorage.removeItem('kb_mouse_speed');
        token = '';
        setPill(ctrlEl, 'reset - join AP "esp32 keyboard"', 'warn');
        resetMsg.textContent = 'Device reset. Reconnect to Wi-Fi "esp32 keyboard" (password ankush007), reload this page, then unlock with the default PIN 1234.';
        resetMsg.className = 'msg ok';
        log('Factory reset requested; device rebooting into AP mode');
      } else {
        resetMsg.textContent = 'Session reset. Reclaiming controller...';
        resetMsg.className = 'msg ok';
        log('Session reset requested');
        await connectController();
      }
    } catch (e) {
      if (isAuthError(e)) { dropSession('Session expired. Unlock again.'); return; }
      resetMsg.textContent = 'Reset failed: ' + (e.message || e);
      resetMsg.className = 'msg bad';
    }
  }

  $('resetSessionBtn').addEventListener('click', () => resetDevice(false));
  $('factoryResetBtn').addEventListener('click', () => resetDevice(true));

  // ---------------- Status ----------------
  async function pollStatus() {
    if (pointerLocked || mouseSending) return;
    try {
      const r = await fetch('/api/status', { cache: 'no-store' });
      if (!r.ok) return;
      const msg = await r.json();
      modeEl.textContent = msg.mode || '-';
      const ssid = msg.wifi?.ssid ? ` (${msg.wifi.ssid})` : '';
      const ip = msg.wifi?.ip ? ` ${msg.wifi.ip}` : '';
      wifiEl.textContent = `${msg.wifi?.connected ? 'connected' : 'not connected'}${ssid}${ip}`;
      wifiEl.className = msg.wifi?.connected ? 'ok' : 'warn';
      hidEl.textContent = msg.hid?.ready ? 'ready' : 'not ready';
      hidEl.className = msg.hid?.ready ? 'ok' : 'bad';
      const ble = msg.ble || {};
      bleEl.textContent = !ble.ready ? 'not ready' : (ble.connected ? 'connected' : (ble.advertising ? 'advertising' : 'idle'));
      bleEl.className = ble.connected ? 'ok' : (ble.ready ? 'warn' : 'bad');
      if (document.activeElement !== outputModeEl && msg.output?.mode) outputModeEl.value = msg.output.mode;
      const m = msg.mouse || {};
      mouseEl.textContent = (m.ready ? 'ready' : 'not ready') + (m.buttons ? ` (${m.buttons})` : '');
      mouseEl.className = m.ready ? 'ok' : 'bad';
      if (m.buttons) mouseStatusEl.textContent = 'Buttons: ' + m.buttons;
      mediaEl.textContent = (msg.media && msg.media.pressed) ? msg.media.pressed : 'idle';
      mediaEl.className = (msg.media && msg.media.pressed) ? 'ok' : '';

      const auth = msg.auth || {};
      const firmwareLocked = !!auth.locked;
      pinIsDefault = !!auth.pinIsDefault;
      if (firmwareLocked) {
        if (token || controllerClaimed) {
          token = '';
          localStorage.removeItem('kb_token');
          controllerClaimed = false;
          endSession('auto_lock', false);
          setPill(ctrlEl, 'locked', 'bad');
        }
        showLocked();
      } else if (token) {
        showUnlocked();
      } else {
        showLocked();
      }

      const d = msg.device || {};
      if (d.chip) {
        const mins = Math.floor((d.uptimeMs || 0) / 60000);
        $('deviceInfo').textContent =
          `v${d.version || '?'} | ${d.chip} | up ${mins}m | heap ${Math.round((d.freeHeap || 0) / 1024)} KB | OTA ${msg.ota && msg.ota.ready ? 'ready' : 'off'} | BLE ${ble.ready ? (ble.connected ? 'connected' : (ble.advertising ? 'advertising' : 'idle')) : 'off'}`;
      }
      if ($('ssid').value.trim() === '' && msg.wifi?.savedSsid) $('ssid').value = msg.wifi.savedSsid;
    } catch {}
  }

  // ---------------- Init ----------------
  renderPressed();
  renderMouseButtons();
  updateSurface();
  if (token) { showUnlocked(); connectController(); } else { showLocked('Enter the control PIN to unlock.'); }
  pollStatus();
  setInterval(pollStatus, 2500);
  // Keep the controller claim alive without resetting the input-idle auto-lock.
  setInterval(() => {
    if (!controllerClaimed || !token || authLocked) return;
    postJson('/api/ws/claim', { clientId }).catch((e) => { if (isAuthError(e)) dropSession('Session expired. Unlock again.'); });
  }, 5000);

  document.addEventListener('visibilitychange', () => { if (document.hidden) endSession('page_hidden', true); });
  window.addEventListener('pagehide', () => endSession('pagehide', true));
  window.addEventListener('blur', () => endSession('window_blur', true));
  document.addEventListener('pointerdown', (e) => {
    if (surface.contains(e.target)) return;
    if (pointerLocked) return;
    if (!captureActive && !drag) return;
    endSession('outside', true);
  }, true);
})();
</script>
</body>
</html>
)HTML";
