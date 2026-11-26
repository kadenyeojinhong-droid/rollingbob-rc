#pragma once
#include <Arduino.h>

// 全部页面资源内嵌，无外部字体、脚本或互联网依赖。
const char WEB_UI[] PROGMEM = R"HTML(
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#111827">
<title>RollingBob 遥控</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;min-height:100svh;background:#0c1220;color:#eef2ff;font-family:system-ui,-apple-system,sans-serif;padding:24px 18px calc(24px + env(safe-area-inset-bottom));display:grid;place-items:center;overscroll-behavior:none}
main{width:min(430px,100%)}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:22px}
h1{font-size:24px;letter-spacing:-.6px;margin:0}header p{margin:5px 0 0;color:#8e9bb4;font-size:13px}
.badge{font-size:12px;background:#1d293f;color:#a8b4cb;border-radius:20px;padding:8px 12px;white-space:nowrap}
.badge[data-state=online]{background:#153b31;color:#8cedbb}.badge[data-state=offline]{background:#42202b;color:#ffb0bc}
.panel{background:#151f32;border:1px solid #26334a;border-radius:24px;padding:20px}
.drive-state{display:flex;justify-content:space-between;align-items:center;color:#9aa8c0;font-size:13px;margin-bottom:18px}.drive-state strong{color:#f2f5ff;font-size:16px}
.pad{display:grid;grid-template-columns:repeat(3,1fr);grid-template-rows:repeat(3,1fr);gap:12px;aspect-ratio:1;width:min(330px,100%);margin:auto}
button{font:inherit;cursor:pointer}button:focus-visible,input:focus-visible{outline:3px solid #a6cbff;outline-offset:4px}
.drive{border:0;border-radius:22px;color:white;background:#2f68fa;font-size:32px;touch-action:none;user-select:none;-webkit-user-select:none;box-shadow:0 5px 0 #183a89}
.drive.active{transform:translateY(3px);background:#1c4fc9;box-shadow:0 2px 0 #183a89}
.drive:disabled{opacity:.38;cursor:default}.drive span{display:block;font-size:11px;margin-top:3px;letter-spacing:1px}
#up{grid-area:1/2}#left{grid-area:2/1}#right{grid-area:2/3}#down{grid-area:3/2}
#stop{grid-area:2/2;background:#da4056;box-shadow:0 5px 0 #792635;font-weight:800;font-size:15px;border:0;border-radius:22px;color:white;touch-action:none}
#stop:active{transform:translateY(3px);box-shadow:0 2px 0 #792635}
.speed{margin-top:22px}.speed label{display:flex;align-items:center;justify-content:space-between;font-size:14px}.speed output{font-size:24px;font-weight:700;font-variant-numeric:tabular-nums}.speed output small{font-size:13px;color:#8e9bb4}
input[type=range]{width:100%;height:40px;accent-color:#6297ff;touch-action:pan-x;margin:7px 0 0}
.range-caption{display:flex;justify-content:space-between;color:#8090ac;font-size:11px}
.hint{font-size:13px;line-height:1.7;color:#9ba8bf;margin:18px 4px 10px}.hint strong{color:#d9e4f8}
#message{min-height:40px;font-size:12px;line-height:1.6;color:#8595b1;margin:10px 4px}
#reconnect{background:#1d2c46;color:#c9daf5;border:1px solid #344762;border-radius:12px;padding:10px 16px;font-size:13px;width:100%}
@media(max-height:660px) and (min-width:620px){main{width:min(740px,100%)}.panel{display:grid;grid-template-columns:1fr 1fr;gap:16px}.drive-state{grid-column:1/-1;margin-bottom:0}.pad{width:240px}.speed{align-self:center;margin:0}}
</style>
</head>
<body>
<main>
  <header><div><h1>RollingBob</h1><p>随手掌控每一个方向</p></div><div id="status" class="badge" role="status" data-state="offline">连接中</div></header>
  <section class="panel" aria-label="小车控制">
    <div class="drive-state"><span>小车状态</span><strong id="motion">等待连接</strong></div>
    <div class="pad">
      <button id="up" class="drive" data-cmd="F" aria-label="按住前进" disabled>▲<span>前进</span></button>
      <button id="left" class="drive" data-cmd="L" aria-label="按住左转" disabled>◀<span>左转</span></button>
      <button id="stop" aria-label="停止小车">停止</button>
      <button id="right" class="drive" data-cmd="R" aria-label="按住右转" disabled>▶<span>右转</span></button>
      <button id="down" class="drive" data-cmd="B" aria-label="按住后退" disabled>▼<span>后退</span></button>
    </div>
    <div class="speed">
      <label for="speed">速度设定 <output id="speedValue">160 <small>/ 255</small></output></label>
      <input id="speed" type="range" min="0" max="255" value="160" disabled>
      <div class="range-caption"><span>低速</span><span>高速</span></div>
    </div>
  </section>
  <p class="hint"><strong>按住行驶，松开停车。</strong><br>电脑支持方向键 / WASD，空格停止。断开后重新按键才能继续。</p>
  <p id="message" role="status">正在连接小车，请保持手机连接小车 Wi-Fi。</p>
  <button id="reconnect">重新连接</button>
</main>
<script>
(() => {
  'use strict';
  const status = document.getElementById('status');
  const motion = document.getElementById('motion');
  const message = document.getElementById('message');
  const slider = document.getElementById('speed');
  const speedValue = document.getElementById('speedValue');
  const buttons = [...document.querySelectorAll('.drive')];
  const keyMap = {ArrowUp:'F',KeyW:'F',ArrowDown:'B',KeyS:'B',ArrowLeft:'L',KeyA:'L',ArrowRight:'R',KeyD:'R'};
  const names = {S:'已停止',F:'前进',B:'后退',L:'左转',R:'右转'};
  let socket = null;
  let ready = false;
  let command = 'S';
  let activePointer = null;
  let pressedKeys = [];
  let retryTimer = null;
  let handshakeTimer = null;
  let lastAck = 0;
  let lastTx = 0;
  let lastPing = 0;
  let speedDirty = false;
  let busy = false;

  function paintInput() {
    buttons.forEach(button => button.classList.toggle('active', button.dataset.cmd === command));
  }
  function setReady(value, label, detail) {
    ready = value;
    buttons.forEach(button => { button.disabled = !value; });
    slider.disabled = !value;
    status.dataset.state = value ? 'online' : 'offline';
    status.textContent = label;
    if (detail) message.textContent = detail;
    if (!value) motion.textContent = '控制已断开';
  }
  function clearInput() {
    command = 'S';
    activePointer = null;
    pressedKeys = [];
    speedDirty = false;
    paintInput();
  }
  function scheduleReconnect() {
    clearTimeout(retryTimer);
    if (!document.hidden && !busy) retryTimer = setTimeout(connect, 1500);
  }
  function fail(detail) {
    clearInput();
    setReady(false, '连接中断', detail);
    if (socket) socket.close();
    scheduleReconnect();
  }
  function send(text) {
    if (!ready || !socket || socket.readyState !== WebSocket.OPEN) return false;
    // 不让积压的旧运动指令在网络恢复后继续执行。
    if (socket.bufferedAmount > 128) {
      fail('网络响应变慢，已停止控制。连接恢复后请重新按键。');
      return false;
    }
    try { socket.send(text); return true; }
    catch (_) { fail('指令发送失败，请检查小车 Wi-Fi。'); return false; }
  }
  function transmit() {
    if (send(`D ${command} ${slider.value}`)) {
      lastTx = performance.now();
      speedDirty = false;
    }
  }
  function stopMove() {
    clearInput();
    if (ready) transmit();
  }
  function changeCommand(next) {
    if (!ready || command === next) return;
    command = next;
    paintInput();
    transmit();
  }
  function connect() {
    clearTimeout(retryTimer);
    clearTimeout(handshakeTimer);
    clearInput();
    busy = false;
    const oldSocket = socket;
    socket = null;
    if (oldSocket) oldSocket.close();
    if (document.hidden) return;
    setReady(false, '连接中', '正在连接小车，请保持连接小车 Wi-Fi。');
    // 由设备下发端口，避免网页与配置文件各自保存一份端口。
    const next = new WebSocket(`ws://${location.hostname}:__WS_PORT__/`, 'arduino');
    socket = next;
    handshakeTimer = setTimeout(() => {
      if (socket === next && !ready) fail('连接超时，请检查小车供电和 Wi-Fi。');
    }, 2500);
    next.onmessage = event => {
      if (socket !== next) return;
      let state;
      try { state = JSON.parse(event.data); } catch (_) { fail('小车返回了无效状态。'); return; }
      lastAck = performance.now();
      if (state.type === 'busy') {
        busy = true;
        clearTimeout(handshakeTimer);
        clearInput();
        setReady(false, '正在被控制', '另一页面正在控制小车。关闭该页面后，点击“重新连接”。');
        next.close();
        return;
      }
      if (state.type === 'ready') {
        clearTimeout(handshakeTimer);
        clearInput();
        slider.value = String(state.speed);
        speedValue.innerHTML = `${state.speed} <small>/ 255</small>`;
        setReady(true, '已连接', '控制连接正常。按住方向键行驶，松开即可停车。');
      }
      if (state.type === 'expired' || state.type === 'error') {
        fail(state.type === 'expired' ? '控制信号超时，小车已停止。恢复连接后请重新按键。' : '小车拒绝了指令，已停止控制。');
        return;
      }
      if (ready && state.direction) motion.textContent = names[state.direction] || '未知状态';
    };
    next.onerror = () => {
      if (socket === next) fail('无法连接小车，请检查 Wi-Fi 和电源。');
    };
    next.onclose = () => {
      if (socket !== next) return;
      clearTimeout(handshakeTimer);
      clearInput();
      if (!busy) setReady(false, '连接中断', '控制连接已断开，小车会自动停车。正在尝试重连。');
      scheduleReconnect();
    };
  }

  buttons.forEach(button => {
    button.addEventListener('pointerdown', event => {
      if (!ready || activePointer !== null || pressedKeys.length ||
          (event.pointerType === 'mouse' && event.button !== 0)) return;
      event.preventDefault();
      activePointer = event.pointerId;
      button.setPointerCapture(event.pointerId);
      changeCommand(button.dataset.cmd);
    });
    const end = event => {
      if (event.pointerId !== activePointer) return;
      event.preventDefault();
      stopMove();
    };
    button.addEventListener('pointerup', end);
    button.addEventListener('pointercancel', end);
    button.addEventListener('lostpointercapture', end);
    button.addEventListener('contextmenu', event => event.preventDefault());
  });
  const stopButton = document.getElementById('stop');
  stopButton.addEventListener('pointerdown', event => { event.preventDefault(); stopMove(); });
  stopButton.addEventListener('click', stopMove);
  document.addEventListener('keydown', event => {
    if (event.code === 'Space') { event.preventDefault(); stopMove(); return; }
    if (event.target && /^(INPUT|TEXTAREA|SELECT)$/.test(event.target.tagName)) return;
    if (!keyMap[event.code]) return;
    event.preventDefault();
    // 重连后仍按住的键会产生 repeat 事件，必须松开并重新按下才可行驶。
    if (event.repeat || !ready || activePointer !== null) return;
    if (!pressedKeys.includes(event.code)) pressedKeys.push(event.code);
    changeCommand(keyMap[pressedKeys[pressedKeys.length - 1]]);
  });
  document.addEventListener('keyup', event => {
    if (!pressedKeys.includes(event.code)) return;
    event.preventDefault();
    pressedKeys = pressedKeys.filter(code => code !== event.code);
    if (pressedKeys.length) changeCommand(keyMap[pressedKeys[pressedKeys.length - 1]]);
    else stopMove();
  });
  slider.addEventListener('input', () => {
    speedValue.innerHTML = `${slider.value} <small>/ 255</small>`;
    speedDirty = true;
    if (performance.now() - lastTx >= 60) transmit();
  });
  slider.addEventListener('change', () => { if (ready) transmit(); });
  window.addEventListener('blur', stopMove);
  function suspend() {
    stopMove();
    clearTimeout(retryTimer);
    clearTimeout(handshakeTimer);
    setReady(false, '已暂停', '页面回到前台后会重新连接，请重新按键。');
    if (socket) { const oldSocket = socket; socket = null; oldSocket.close(); }
  }
  document.addEventListener('visibilitychange', () => { if (document.hidden) suspend(); else connect(); });
  window.addEventListener('pagehide', suspend);
  window.addEventListener('pageshow', event => { if (event.persisted) connect(); });
  document.getElementById('reconnect').addEventListener('click', () => { stopMove(); connect(); });
  // 120ms 运动心跳；空闲的 P 只查询状态，不延长运动超时。
  setInterval(() => {
    if (!ready) return;
    const now = performance.now();
    if (now - lastAck > 1000) { fail('小车没有回应，已停止控制。请重新连接后再按键。'); return; }
    if (command !== 'S' || speedDirty) transmit();
    else if (now - lastPing >= 800) { if (send('P')) lastPing = now; }
  }, 120);
  connect();
})();
</script>
</body>
</html>
)HTML";
