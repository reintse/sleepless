// Settings tab: seven categories, their switches, lists of choices, buttons
// and values, and the panels for the system apps, homebrew tools and merged
// games. Port of settings.c.

'use strict';

const SET_ID = { CAT0: 100, ROW0: 200, LIST_CLOSE: 590, LIST0: 600 };
const LIST_VISIBLE = 10;
const R_TOGGLE = 0, R_SELECT = 1, R_ACTION = 2, R_INFO = 3;
const ACT = { SCAN: 1, BACKUP: 2, RESTORE: 3, UNHIDE: 4, DELETE_ONE: 5, DELETE_ALL: 6, RELOAD: 7, LIST_SYS: 8, LIST_TOOLS: 9, MERGED: 10 };
const SET_OPTS = {
  [SS.MIN_LEN]: ['Off', '1 minute', '2 minutes', '5 minutes'],
  [SS.START]: ['Library', 'Activity', 'Trophies', 'Storage'],
  [SS.CLOCK]: ['24-hour', '12-hour'],
  [SS.WEEK]: ['Monday', 'Sunday'],
  [SS.TARGET]: ['Backloggd', 'HowLongToBeat', 'Playnite'],
  [SS.NOTIFY_NAME]: ['Game name', 'Title ID'],
  [SS.AUTO_BACKUP]: ['Off', 'Daily', 'Weekly', 'Every 2 weeks', 'Monthly', 'Every 3 months'],
};
const CATS = [
  ['Tracking', 'What counts as play'], ['Display', 'Names, dates and looks'], ['RetroArch', 'Playtime from RetroArch'],
  ['Export', 'USB export defaults'], ['Background tracker', 'The part that watches games'], ['Data', 'Backups and clean-up'],
  ['About', 'Console and app info'],
];
const PAGE_LOADED = Date.now();

const TOG = (key, label, desc) => ({ kind: R_TOGGLE, key, label, desc });
const SEL = (key, label, desc) => ({ kind: R_SELECT, key, label, desc });
const ACTN = (key, label, desc, value, danger) => ({ kind: R_ACTION, key, label, desc, value, danger });
const INF = (label, desc, value) => ({ kind: R_INFO, label, desc, value });

function merges() { return Object.entries(STORE.edits.merges); }

