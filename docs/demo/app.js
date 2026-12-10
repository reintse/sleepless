// sleepless 1.00 in the browser: the whole interface, its state and the
// controller logic. A port of app/source/ui/app.c and the six screens, so the
// demo moves and behaves like the app on the PS4. Nothing here touches a
// console: starting a game, USB drives and the tracker are simulated.

'use strict';

const IN = { UP: 0, DOWN: 1, LEFT: 2, RIGHT: 3, CROSS: 4, CIRCLE: 5, TRIANGLE: 6, SQUARE: 7, L2: 8, R2: 9, R1: 10, OPTIONS: 11 };
const isDir = (i) => i <= IN.RIGHT;

const TAB_NAMES = ['Library', 'Activity', 'Trophies', 'Storage', 'Export', 'Settings'];
const TAB_LIBRARY = 0, TAB_ACTIVITY = 1, TAB_TROPHIES = 2, TAB_STORAGE = 3, TAB_EXPORT = 4, TAB_SETTINGS = 5;
const ID_TAB0 = 1, ID_USER = 10, ID_MENU0 = 9000, ID_CONFIRM_CANCEL = 9100, ID_CONFIRM_OK = 9101;

const ST = { PER_USER: 0, GOLDHEN: 1, HIDE_SYS: 2, MOTION: 3, RETRO: 4, LOG: 5, ICONS: 6, HIDE_TOOLS: 7, NOTIFY: 8, DIAG: 9, REGION: 10 };
const SS = { MIN_LEN: 0, START: 1, CLOCK: 2, WEEK: 3, TARGET: 4, NOTIFY_NAME: 5, AUTO_BACKUP: 6 };
const TOGGLE_DEFAULT = [1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1];
const SELECT_DEFAULT = [1, 0, 0, 0, 0, 0, 0];
const MIN_SECS = [0, 60, 120, 300];
const CONFIRM = { DELETE_SESSION: 1, DELETE_GAME: 2, DELETE_ALL: 3, RESTORE: 4, MERGE: 5 };
const VERSION = '1.00';
const STORE_KEY = 'sleepless-demo-v1';

let D;          // the data, as read from the (example) console
let A;          // the app's state, like sl_app
let STORE;      // what /data/sleepless and the USB drive hold, kept in localStorage

// ---------------------------------------------------------------------------
// Saved state

function freshStore() {
  return {
    t: TOGGLE_DEFAULT.slice(), s: SELECT_DEFAULT.slice(), profileUser: -1, librarySort: 0, activityShow: 0,
    storageChart: 0, exportTarget: [1, 0, 0, 1], exportOpt: [1, 1, 0, 1], edits: emptyEdits(),
    lastExport: 0, lastBackup: 0, usb: true, usbFolders: [], backups: [],
  };
}
function loadStore() {
  try {
    const s = JSON.parse(localStorage.getItem(STORE_KEY) || 'null');
    if (s && s.t && s.edits) return Object.assign(freshStore(), s);
  } catch (e) { /* a fresh start */ }
  return freshStore();
}
function persist() {
  try { localStorage.setItem(STORE_KEY, JSON.stringify(STORE)); } catch (e) { /* private browsing */ }
}

function saveSettings() {
  STORE.t = A.set.t.slice();
  STORE.s = A.set.s.slice();
  STORE.profileUser = A.profile < D.users.length ? D.users[A.profile].id : 0;
  STORE.librarySort = A.lib.sort;
  STORE.activityShow = A.act.type;
  STORE.storageChart = A.sto.chart;
  STORE.exportTarget = A.exp.target.slice();
  STORE.exportOpt = A.exp.opt.slice();
  persist();
}

function readData() {
  D = loadData(STORE.edits, { minSecs: MIN_SECS[A ? A.set.s[SS.MIN_LEN] : STORE.s[SS.MIN_LEN]], useGoldhen: A ? A.set.t[ST.GOLDHEN] : STORE.t[ST.GOLDHEN] });
}

function profileOk(p) {
  const all = profileAll(D);
  return p === all || (A.set.t[ST.PER_USER] && p >= 0 && p < all);
}

