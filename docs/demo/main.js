// The browser around the TV: keyboard, mouse, touch and gamepad input,
// scaling the 1920 x 1080 screen to the window, the PS4-style notifications,
// the "game is starting" screen and the demo's own controls.

'use strict';

const KEYS = {
  ArrowUp: IN.UP, ArrowDown: IN.DOWN, ArrowLeft: IN.LEFT, ArrowRight: IN.RIGHT,
  Enter: IN.CROSS, ' ': IN.CROSS, Escape: IN.CIRCLE, Backspace: IN.CIRCLE,
  t: IN.TRIANGLE, f: IN.SQUARE, r: IN.R1, q: IN.L2, e: IN.R2, o: IN.OPTIONS,
  PageUp: IN.L2, PageDown: IN.R2,
};

let launchTimer = 0;
function showLaunch(g) {
  const ov = document.getElementById('launch');
  const [ini, bg, fg] = iconColors(g.name), url = COVERS[g.id] || (g.alt_id && COVERS[g.alt_id]);
  ov.innerHTML = `<div class="launch-icon" style="background:${bg};color:${fg}">${esc(ini)}${url ? `<img src="${url}" alt="" referrerpolicy="no-referrer" onerror="this.remove()">` : ''}</div>` +
    `<div class="launch-name">${esc(g.name)}</div><div class="launch-note">On a PS4, sleepless closes now and the game starts.<br>The demo stays open: press any button to go back.</div>`;
  ov.classList.add('on');
  clearTimeout(launchTimer);
  launchTimer = setTimeout(hideLaunch, 3500);
  if (A.set.t[ST.NOTIFY]) setTimeout(() => notify(`sleepless is tracking ${A.set.s[SS.NOTIFY_NAME] === 1 ? g.id : g.name}`), 700);
}
function hideLaunch() {
  const ov = document.getElementById('launch');
  if (!ov.classList.contains('on')) return false;
  ov.classList.remove('on');
  return true;
}

let notifyTimer = 0;
function notify(msg) {
  const n = document.getElementById('notify');
  n.querySelector('.notify-text').textContent = msg;
  n.classList.remove('on');
  void n.offsetWidth;
  n.classList.add('on');
  clearTimeout(notifyTimer);
  notifyTimer = setTimeout(() => n.classList.remove('on'), 4500);
}

function input(i) {
  if (hideLaunch()) return;
  press(i);
}

// ---------------------------------------------------------------------------
// Keyboard

document.addEventListener('keydown', (ev) => {
  if (ev.target.closest && ev.target.closest('input, select, textarea, a, button.ctl')) return;
  if (ev.ctrlKey || ev.metaKey || ev.altKey) return;
  let k = KEYS[ev.key] ?? KEYS[ev.key.toLowerCase()];
  if (ev.key === 'Tab') k = ev.shiftKey ? IN.L2 : IN.R2;
  if (k === undefined) return;
  ev.preventDefault();
  input(k);
});

// ---------------------------------------------------------------------------
// Mouse and touch: pointing selects, a second click presses Cross.

const POINT = [libraryPoint, null, trophiesPoint, null, null, settingsPoint];

function clickStage(ev) {
  if (hideLaunch()) return;
  const t = ev.target;
  const hint = t.closest('.hint');
  if (hint) { input(+hint.dataset.key); return; }
  A.toast = '';
  const cal = t.closest('.cal');
  if (cal && A.tab === TAB_LIBRARY && !A.lib.pop && !A.lib.opt && !A.menu.open && !A.confirm.open) {
    if (libraryPoint(undefined, +cal.dataset.day) === 'done') { render(); return; }
    input(IN.CIRCLE);
    return;
  }
  if (t.closest('.dim') && !t.closest('.hit')) { input(IN.CIRCLE); return; }
  const h = t.closest('.hit');
  if (!h) return;
  const id = +h.dataset.id;
  const point = !A.menu.open && !A.confirm.open && POINT[A.tab];
  if (point && point(id) === 'done') { render(); return; }
  ui.focus = id;
  press(IN.CROSS);
}

const screenEl = () => document.getElementById('stage');
let wheelAt = 0;
function wheel(ev) {
  ev.preventDefault();
  const now = Date.now();
  if (now - wheelAt < 70 || Math.abs(ev.deltaY) < 4) return;
  wheelAt = now;
  input(ev.deltaY > 0 ? IN.DOWN : IN.UP);
}

// ---------------------------------------------------------------------------
// Gamepad (standard mapping), with key repeat for the d-pad and stick

