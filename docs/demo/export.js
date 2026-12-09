// Export tab: what to export and for which site; writes the same files as the
// console (export.c). In the demo the "USB drive" is your browser: exported
// files can be downloaded from the panel next to the TV.

'use strict';

const EXP_ID = { OPT0: 100, TARGET0: 110, RUN: 120 };
const USB_ICON = 'M7 11a2 2 0 0 1 2-2h6a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-6a2 2 0 0 1-2-2zM9 9V3h6v6M10.5 5.5h.01M13.5 5.5h.01';
const EXP_TARGETS = [
  ['Backloggd', 'Best match', 'Your games, status, playtime and play dates as a CSV file'],
  ['HowLongToBeat', null, 'Your games and hours played as a CSV file'],
  ['Playnite', null, 'A JSON list with playtime, play count and last played'],
  ['Full backup', null, 'Everything, to restore later with Settings, Data'],
];
const EXP_OPTS = ['Uninstalled games', 'RetroArch games', 'Homebrew and system apps', 'Every play session, with start and end times'];
const EXP_NAMES = ['backloggd.csv', 'howlongtobeat.csv', 'playnite.json', 'backup.json'];
const USB = { total: 64e9, free: 51.3e9, fs: 'exFAT' };

function includeGame(i, all) {
  const g = D.games[i];
  if (g.where === W_UNINSTALLED && !A.exp.opt[0]) return false;
  if (g.where === W_RETROARCH && !A.exp.opt[1]) return false;
  if (g.kind !== K_GAME && !A.exp.opt[2]) return false;
  return all[i].m > 0 || g.status >= 0;
}
const countSessions = () => D.sessions.filter((s) => sessionIn(D, s, A.profile) && !s.live).length;

function buildFiles() {
  const all = breakdown(D, A.profile, 0);
  const games = D.games.filter((g, i) => includeGame(i, all)).length, files = [];
  for (let i = 0; i < 4; i++) if (A.exp.target[i]) files.push({ name: EXP_NAMES[i], what: i === 3 ? 'everything' : `${games} ${plural(games, 'game', 'games')}` });
  if (A.exp.opt[3]) { const s = countSessions(); files.push({ name: 'sessions.csv', what: `${s} ${plural(s, 'session', 'sessions')}` }); }
  return files;
}

// ---------------------------------------------------------------------------
// The files, as export.c writes them

const csv = (v) => `"${String(v).replace(/"/g, '""')}"`;
const platformOf = (g) => (g.where === W_RETROARCH ? g.platform || 'RetroArch' : 'PlayStation 4');
const statusOf = (g) => (g.status >= 0 ? STATUS_NAMES[g.status] : '');
const hex8 = (n) => (n >>> 0).toString(16).padStart(8, '0');

function writeBackupJson() {
  const j = {
    app: 'sleepless', version: VERSION, exported: localIso(nowSec()), console: D.console_name,
    users: D.users.map((u) => ({ id: hex8(u.id), name: u.name })),
    games: D.games.map((g) => ({
      id: g.id, name: g.name, where: ['internal', 'external', 'uninstalled', 'retroarch', 'system'][g.where], version: g.ver,
      bytes: Math.round(g.bytes), goldhen_seconds: g.gh_secs, goldhen_launches: g.gh_launches, status: statusOf(g), hidden: !!g.hidden,
    })),
    sessions: D.sessions.filter((s) => !s.live).map((s) => ({
      title: D.games[s.game].id, user: hex8(s.user >= 0 ? D.users[s.user].id : 0), start: s.start, start_local: localIso(s.start), seconds: s.secs, recovered: !!s.recovered,
    })),
    trophies: D.trophy_sets.map((t) => ({ user: hex8(t.user >= 0 ? D.users[t.user].id : 0), set: t.npcomm, name: t.name, unlocked: t.got, total: t.total })),
  };
  return JSON.stringify(j, null, 2) + '\n';
}

function writeExport() {
  const all = breakdown(D, A.profile, 0), files = [];
  for (let target = 0; target < 3; target++) {
    if (!A.exp.target[target]) continue;
    const rows = [];
    D.games.forEach((g, i) => {
      if (!includeGame(i, all)) return;
      let [first, last] = gamePlayed(D, A.profile, i);
      if (!last && g.where === W_RETROARCH) last = g.ra_last;
      const secs = gameSecs(D, A.profile, i), hours = (secs / 3600).toFixed(1);
      if (target === 0) rows.push([g.name, platformOf(g), statusOf(g), hours, localIso(first), localIso(last), g.where === W_RETROARCH ? '' : g.id].map(csv).join(','));
      else if (target === 1) rows.push([g.name, platformOf(g), hours, statusOf(g), localIso(last)].map(csv).join(','));
      else rows.push({ Name: g.name, GameId: g.where === W_RETROARCH ? '' : g.id, Platform: platformOf(g), Playtime: secs, PlayCount: all[i].s, LastActivity: localIso(last), CompletionStatus: statusOf(g) });
    });
    let body;
    if (target === 0) body = '"Title","Platform","Status","Hours Played","First Played","Last Played","Title ID"\r\n' + rows.map((r) => r + '\r\n').join('');
    else if (target === 1) body = '"Title","Platform","Playtime (hours)","Status","Last Played"\r\n' + rows.map((r) => r + '\r\n').join('');
    else body = JSON.stringify(rows, null, 2) + '\n';
    files.push({ name: EXP_NAMES[target], body });
  }
  if (A.exp.target[3]) files.push({ name: 'backup.json', body: writeBackupJson() });
  if (A.exp.opt[3]) {
    let body = '"Title ID","Title","User","Start","End","Minutes","Ended by power loss"\r\n';
    for (const s of D.sessions) {
      if (!sessionIn(D, s, A.profile) || s.live) continue;
      const g = D.games[s.game];
      body += [g.id, g.name, s.user >= 0 ? D.users[s.user].name : '', localIso(s.start), localIso(s.start + s.secs), (s.secs / 60).toFixed(1), s.recovered ? 'yes' : 'no'].map(csv).join(',') + '\r\n';
    }
    files.push({ name: 'sessions.csv', body });
  }
  return files;
}