function initApp() {
  A = {
    tab: 0, profile: 0, menu: { open: 0 }, confirm: { open: 0 }, toast: '', tabFocus: [0, 0, 0, 0, 0, 0],
    lib: { sel: -1, filter: 0, sort: 0, hi: SL_DAYS - 1, calOn: 0, range: 14, pop: 0, opt: 0, t3: 0, t4: 0, graph: 0, scroll: 0, sesScroll: 0, returnFocus: 0 },
    act: { type: 0, graph: 0, scroll: 0 },
    tro: { sel: 0, scroll: 0, show: 0, listScroll: 0, graph: 0, pop: 0, range: 14, returnFocus: 0 },
    sto: { drive: 0, chart: 0 },
    exp: { target: [0, 0, 0, 0], opt: [0, 0, 0, 0], done: 0, result: '', files: [] },
    set: { cat: 0, note: '', scroll: 0, t: STORE.t.slice(), s: STORE.s.slice(), list: 0, listScroll: 0, listReturn: 0 },
  };
  readData();
  A.tab = A.set.s[SS.START];
  A.profile = 0;   // User1 opened sleepless
  if (STORE.profileUser !== -1) {
    A.profile = D.users.length;
    D.users.forEach((u, i) => { if (u.id === STORE.profileUser) A.profile = i; });
  }
  A.lib.sort = STORE.librarySort % 3;
  A.act.type = STORE.activityShow % 5;
  A.sto.chart = STORE.storageChart % 4;
  A.exp.target = STORE.exportTarget.slice();
  A.exp.opt = STORE.exportOpt.slice();
  A.exp.opt[3] = A.set.t[ST.LOG];
  if (!profileOk(A.profile)) A.profile = profileAll(D);
  ui.focus = ID_TAB0 + A.tab;
}

// Reads the console again, keeping the selected game and user.
function reload() {
  const sel = A.lib.sel >= 0 && A.lib.sel < D.games.length ? D.games[A.lib.sel].id : '';
  const user = A.profile < D.users.length ? D.users[A.profile].id : 0;
  readData();
  A.lib.sel = sel ? D.games.findIndex((g) => g.id === sel) : -1;
  A.profile = D.users.length;
  D.users.forEach((u, i) => { if (u.id === user && user) A.profile = i; });
  if (!profileOk(A.profile)) A.profile = profileAll(D);
}
function saveEdits() { persist(); }

function toast(s) { A.toast = s; }
function appClock(t) { return clockLabel(t, A.set.s[SS.CLOCK] === 1); }

// OPTIONS or "Start game". On the PS4 this closes sleepless and starts the game.
function startGame(gi) {
  if (gi < 0 || gi >= D.games.length) return 0;
  const g = D.games[gi];
  if (g.where === W_UNINSTALLED) { toast(`${g.name} is not installed.`); return 0; }
  if (g.where === W_RETROARCH) { toast(`Open RetroArch to play ${g.name}.`); return 0; }
  showLaunch(g);
  return 1;
}

// ---------------------------------------------------------------------------
// Top bar, menus, confirmations, messages

const AVATARS = ['#2d5bb0', '#5a3d8f', '#2f6b5a', '#7a4a2a'];