function settingsRows(cat) {
  const nsys = D.games.filter((g) => g.kind === K_SYSTEM).length, ntool = D.games.filter((g) => g.kind === K_TOOL).length;
  const hidden = D.games.filter((g) => g.hidden).length, nmerge = merges().length;
  const installed = D.games.filter((g) => g.where === W_INTERNAL || g.where === W_EXTERNAL).length;
  const up = Math.floor((Date.now() - PAGE_LOADED) / 1000) + 3 * 3600 + 17 * 60;
  const rows = [
    [
      TOG(ST.PER_USER, 'Track each user separately', 'Keep playtime apart for every PS4 user'),
      SEL(SS.MIN_LEN, 'Ignore short sessions', 'Leave out launches shorter than this'),
      TOG(ST.NOTIFY, 'Notify when tracking starts', 'Shows "sleepless is tracking" when a game opens'),
      SEL(SS.NOTIFY_NAME, 'Name in the notification', "The game's name, or its title ID like CUSA12345"),
      TOG(ST.GOLDHEN, "Show GoldHEN's older playtime", 'Off: only time the sleepless tracker recorded is shown anywhere'),
      TOG(ST.HIDE_SYS, 'Hide system apps', 'Leave stock apps like Media Player out of the Library'),
      ACTN(ACT.LIST_SYS, 'System apps list', 'Choose which apps count as stock system apps', `Edit (${nsys})`),
      TOG(ST.HIDE_TOOLS, 'Hide homebrew tools', 'Leave tools like Apollo or PS4-Xplorer out of the Library'),
      ACTN(ACT.LIST_TOOLS, 'Homebrew tools list', 'Add tools here as you install them', `Edit (${ntool})`),
    ],
    [
      INF('Console name', 'Taken from the PS4 system settings', D.console_name),
      SEL(SS.START, 'Start on', 'The tab that opens first'),
      SEL(SS.CLOCK, 'Time format', 'Used for times and dates'),
      SEL(SS.WEEK, 'Weeks start on', 'For the play calendar'),
      TOG(ST.MOTION, 'Background waves', 'Turn off for a plainer, darker screen'),
      TOG(ST.ICONS, 'Game icons', "Show each game's cover (or its initials) next to it in lists"),
      TOG(ST.REGION, 'Show game region', 'Adds the region (Europe, US, Japan...) to the title ID in game details'),
    ],
    [
      TOG(ST.RETRO, 'Include RetroArch games', "Read playtime from RetroArch's runtime logs"),
      INF('Runtime logs', 'In RetroArch: Settings, Saving, "Save Runtime Log (Per Core)"', D.retroarch_logs ? `Found ${D.retroarch_logs} ${plural(D.retroarch_logs, 'game', 'games')}` : 'None found'),
      ACTN(ACT.SCAN, 'Scan now', "Read RetroArch's logs and everything else again", 'Scan'),
    ],
    [
      SEL(SS.TARGET, 'First choice', 'Picks this site on the Export tab'),
      TOG(ST.LOG, 'Include every play session', 'Adds a sessions.csv file to each export'),
      INF('Folder on the USB drive', 'A new dated folder for each export', 'sleepless/date'),
    ],
    [
      INF('Status', 'Records when games start and stop', `Running · checked in ${8 + Math.floor((Date.now() / 1000) % 10)} s ago`),
      INF('How it starts', 'It runs until the console restarts or turns off', 'Open sleepless once after each restart'),
      ACTN(ACT.RELOAD, 'Read the console again', 'Picks up games played since sleepless was opened', 'Refresh'),
    ],
    [
      ACTN(ACT.BACKUP, 'Back up to USB', "Copies sleepless's files to USB/sleepless/date-backup", 'Back up'),
      { kind: R_SELECT, key: SS.AUTO_BACKUP, label: 'Automatic USB backups', desc: STORE.lastBackup ? `Made when sleepless opens · last backup ${dateLabel(STORE.lastBackup)}` : 'Made when sleepless opens and a USB drive is plugged in' },
      ACTN(ACT.RESTORE, 'Restore from USB', 'Brings back the newest backup or full export', 'Restore'),
      hidden ? ACTN(ACT.UNHIDE, 'Hidden games', 'Games you hid from the Library', `Show ${hidden}`) : INF('Hidden games', 'Games you hid from the Library', 'None'),
      nmerge ? ACTN(ACT.MERGED, 'Merged games', 'Duplicates you merged in the Library. Press to undo one.', `Undo (${nmerge})`) : INF('Merged games', 'Duplicates you merged in the Library. Press to undo one.', 'None'),
      ACTN(ACT.DELETE_ONE, "Delete one game's history", 'Pick the game in the Library, then Triangle', 'Choose game', 1),
      TOG(ST.DIAG, 'Save diagnostics on start', 'Copies a report to a USB drive each time sleepless opens'),
      ACTN(ACT.DELETE_ALL, 'Delete all history', 'Remove all tracked playtime for every user', 'Delete all', 1),
    ],
    [
      INF('Console name', null, D.console_name),
      INF('System software', null, D.firmware),
      INF('Southbridge', null, 'Belize (CXD90046GG)'),
      INF('IP address', null, '192.168.1.42'),
      INF('MAC address (connection in use)', null, '70:9E:29:4B:12:C7'),
      INF('Connection', null, 'Wi-Fi (Living room, 5 GHz)'),
      INF('CPU temperature', null, `${52 + Math.floor((Date.now() / 60000) % 3)} °C`),
      INF('Time since the console started', null, `${Math.floor(up / 3600)} h ${Math.floor(up / 60) % 60} min`),
      INF('Homebrew enabler', null, `GoldHEN · ${D.goldhen_titles} games with play stats`),
      INF('sleepless', `${installed} titles · ${D.sessions.length} sessions · ${D.trophy_sets.length} trophy sets · ${D.users.length} users`,
        `Version ${VERSION} · ${D.tracking_since ? 'tracking since ' + dateLabel(D.tracking_since) : 'nothing tracked yet'}`),
    ],
  ];
  return rows[cat];
}
const rowH = (r) => (r.desc ? 76 : 55);
const ROWS_TOP_S = 295, ROWS_BOT_S = 990;