function todayIso() { return localIso(nowSec()).slice(0, 10); }

// sleepless's own files, as a backup puts them in raw/.
function snapshot() {
  return { edits: JSON.parse(JSON.stringify(STORE.edits)), t: A.set.t.slice(), s: A.set.s.slice(), at: nowSec() };
}
function addUsbFolder(name, files) {
  STORE.usbFolders = STORE.usbFolders.filter((f) => f.name !== name);
  STORE.usbFolders.push({ name, files: files.map((f) => f.name) });
  if (files.length && files[0].body !== undefined) LAST_FILES = { folder: name, files };
  updateSidePanel();
}
let LAST_FILES = null;

function backupWrite() {
  if (!STORE.usb) return { error: 'No USB drive found. Plug one in and try again.' };
  if (!D.sessions.length && !Object.keys(STORE.edits.hidden).length) return { error: 'There is nothing to back up yet.' };
  const folder = `sleepless/${todayIso()}-backup`;
  STORE.backups.push(Object.assign(snapshot(), { folder: folder + '/raw' }));
  STORE.lastBackup = STORE.lastExport = nowSec();
  addUsbFolder(folder, ['sessions.log', 'edits.txt', 'titles.txt', 'content_ids.txt', 'settings.txt'].map((n) => ({ name: 'raw/' + n })));
  persist();
  return { n: 5, folder: '/' + folder };
}

function exportRun() {
  if (!buildFiles().length) return;
  if (!STORE.usb) { A.exp.done = -1; A.exp.result = 'No USB drive found. Plug one in and try again.'; return; }
  const files = writeExport(), folder = `sleepless/${todayIso()}`;
  if (A.exp.target[3]) STORE.backups.push(Object.assign(snapshot(), { folder: folder + '/raw' }));
  STORE.lastExport = nowSec();
  persist();
  addUsbFolder(folder, files);
  A.exp.done = files.length;
  A.exp.result = `Saved ${files.length} ${plural(files.length, 'file', 'files')} to USB/${folder}. You can remove the USB drive.`;
}

// ---------------------------------------------------------------------------

function expTarget(i) {
  const x = 606, y = 280 + 94 * i, w = 654, h = 82, on = A.exp.target[i], focus = isFocus(EXP_ID.TARGET0 + i);
  box(x, y, w, h, 18, on ? C.ROW_SELECTED : C.ROW);
  if (focus) focusRing(x, y, w, h, 18); else if (on) strokeBox(x, y, w, h, 18, 2, C.SELECTED_EDGE);
  if (on) { box(626, y + 27, 28, 28, 9, C.FOCUS); tick(632, y + 33, 16, C.TEXT_ON_LIGHT); }
  else strokeBox(626, y + 27, 28, 28, 9, 2, C.R1_BORDER);
  const nw = text('S', 19, 670, y + 14, 'L', C.TEXT, EXP_TARGETS[i][0]);
  if (EXP_TARGETS[i][1]) {
    const tw = textWidth('S', 13, EXP_TARGETS[i][1]) + 20, tx = 670 + nw + 10;
    box(tx, y + 19, tw, 22, 11, C.CHIP_ON_BG);
    text('S', 13, tx + 10, y + 21, 'L', C.CHIP_ON_FG, EXP_TARGETS[i][1]);
  }
  text('R', 15, 670, y + 45, 'L', C.TEXT_MUTED, EXP_TARGETS[i][2]);
  hit(EXP_ID.TARGET0 + i, x, y, w, h);
}