function drawTopBar() {
  box(59, 53, 7, 17, 3, C.LOGO_DIM);
  box(69, 43, 7, 27, 3, C.LOGO_BRIGHT);
  box(79, 49, 7, 21, 3, C.LOGO_DIM);
  text('LOGO', 28, 102, 36, 'L', C.TEXT, 'sleepless');
  let x = 276;
  TAB_NAMES.forEach((name, i) => {
    const active = i === A.tab, focus = isFocus(ID_TAB0 + i), f = active ? 'S' : 'R';
    const w = textWidth(f, 17, name) + 44;
    let fg = C.TEXT_SOFT;
    if (active) { box(x, 34, w, 44, 22, C.TAB_ACTIVE_BG); fg = C.TEXT_ON_LIGHT; }
    else if (focus) { box(x, 34, w, 44, 22, C.HINT_DISC); fg = C.TEXT_BRIGHT; }
    if (focus) focusRing(x - 3, 31, w + 6, 50, 25);
    text(f, 17, x + 22, 45, 'L', fg, name);
    hit(ID_TAB0 + i, x, 34, w, 44);
    x += w + 6;
  });
  const now = new Date(nowMs());
  const h = now.getHours(), m = now.getMinutes();
  const clock = A.set.s[SS.CLOCK] === 1 ? `${(h + 11) % 12 + 1}:${pad2(m)} ${h < 12 ? 'AM' : 'PM'}` : `${pad2(h)}:${pad2(m)}`;
  const cw = text('L', 22, 1864, 39, 'R', C.TEXT, clock);
  const pw = 144, px = 1864 - cw - 20 - pw;
  box(px, 31, pw, 50, 25, C.PANEL, `border:1px solid ${C.PANEL_BORDER}`);
  if (isFocus(ID_USER)) focusAround(px, 31, pw, 50, 25);
  const all = A.profile >= profileAll(D);
  box(px + 7, 38, 36, 36, 18, all ? '#2a3a5c' : AVATARS[A.profile % 4]);
  text('B', all ? 13 : 17, px + 25, all ? 47 : 44, 'C', C.TEXT_BRIGHT, profileInitials(D, A.profile));
  textFit('R', 17, px + 53, 44, 62, C.TEXT, profileName(D, A.profile));
  chevron(px + 120.5, 53.8);
  hit(ID_USER, px, 31, pw, 50);
}

function menuOpen(owner, opts, selected) {
  const h = hitOf(owner);
  A.menu = { open: 1, owner, opts: opts.slice(), selected, x: h ? h.x : 800, y: h ? h.y + h.h + 6 : 400, w: h ? h.w : 200, returnFocus: ui.focus };
  ui.focus = ID_MENU0 + selected;
}
function drawMenu() {
  const m = A.menu;
  let widest = 0;
  for (const o of m.opts) widest = Math.max(widest, textWidth('S', 17, o));
  const w = Math.max(m.w, widest + 76), h = 12 + m.opts.length * 46;
  let x = m.x, y = m.y;
  if (x + w > 1896) x = 1896 - w;
  if (y + h > 1020) y = m.y - h - 60;
  resetHits();
  box(x, y, w, h, 18, '#0b1730', `border:1px solid ${C.DOT_IDLE};box-shadow:0 16px 40px rgba(0,0,0,.43)`);
  m.opts.forEach((o, i) => {
    const iy = y + 6 + i * 46, id = ID_MENU0 + i, focus = isFocus(id);
    if (focus) { box(x + 6, iy, w - 12, 46, 13, C.ROW_SELECTED); focusRing(x + 6, iy, w - 12, 46, 13); }
    if (i === m.selected) tick(x + 18, iy + 15, 16, C.FOCUS);
    text(i === m.selected ? 'S' : 'R', 17, x + 44, iy + 11, 'L', focus ? C.TEXT_BRIGHT : C.TEXT, o);
    hit(id, x + 6, iy, w - 12, 46);
  });
}
function menuPick(index) {
  const owner = A.menu.owner;
  A.menu.open = 0;
  if (owner === ID_USER) {
    let k = 0;
    for (let p = 0; p <= profileAll(D); p++) if (profileOk(p) && k++ === index) A.profile = p;
    A.tro.sel = A.tro.scroll = A.tro.listScroll = 0;
    saveSettings();
    return;
  }
  [libraryPick, activityPick, trophiesPick, null, null, settingsPick][A.tab]?.(owner, index);
}