function actionButton(id, right, y, label, danger, noFocus) {
  const w = textWidth('S', 16, label) + 42, x = right - w, h = 44;
  box(x, y, w, h, h / 2, danger ? C.DANGER_BG : C.RAISED, `border:1px solid ${danger ? C.DANGER_EDGE : C.RAISED_BORDER}`);
  if (isFocus(id) && !noFocus) focusAround(x, y, w, h, h / 2);
  text('S', 16, x + 21, y + 11, 'L', danger ? C.DANGER_FG : C.TEXT, label);
  hit(id, x, y, w, h);
}

function scrollFor(rows) {
  const f = ui.focus - SET_ID.ROW0;
  if (f < 0 || f >= rows.length) return 0;
  let y = ROWS_TOP_S, bottom = 0;
  rows.forEach((r, i) => { if (i === f) bottom = y + rowH(r); y += rowH(r) + 10; });
  const last = y - 10;
  if (A.set.note && f === rows.length - 1) bottom = Math.max(last + 10, 942) + 45;
  return bottom > ROWS_BOT_S ? bottom - ROWS_BOT_S : 0;
}

// --- System apps / homebrew tools / merged games panels

function buildCands(list) {
  const grp = (g) => (list === 1 ? (g.kind_default === K_SYSTEM ? 0 : 1) : (g.homebrew ? 0 : 1));
  return D.games.map((g, i) => i).filter((i) => {
    const g = D.games[i];
    if (g.where === W_UNINSTALLED || g.where === W_RETROARCH || g.hidden) return false;
    return g.kind !== (list === 1 ? K_TOOL : K_SYSTEM);
  }).sort((a, b) => {
    const x = D.games[a], y = D.games[b];
    return grp(x) - grp(y) || (x.name < y.name ? -1 : x.name > y.name ? 1 : 0) || x.id.localeCompare(y.id);
  });
}
function titleName(id) {
  const base = buildBase(0).games.find((g) => g.id === id);
  return base ? base.name : id;
}
function mergeNames(k) {
  const [fromId, intoId] = merges()[k], into = D.games.find((g) => g.id === intoId);
  return { from: titleName(fromId), fromId, into: into ? into.name : titleName(intoId) };
}

function listPanel(kicker, title, body) {
  resetHits('rgba(3,8,20,.55)');
  box(1260, 0, 660, 1080, 0, '#0b1730', 'box-shadow:0 0 80px rgba(0,0,0,.45)');
  text('R', 16, 1300, 48, 'L', C.TEXT_MUTED, kicker);
  text('L', 32, 1300, 74, 'L', C.TEXT, title);
  textWrap('R', 15, 1300, 130, 580, 21, C.TEXT_MUTED, body);
}