const PAD_BUTTONS = { 0: IN.CROSS, 1: IN.CIRCLE, 2: IN.SQUARE, 3: IN.TRIANGLE, 5: IN.R1, 6: IN.L2, 7: IN.R2, 9: IN.OPTIONS, 12: IN.UP, 13: IN.DOWN, 14: IN.LEFT, 15: IN.RIGHT };
const padState = {};
function pollPads() {
  const pads = navigator.getGamepads ? navigator.getGamepads() : [];
  const now = performance.now();
  for (const p of pads) {
    if (!p) continue;
    const held = {};
    for (const [b, i] of Object.entries(PAD_BUTTONS)) if (p.buttons[b] && p.buttons[b].pressed) held[i] = true;
    const ax = p.axes[0] || 0, ay = p.axes[1] || 0;
    if (ay < -0.6) held[IN.UP] = true;
    if (ay > 0.6) held[IN.DOWN] = true;
    if (ax < -0.6) held[IN.LEFT] = true;
    if (ax > 0.6) held[IN.RIGHT] = true;
    for (const i of Object.values(IN)) {
      const key = p.index + ':' + i, s = padState[key];
      if (held[i]) {
        if (!s) { padState[key] = { next: now + 380 }; input(i); document.body.classList.add('pad'); }
        else if (isDir(i) && now >= s.next) { s.next = now + 110; input(i); }
      } else delete padState[key];
    }
  }
  requestAnimationFrame(pollPads);
}
window.addEventListener('gamepadconnected', (e) => {
  document.getElementById('pad-status').textContent = `Controller connected: ${e.gamepad.id.replace(/\(.*\)/, '').trim() || 'gamepad'}`;
});

// ---------------------------------------------------------------------------
// Fitting the TV into the window

function fit() {
  const tv = document.getElementById('tv'), stage = document.getElementById('stage');
  const w = tv.clientWidth, s = Math.min(w / 1920, (window.innerHeight - 70) / 1080, 1.5);
  const scale = Math.max(0.2, s);
  stage.style.transform = `scale(${scale})`;
  tv.style.height = `${1080 * scale}px`;
  document.getElementById('frame').style.width = `${1920 * scale}px`;
}

// ---------------------------------------------------------------------------
// The demo's own controls, under the TV

function updateSidePanel() {
  const usb = document.getElementById('usb');
  if (usb) usb.checked = !!STORE.usb;
  const list = document.getElementById('files');
  if (!list) return;
  if (!LAST_FILES) {
    list.innerHTML = '<p class="muted">Export something on the Export tab and the files appear here, ready to download. They are the same files sleepless writes to a USB drive.</p>';
    return;
  }
  list.innerHTML = `<p class="muted">USB/${esc(LAST_FILES.folder)}/</p>` + LAST_FILES.files.map((f, i) =>
    `<button class="ctl file" data-file="${i}">${esc(f.name)}</button>`).join('');
}
function download(i) {
  const f = LAST_FILES.files[i];
  const blob = new Blob([f.body], { type: f.name.endsWith('.json') ? 'application/json' : 'text/csv' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = f.name;
  document.body.appendChild(a);
  a.click();
  setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
}

function wirePanel() {
  document.getElementById('usb').addEventListener('change', (e) => {
    STORE.usb = e.target.checked;
    persist();
    notify(STORE.usb ? 'USB storage device connected' : 'USB storage device removed');
    render();
  });
  document.getElementById('sim-start').addEventListener('click', () => {
    const playable = D.games.filter((g) => g.kind === K_GAME && (g.where === W_INTERNAL || g.where === W_EXTERNAL));
    const g = playable[Math.floor(Math.random() * playable.length)];
    if (!A.set.t[ST.NOTIFY]) { notify('(Notify when tracking starts is off, so the PS4 would show nothing)'); return; }
    notify(`sleepless is tracking ${A.set.s[SS.NOTIFY_NAME] === 1 ? g.id : g.name}`);
  });
  document.getElementById('reset').addEventListener('click', () => {
    localStorage.removeItem(STORE_KEY);
    STORE = freshStore();
    LAST_FILES = null;
    initApp();
    updateSidePanel();
    render();
    notify('sleepless is tracking your games until the next restart');
  });
  document.getElementById('files').addEventListener('click', (e) => {
    const b = e.target.closest('[data-file]');
    if (b) download(+b.dataset.file);
  });
  document.querySelectorAll('[data-press]').forEach((b) => b.addEventListener('click', () => input(+b.dataset.press)));
}

// ---------------------------------------------------------------------------

async function boot() {
  STORE = loadStore();
  try {
    await Promise.all(['300', '400', '600', '700'].map((w) => document.fonts.load(`${w} 20px 'Source Sans 3'`)).concat(document.fonts.load("700 20px 'mononoki'"), document.fonts.load("400 20px 'mononoki'")));
  } catch (e) { /* system fonts then */ }
  initApp();
  const stage = screenEl();
  stage.addEventListener('click', clickStage);
  stage.addEventListener('contextmenu', (e) => { e.preventDefault(); input(IN.CIRCLE); });
  stage.addEventListener('wheel', wheel, { passive: false });
  wirePanel();
  updateSidePanel();
  window.addEventListener('resize', fit);
  fit();
  render();
  document.getElementById('loading').remove();
  setTimeout(() => notify('sleepless is tracking your games until the next restart'), 600);
  requestAnimationFrame(pollPads);
  setInterval(() => {
    if (!A.menu.open && !A.confirm.open) render();
  }, 30000);
}
boot();