function confirmOpen(action, arg, title, body, button) {
  A.confirm = { open: 1, action, arg, argTime: 0, title, text: body, button, returnFocus: ui.focus };
  ui.focus = ID_CONFIRM_CANCEL;   // the safe choice first
}
function drawConfirm() {
  const k = A.confirm, w = 900, h = 330, x = 510, y = 375;
  resetHits('rgba(3,8,20,.78)');
  box(x, y, w, h, 32, C.PANEL, `border:1px solid ${C.DOT_IDLE};box-shadow:0 30px 80px rgba(0,0,0,.5)`);
  textFit('L', 30, x + 41, y + 30, w - 82, C.TEXT, k.title);
  textWrap('R', 17, x + 41, y + 92, w - 82, 25, C.TEXT_SOFT, k.text);
  const by = y + h - 86;
  let right = x + w - 41;
  [[ID_CONFIRM_OK, k.button, 1], [ID_CONFIRM_CANCEL, 'Cancel', 0]].forEach(([id, label, danger]) => {
    const bw = textWidth('S', 17, label) + 56, bx = right - bw;
    box(bx, by, bw, 50, 25, danger ? C.DANGER_BG : C.RAISED, `border:1px solid ${danger ? C.DANGER_EDGE : C.RAISED_BORDER}`);
    if (isFocus(id)) focusAround(bx, by, bw, 50, 25);
    text('S', 17, bx + 28, by + 13, 'L', danger ? C.DANGER_FG : C.TEXT, label);
    hit(id, bx, by, bw, 50);
    right = bx - 14;
  });
}
function confirmed() {
  const k = A.confirm;
  A.confirm = { open: 0 };
  ui.focus = k.returnFocus;
  if (k.action === CONFIRM.DELETE_ALL || k.action === CONFIRM.RESTORE) settingsConfirmed(k.action);
  else libraryConfirmed(k.action, k.arg, k.argTime);
}

function drawToast() {
  if (!A.toast) return;
  const w = Math.min(1100, textWidth('R', 16, A.toast) + 40), x = 1864 - w, y = 1020;
  box(x, y, w, 44, 22, '#1c3462', `border:1px solid ${C.RAISED_BORDER}`);
  textFit('R', 16, x + 20, y + 11, w - 40, C.TEXT, A.toast);
}

const HINT_KEYS = { cross: IN.CROSS, circle: IN.CIRCLE, triangle: IN.TRIANGLE, square: IN.SQUARE, r1: IN.R1, options: IN.OPTIONS };
function hints(list) {
  let x = 56;
  for (const [g, label] of list) {
    glyph(g, x, 1033);
    const gw = g === 'r1' || g === 'options' ? 38 : 30;
    const w = text('R', 15, x + gw, 1034, 'L', C.TEXT_SOFT, label);
    out(`<div class="hint" data-key="${HINT_KEYS[g]}" style="left:${x - 4}px;top:1028px;width:${gw + w + 8}px;height:32px"></div>`);
    x += gw + w + 28;
  }
}

function drawBackground() {
  if (!A.set.t[ST.MOTION]) return;
  svg(0, 0, 1920, 1080, '0 0 1920 1080',
    '<path d="M0 760 C 380 640, 760 900, 1180 760 S 1760 640, 1920 720" stroke="#2a4f9a" stroke-opacity=".35" stroke-width="2"/>' +
    '<path d="M0 800 C 420 700, 820 940, 1220 800 S 1780 690, 1920 770" stroke="#2a4f9a" stroke-opacity=".22" stroke-width="1.5"/>' +
    '<path d="M0 850 C 460 770, 860 990, 1260 850 S 1800 760, 1920 830" stroke="#3d6cc0" stroke-opacity=".14" stroke-width="1"/>');
}

// ---------------------------------------------------------------------------
// Drawing a frame and moving the highlight

function drawFrame() {
  ui.html = [];
  ui.hits = [];
  drawBackground();
  drawTopBar();
  [libraryDraw, activityDraw, trophiesDraw, storageDraw, exportDraw, settingsDraw][A.tab]();
  if (A.menu.open) drawMenu();
  if (A.confirm.open) drawConfirm();
  else drawToast();
}

function render() {
  drawFrame();
  // Like sl_ui_settle: the highlight never points at nothing.
  if (!hasHit(ui.focus)) {
    ui.focus = hasHit(ID_TAB0 + A.tab) ? ID_TAB0 + A.tab : ui.hits.length ? ui.hits[0].id : ui.focus;
    drawFrame();
  }
  document.getElementById('screen').innerHTML = ui.html.join('');
}