function drawListPanel() {
  const list = A.set.list;
  if (list === 3) {
    const m = merges(), n = m.length;
    A.set.listScroll = Math.max(0, Math.min(A.set.listScroll, n - LIST_VISIBLE));
    listPanel('Data', 'Merged games', 'Each duplicate counts as part of the game it was merged into. Press Cross to undo a merge: the duplicate comes back with its own sessions.');
    for (let i = A.set.listScroll, row = 0; i < n && row < LIST_VISIBLE; i++, row++) {
      const y = 196 + row * 78, id = SET_ID.LIST0 + row, nm = mergeNames(i);
      if (isFocus(id)) { box(1290, y, 600, 70, 16, C.RAISED); focusRing(1290, y, 600, 70, 16); }
      textFit('S', 18, 1310, y + 11, 560, C.TEXT, nm.into);
      textFit('R', 14, 1310, y + 40, 560, C.TEXT_MUTED, nm.from === nm.fromId ? `Merged in: ${nm.from}` : `Merged in: ${nm.from} (${nm.fromId})`);
      hit(id, 1290, y, 600, 70);
    }
    if (!n) text('R', 17, 1300, 200, 'L', C.TEXT_MUTED, 'No merged games.');
    listScrollNote(A.set.listScroll, n, LIST_VISIBLE, 1890);
    chipW(SET_ID.LIST_CLOSE, 1290, 992, 105, 40, 'circle', 'Close', 16);
    return;
  }
  const inKind = list === 1 ? K_SYSTEM : K_TOOL, c = buildCands(list), n = c.length;
  A.set.listScroll = Math.max(0, Math.min(A.set.listScroll, n - LIST_VISIBLE));
  listPanel('Filters', list === 1 ? 'System apps' : 'Homebrew tools', list === 1
    ? 'Ticked apps are hidden by "Hide system apps" and left out of exports. Press Cross to add or remove one.'
    : 'Ticked apps are hidden by "Hide tools" and left out of exports. Add new tools here after you install them. Press Cross to add or remove one.');
  for (let i = A.set.listScroll, row = 0; i < n && row < LIST_VISIBLE; i++, row++) {
    const g = D.games[c[i]], y = 196 + row * 78, id = SET_ID.LIST0 + row, on = g.kind === inKind;
    if (isFocus(id)) { box(1290, y, 600, 70, 16, C.RAISED); focusRing(1290, y, 600, 70, 16); }
    if (on) { box(1306, y + 21, 28, 28, 9, C.FOCUS); tick(1312, y + 27, 16, C.TEXT_ON_LIGHT); }
    else strokeBox(1306, y + 21, 28, 28, 9, 2, C.R1_BORDER);
    let tx = 1348;
    if (A.set.t[ST.ICONS]) { gameIcon(g, 1348, y + 13, 44, 12, 16); tx = 1404; }
    textFit('S', 18, tx, y + 11, 1870 - tx, C.TEXT, g.name);
    textFit('R', 14, tx, y + 40, 1870 - tx, C.TEXT_MUTED, `${g.id}${g.kind !== g.kind_default ? ' · changed by you' : ''}`);
    hit(id, 1290, y, 600, 70);
  }
  if (!n) text('R', 17, 1300, 200, 'L', C.TEXT_MUTED, 'No installed apps to show.');
  listScrollNote(A.set.listScroll, n, LIST_VISIBLE, 1890);
  chipW(SET_ID.LIST_CLOSE, 1290, 992, 105, 40, 'circle', 'Close', 16);
}