function exportDraw() {
  pageTitle('Export', 'Save your history to a USB drive, then import it on Backloggd, HowLongToBeat or Playnite');
  panel(56, 213, 503, 193);
  text('S', 22, 83, 234, 'L', C.TEXT, 'USB drive');
  box(83, 278, 449, 74, 18, C.RAISED);
  icon(USB_ICON, 101, 295, 40, 24, 1.8, STORE.usb ? '#7fd6c4' : '#4a5a7a');
  if (STORE.usb) {
    text('S', 18, 157, 291, 'L', C.TEXT, `USB drive, ${sizeLabel(USB.total)}`);
    textFit('R', 15, 157, 317, 360, C.TEXT_MUTED, `${USB.fs} · ${sizeLabel(USB.free)} free · ready`);
  } else {
    text('S', 18, 157, 291, 'L', C.TEXT, 'No USB drive found');
    textFit('R', 15, 157, 317, 360, C.TEXT_MUTED, 'Plug one in. It is checked again on Export.');
  }
  text('R', 15, 83, 362, 'L', C.TEXT_MUTED, STORE.lastExport ? `Last export or backup: ${dateTimeLabel(STORE.lastExport, A.set.s[SS.CLOCK] === 1)}` : 'Nothing exported yet');

  panel(56, 426, 503, 265);
  text('S', 22, 83, 447, 'L', C.TEXT, 'Include');
  textFit('R', 15, 83, 495, 450, C.TEXT_MUTED, `For ${A.profile >= profileAll(D) ? 'all users' : profileName(D, A.profile)}. Change this in the top right.`);
  EXP_OPTS.forEach((o, i) => check(EXP_ID.OPT0 + i, 83, 530 + 38 * i, o, A.exp.opt[i], 17, C.TEXT));

  panel(579, 213, 708, 797);
  text('S', 22, 606, 234, 'L', C.TEXT, 'Export for');
  for (let i = 0; i < 4; i++) expTarget(i);
  textWrap('R', 15, 606, 666, 654, 21, C.TEXT_MUTED, D.use_goldhen
    ? "Playtime is what the tracker recorded. For all users it also counts GoldHEN's earlier play count when that is higher (see Settings, Tracking)."
    : "Playtime is only what the tracker recorded. GoldHEN's older playtime is turned off in Settings, Tracking.");
  box(606, 740, 654, 96, 16, C.RAISED);
  text('S', 16, 624, 753, 'L', C.TEXT, 'Importing may need another tool');
  textWrap('R', 15, 624, 780, 618, 21, C.TEXT_SOFT, 'Backloggd, HowLongToBeat and Playnite may not take these files directly. Bringing them in can need a third-party importer tool, script or Playnite extension.');

  panel(1307, 213, 557, 797);
  text('S', 22, 1334, 234, 'L', C.TEXT, 'Files');
  text('MONO', 15, 1334, 280, 'L', C.TEXT_SOFT, `USB/sleepless/${todayIso()}/`);
  const files = buildFiles();
  if (!files.length) text('R', 15, 1334, 316, 'L', C.TEXT_MUTED, 'Nothing selected yet.');
  files.forEach((f, i) => {
    const y = 310 + 53 * i;
    box(1334, y, 503, 41, 14, C.RAISED);
    text('MONO', 15, 1348, y + 11, 'L', C.TEXT, f.name);
    text('R', 15, 1823, y + 10, 'R', C.TEXT_MUTED, f.what);
  });
  if (A.exp.done) {
    const ok = A.exp.done > 0;
    box(1334, 835, 503, 80, 16, ok ? C.CHIP_ON_BG : C.DANGER_BG);
    textWrap('R', 15, 1350, 846, 471, 20, ok ? C.CHIP_ON_FG : C.DANGER_FG, A.exp.result);
  }
  const n = files.length, label = n ? `Export ${n} ${plural(n, 'file', 'files')}` : 'Nothing to export';
  const bx = 1334, by = 925, bw = 503, bh = 62;
  box(bx, by, bw, bh, bh / 2, n ? C.TEXT : C.RAISED, `border:1px solid ${n ? C.TEXT : C.RAISED_BORDER}`);
  if (isFocus(EXP_ID.RUN)) focusAround(bx, by, bw, bh, bh / 2);
  const tw = textWidth('S', 20, label);
  let gx = bx + (bw - (22 + 10 + tw)) / 2;
  if (n) glyph('triangle', gx, by + 20); else gx = bx + (bw - tw) / 2 - 32;
  text('S', 20, gx + 32, by + 17, 'L', n ? C.TEXT_ON_LIGHT : C.TEXT_MUTED, label);
  hit(EXP_ID.RUN, bx, by, bw, bh);
  hints([['cross', 'Choose'], ['circle', 'Back'], ['triangle', 'Export']]);
}

function exportInput(i) {
  const f = ui.focus;
  if (i === IN.TRIANGLE || (i === IN.CROSS && f === EXP_ID.RUN)) { exportRun(); return 1; }
  if (i !== IN.CROSS) return 0;
  if (f >= EXP_ID.OPT0 && f < EXP_ID.OPT0 + 4) { A.exp.opt[f - EXP_ID.OPT0] ^= 1; A.exp.done = 0; saveSettings(); return 1; }
  if (f >= EXP_ID.TARGET0 && f < EXP_ID.TARGET0 + 4) { A.exp.target[f - EXP_ID.TARGET0] ^= 1; A.exp.done = 0; saveSettings(); return 1; }
  return 0;
}