function uiMove(dir) {
  const cur = hitOf(ui.focus);
  if (!cur) {
    if (!ui.hits.length) return 0;
    ui.focus = ui.hits[0].id;
    return 1;
  }
  const ccx = cur.x + cur.w / 2, ccy = cur.y + cur.h / 2;
  let best = null, bestScore = 1e30;
  for (const h of ui.hits) {
    if (h.id === cur.id) continue;
    const hcx = h.x + h.w / 2, hcy = h.y + h.h / 2;
    let gap, cross;
    if (dir === IN.DOWN || dir === IN.UP) {
      if (dir === IN.DOWN ? hcy <= ccy + 1 : hcy >= ccy - 1) continue;
      gap = dir === IN.DOWN ? h.y - (cur.y + cur.h) : cur.y - (h.y + h.h);
      const ov = Math.min(cur.x + cur.w, h.x + h.w) - Math.max(cur.x, h.x);
      cross = ov > 0 ? 0 : Math.abs(hcx - ccx);
    } else {
      if (dir === IN.RIGHT ? hcx <= ccx + 1 : hcx >= ccx - 1) continue;
      gap = dir === IN.RIGHT ? h.x - (cur.x + cur.w) : cur.x - (h.x + h.w);
      const ov = Math.min(cur.y + cur.h, h.y + h.h) - Math.max(cur.y, h.y);
      cross = ov > 0 ? 0 : Math.abs(hcy - ccy);
    }
    if (gap < -8) gap = Math.abs(gap) * 4;
    const score = (gap > 0 ? gap : 0) + cross * 3;
    if (score < bestScore) { bestScore = score; best = h; }
  }
  if (!best) return 0;
  ui.focus = best.id;
  return 1;
}

function switchTab(tab, keepOnTab) {
  if (tab < 0 || tab >= 6 || tab === A.tab) return;
  A.tabFocus[A.tab] = ui.focus;
  A.tab = tab;
  ui.focus = keepOnTab ? ID_TAB0 + tab : A.tabFocus[tab] || ID_TAB0 + tab;
}

function appInput(i) {
  if (A.confirm.open) {
    if (i === IN.CIRCLE || (i === IN.CROSS && ui.focus === ID_CONFIRM_CANCEL)) { ui.focus = A.confirm.returnFocus; A.confirm = { open: 0 }; }
    else if (i === IN.CROSS && ui.focus === ID_CONFIRM_OK) confirmed();
    else if (isDir(i)) uiMove(i);
    return;
  }
  if (A.menu.open) {
    if (i === IN.CIRCLE) { A.menu.open = 0; ui.focus = A.menu.returnFocus; return; }
    if (i === IN.CROSS && ui.focus >= ID_MENU0 && ui.focus < ID_MENU0 + A.menu.opts.length) {
      const idx = ui.focus - ID_MENU0;
      ui.focus = A.menu.returnFocus;
      menuPick(idx);
      return;
    }
    if (i === IN.UP || i === IN.DOWN) uiMove(i);
    return;
  }
  const screen = [libraryInput, activityInput, trophiesInput, storageInput, exportInput, settingsInput][A.tab];
  if (screen(i)) return;
  switch (i) {
    case IN.UP: case IN.DOWN: case IN.LEFT: case IN.RIGHT: uiMove(i); return;
    case IN.L2: switchTab((A.tab + 5) % 6, 0); return;
    case IN.R2: switchTab((A.tab + 1) % 6, 0); return;
    case IN.CROSS:
      if (ui.focus >= ID_TAB0 && ui.focus < ID_TAB0 + 6) { switchTab(ui.focus - ID_TAB0, 1); return; }
      if (ui.focus === ID_USER) {
        const names = [];
        let cur = 0;
        for (let p = 0; p <= profileAll(D); p++) if (profileOk(p)) { if (p === A.profile) cur = names.length; names.push(profileName(D, p)); }
        menuOpen(ID_USER, names, cur);
      }
      return;
    case IN.CIRCLE:
      if (ui.focus !== ID_TAB0 + A.tab) ui.focus = ID_TAB0 + A.tab;
      return;
    default:
  }
}

function press(i) {
  A.toast = '';   // a message stays until the next button press
  appInput(i);
  render();
}