function listInput(i) {
  const isMerge = A.set.list === 3, c = isMerge ? null : buildCands(A.set.list), n = isMerge ? merges().length : c.length, f = ui.focus;
  if (i === IN.CIRCLE || i === IN.TRIANGLE || (i === IN.CROSS && f === SET_ID.LIST_CLOSE)) { A.set.list = 0; ui.focus = A.set.listReturn; return 1; }
  if (f >= SET_ID.LIST0 && f < SET_ID.LIST0 + LIST_VISIBLE) {
    const k = A.set.listScroll + f - SET_ID.LIST0;
    if (i === IN.OPTIONS) { if (!isMerge && k < n) startGame(c[k]); return 1; }
    if (i === IN.DOWN) {
      if (k + 1 >= n) ui.focus = SET_ID.LIST_CLOSE;
      else if (f - SET_ID.LIST0 + 1 >= LIST_VISIBLE) A.set.listScroll++;
      else ui.focus = f + 1;
      return 1;
    }
    if (i === IN.UP) {
      if (f > SET_ID.LIST0) ui.focus = f - 1; else if (A.set.listScroll > 0) A.set.listScroll--;
      return 1;
    }
    if (i === IN.CROSS && k < n && isMerge) {
      const nm = mergeNames(k);
      delete STORE.edits.merges[nm.fromId];
      saveEdits();
      reload();
      A.set.note = `${nm.from} is a separate game again.`;
      if (!merges().length) { A.set.list = 0; ui.focus = firstControl(); }
      else if (k >= n - 1 && f > SET_ID.LIST0) ui.focus = f - 1;
      return 1;
    }
    if (i === IN.CROSS && k < n) {
      const g = D.games[c[k]], inKind = A.set.list === 1 ? K_SYSTEM : K_TOOL;
      const next = g.kind !== inKind ? inKind : g.kind_default !== inKind ? g.kind_default : K_GAME;
      STORE.edits.kind[g.id] = next;
      g.kind = next;
      saveEdits();
      return 1;
    }
    return 1;
  }
  if (f === SET_ID.LIST_CLOSE) {
    if (i === IN.UP && n) ui.focus = SET_ID.LIST0 + Math.min(n - 1 - A.set.listScroll, LIST_VISIBLE - 1);
    return 1;
  }
  ui.focus = n ? SET_ID.LIST0 : SET_ID.LIST_CLOSE;
  return 1;
}

// ---------------------------------------------------------------------------

function settingsDraw() {
  pageTitle('Settings', 'How sleepless tracks and shows your play');
  panel(56, 213, 410, 797);
  CATS.forEach(([name, sub], i) => {
    const y = 228 + 81 * i;
    if (i === A.set.cat) {
      box(71, y, 380, 75, 18, C.ROW_SELECTED);
      if (isFocus(SET_ID.CAT0 + i)) focusRing(71, y, 380, 75, 18); else strokeBox(71, y, 380, 75, 18, 2, C.SELECTED_EDGE);
    }
    text('S', 18, 91, y + 13, 'L', C.TEXT, name);
    text('R', 14, 91, y + 41, 'L', C.TEXT_MUTED, sub);
    hit(SET_ID.CAT0 + i, 71, y, 380, 75);
  });
  panel(486, 213, 1378, 797);
  text('L', 30, 517, 232, 'L', C.TEXT, CATS[A.set.cat][0]);
  const rows = settingsRows(A.set.cat);
  A.set.scroll = scrollFor(rows);
  const clipTop = A.set.scroll ? 285 : 214;
  out(`<div class="clip" style="left:487px;top:${clipTop}px;width:1376px;height:${A.set.scroll ? 715 : 795}px"><div style="position:absolute;left:-487px;top:${-clipTop}px">`);
  let y = ROWS_TOP_S - A.set.scroll;
  rows.forEach((w, i) => {
    const h = rowH(w), id = SET_ID.ROW0 + i, rowFocus = ui.focus === id;
    box(517, y, 1316, h, 18, C.ROW);
    text('S', 18, 535, y + 13, 'L', C.TEXT, w.label);
    if (w.desc) text('R', 15, 535, y + 41, 'L', C.TEXT_MUTED, w.desc);
    if (w.kind === R_TOGGLE) toggle(id, 1751, y + (h - 36) / 2, A.set.t[w.key], true);
    else if (w.kind === R_SELECT) {
      const o = SET_OPTS[w.key], v = o[A.set.s[w.key] < o.length ? A.set.s[w.key] : 0], sw = textWidth('S', 16, v) + 62;
      select(id, 1815 - sw, y + (h - 46) / 2, sw, 46, null, v, true);
    } else if (w.kind === R_ACTION) actionButton(id, 1815, y + (h - 44) / 2, w.value, w.danger, true);
    else text('R', 17, 1815, y + (h - 24) / 2, 'R', C.TEXT, w.value || '');
    if (rowFocus) focusRing(517, y, 1316, h, 18);
    // The whole row is clickable, like moving onto it with the d-pad.
    if (w.kind !== R_INFO) out(`<div class="hit" data-id="${id}" style="left:517px;top:${y}px;width:1316px;height:${h}px"></div>`);
    y += h + 10;
  });
  if (A.set.note && Math.max(y, 942 - A.set.scroll) + 45 > ROWS_BOT_S + 10) { toast(A.set.note); A.set.note = ''; }
  if (A.set.note) {
    const ny = Math.max(y, 942 - A.set.scroll);
    box(517, ny, 1316, 45, 16, C.RAISED);
    textFit('R', 15, 533, ny + 12, 1284, C.TEXT_SOFT, A.set.note);
  }
  out('</div></div>');
  if (A.set.list === 3) hints([['cross', 'Undo merge'], ['circle', 'Close']]);
  else if (A.set.list) hints([['cross', 'Add or remove'], ['circle', 'Close'], ['options', 'Start']].slice(0, ui.focus >= SET_ID.LIST0 && ui.focus < SET_ID.LIST0 + LIST_VISIBLE ? 3 : 2));
  else hints([['cross', 'Change'], ['circle', 'Back']]);
  if (A.set.list) drawListPanel();
}

function firstControl() {
  const rows = settingsRows(A.set.cat);
  const k = rows.findIndex((r) => r.kind !== R_INFO);
  return k >= 0 ? SET_ID.ROW0 + k : SET_ID.CAT0 + A.set.cat;
}

function runAction(w) {
  switch (w.key) {
    case ACT.SCAN:
    case ACT.RELOAD:
      reload();
      A.set.note = `Read the console again: ${D.sessions.length} sessions, ${D.retroarch_logs} RetroArch logs, ${D.trophy_sets.length} trophy sets.`;
      break;
    case ACT.BACKUP: {
      const r = backupWrite();
      A.set.note = r.error || `Backed up ${r.n} files to USB${r.folder}/raw.`;
      break;
    }
    case ACT.RESTORE:
      confirmOpen(CONFIRM.RESTORE, 0, 'Restore from the USB drive?',
        "sleepless's history, hidden games and settings are replaced with the newest backup on the USB drive. The current files are kept in /data/sleepless/backup first, so this can be undone.", 'Restore');
      break;
    case ACT.UNHIDE:
      STORE.edits.hidden = {};
      saveEdits();
      reload();
      A.set.note = 'Hidden games are back in the Library.';
      break;
    case ACT.LIST_SYS:
    case ACT.LIST_TOOLS:
      A.set.list = w.key === ACT.LIST_SYS ? 1 : 2;
      A.set.listScroll = 0;
      A.set.listReturn = ui.focus;
      ui.focus = buildCands(A.set.list).length ? SET_ID.LIST0 : SET_ID.LIST_CLOSE;
      break;
    case ACT.MERGED:
      A.set.list = 3;
      A.set.listScroll = 0;
      A.set.listReturn = ui.focus;
      ui.focus = merges().length ? SET_ID.LIST0 : SET_ID.LIST_CLOSE;
      break;
    case ACT.DELETE_ONE:
      A.tabFocus[TAB_SETTINGS] = ui.focus;
      A.tab = TAB_LIBRARY;
      ui.focus = ID_TAB0 + TAB_LIBRARY;
      toast('Highlight the game, press Triangle and choose "Delete this game\'s history".');
      break;
    case ACT.DELETE_ALL:
      confirmOpen(CONFIRM.DELETE_ALL, 0, 'Delete all history?',
        "Every tracked session of every user stops counting. GoldHEN's own play counts and trophies stay. The tracker's log file itself is kept, so a backup made before still has everything.", 'Delete all');
      break;
    default:
  }
}

function settingsConfirmed(action) {
  if (action === CONFIRM.DELETE_ALL) {
    STORE.edits.deletedAllAt = nowSec();
    saveEdits();
    reload();
    A.set.note = 'All tracked history was deleted. New play is still recorded.';
  } else if (action === CONFIRM.RESTORE) {
    if (!STORE.usb) { A.set.note = 'No USB drive found. Plug one in and try again.'; return; }
    const b = STORE.backups[STORE.backups.length - 1];
    if (!b) { A.set.note = 'No backup found. Backups are in USB/sleepless/<date>/raw/.'; return; }
    STORE.edits = JSON.parse(JSON.stringify(b.edits));
    STORE.t = b.t.slice();
    STORE.s = b.s.slice();
    persist();
    const tab = A.tab;
    initApp();
    saveSettings();
    A.tab = tab;
    A.set.cat = 5;
    ui.focus = SET_ID.CAT0 + 5;
    A.set.note = 'Restored 5 files from the USB drive.';
  }
}

function settingsInput(i) {
  if (A.set.list) return listInput(i);
  const f = ui.focus, rows = settingsRows(A.set.cat), n = rows.length;
  if (f >= SET_ID.CAT0 && f < SET_ID.CAT0 + 7) {
    const k = f - SET_ID.CAT0;
    if ((i === IN.UP && k > 0) || (i === IN.DOWN && k < 6)) {
      A.set.cat = k + (i === IN.DOWN ? 1 : -1);
      A.set.note = '';
      ui.focus = SET_ID.CAT0 + A.set.cat;
      return 1;
    }
    if (i === IN.RIGHT || i === IN.CROSS) { ui.focus = firstControl(); return 1; }
    return i === IN.DOWN ? 1 : 0;
  }
  if (f < SET_ID.ROW0 || f >= SET_ID.ROW0 + n) return 0;
  const k = f - SET_ID.ROW0;
  if (i === IN.LEFT) { ui.focus = SET_ID.CAT0 + A.set.cat; return 1; }
  if (i === IN.UP || i === IN.DOWN) {
    const d = i === IN.DOWN ? 1 : -1;
    for (let j = k + d; j >= 0 && j < n; j += d) if (rows[j].kind !== R_INFO) { ui.focus = SET_ID.ROW0 + j; return 1; }
    if (i === IN.UP) ui.focus = ID_TAB0 + A.tab;
    return 1;
  }
  if (i !== IN.CROSS) return 0;
  const w = rows[k];
  if (w.kind === R_TOGGLE) {
    A.set.t[w.key] ^= 1;
    if (w.key === ST.LOG) A.exp.opt[3] = A.set.t[w.key];
    if (w.key === ST.PER_USER && !profileOk(A.profile)) A.profile = profileAll(D);
    if (w.key === ST.GOLDHEN) reload();
    if (w.key === ST.ICONS) forgetWidths();
    saveSettings();
    return 1;
  }
  if (w.kind === R_SELECT) { menuOpen(f, SET_OPTS[w.key], A.set.s[w.key]); return 1; }
  if (w.kind === R_ACTION) { A.set.note = ''; runAction(w); return 1; }
  return 0;
}

function settingsPick(owner, index) {
  const rows = settingsRows(A.set.cat), k = owner - SET_ID.ROW0;
  if (k < 0 || k >= rows.length || rows[k].kind !== R_SELECT) return;
  A.set.s[rows[k].key] = index;
  if (rows[k].key === SS.MIN_LEN) reload();
  if (rows[k].key === SS.TARGET) for (let j = 0; j < 3; j++) A.exp.target[j] = j === index ? 1 : 0;
  saveSettings();
}

function settingsPoint(id) {
  if (id >= SET_ID.CAT0 && id < SET_ID.CAT0 + 7 && !A.set.list && ui.focus !== id) {
    A.set.cat = id - SET_ID.CAT0;
    A.set.note = '';
    ui.focus = id;
    return 'done';
  }
  return null;
}
