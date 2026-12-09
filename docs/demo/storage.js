// Storage tab: drives, what's using space (donut, pie, bars, stacked bar)
// for the internal drive, the external drive or both, the largest games and
// what has not been played lately. Port of storage.c.

'use strict';

const STO_ID = { CHART: 100, DRIVE: 101, BIG0: 120 };
const CHART_NAMES = ['Donut', 'Pie', 'Bars', 'Stacked bar'];
const DRIVE_NAMES = ['Internal drive', 'External drive', 'Both drives'];
const C_FREE = '#1f3260';
const GAME_COLORS = ['#e8c877', '#4c8dff', '#a98be0', '#f08a5d', '#5fb3e8', '#c9895b', '#d99ac8', '#9cc47a', '#e86f7a', '#6fd3a8', '#b7c4e0', '#f2b25c', '#7a8cf0', '#c2e06a'];
const BIG_ROWS = 8;

const driveCount = () => (D.external.known ? 3 : 1);
function onDrive(g, drive) {
  if (g.where === W_INTERNAL || g.where === W_SYSTEM) return drive !== 1;
  if (g.where === W_EXTERNAL) return drive !== 0;
  return false;
}

function stoBuild() {
  const drive = A.sto.drive % driveCount(), ext = D.external, b = { p: [], cap: 0, used: 0, known: 0 };
  b.known = (drive !== 1 && D.internal.known) || (drive !== 0 && ext.known);
  let used = 0;
  if (drive !== 1 && D.internal.known) { b.cap += D.internal.total / 1e9; used += (D.internal.total - D.internal.free) / 1e9; }
  if (drive !== 0 && ext.known) { b.cap += ext.total / 1e9; used += (ext.total - ext.free) / 1e9; }
  const order = D.games.map((g, i) => i).filter((i) => onDrive(D.games[i], drive) && D.games[i].bytes > 0).sort((a, b2) => D.games[b2].bytes - D.games[a].bytes);
  let other = 0, apps = 0, known = 0, saves = 0, named = 0, others = 0;
  for (const i of order) {
    const g = D.games[i], gb = g.bytes / 1e9;
    known += gb;
    if (g.homebrew || g.sys) apps += gb;
    else if (named < 14) { b.p.push({ name: g.name, gb, color: GAME_COLORS[named], game: i }); named++; }
    else { other += gb; others++; }
  }
  if (drive !== 1) for (const g of D.games) saves += g.save_bytes / 1e9;
  if (other > 0) b.p.push({ name: `${others} smaller ${plural(others, 'game', 'games')}`, gb: other, color: '#5d6b85', game: -1 });
  if (apps > 0) b.p.push({ name: 'Apps and homebrew', gb: apps, color: '#7fd6c4', game: -1 });
  if (saves > 0.0005) { b.p.push({ name: 'Saves', gb: saves, color: '#d99ac8', game: -1 }); known += saves; }
  if (b.known && used > known) b.p.push({ name: drive === 0 ? 'System, captures and other' : 'System and other files', gb: used - known, color: '#8d9bb3', game: -1 });
  b.used = b.known ? used : known;
  if (!b.known) b.cap = known;
  if (b.known) b.p.push({ name: 'Free', gb: Math.max(0, b.cap - b.used), color: C_FREE, game: -1 });
  if (b.cap <= 0) b.cap = 1;
  return b;
}

function fmtGb(v) {
  if (v >= 1000) return (v / 1000).toFixed(2) + ' TB';
  if (v >= 1 || v === 0) return v.toFixed(1) + ' GB';
  return Math.max(1, Math.round(v * 1000)) + ' MB';
}
const fmtPct = (f) => (f < 0.01 ? '<1%' : Math.round(f * 100) + '%');
function swatch(x, y, p) { box(x, y, 14, 14, 4, p.color, p.color === C_FREE ? `border:1px solid ${C.R1_BORDER}` : ''); }

function driveTile(x, label, dr, fill, none) {
  panel(x, 213, 440, 140);
  text('R', 15, x + 23, 228, 'L', C.TEXT_MUTED, label);
  if (!dr.known) {
    text('L', 34, x + 23, 250, 'L', C.TEXT_MUTED, 'Not found');
    text('R', 14, x + 23, 318, 'L', C.TEXT_MUTED, none);
    return;
  }
  const cap = dr.total / 1e9, used = (dr.total - dr.free) / 1e9;
  text('L', 34, x + 23, 250, 'L', C.TEXT, `${fmtGb(cap - used)} free`);
  bar(x + 23, 306, 394, 8, 4, cap > 0 ? used / cap : 0, C_FREE, fill);
  text('R', 14, x + 23, 318, 'L', C.TEXT_MUTED, `${fmtGb(used)} used of ${fmtGb(cap)}`);
}
const isInstalledGame = (g) => !g.sys && !g.homebrew && (g.where === W_INTERNAL || g.where === W_EXTERNAL);

function stoTiles() {
  driveTile(56, 'Internal drive', D.internal, C.LOGO_BRIGHT, 'The console did not report its size');
  driveTile(512, `External drive${D.external_name ? ' · ' + D.external_name : ''}`, D.external, '#7fd6c4', 'No extended storage or USB drive connected');
  let big = -1, games = 0, inn = 0, ext = 0, apps = 0;
  D.games.forEach((g, i) => {
    if (isInstalledGame(g)) {
      games++;
      if (g.where === W_EXTERNAL) ext++; else inn++;
      if (big < 0 || g.bytes > D.games[big].bytes) big = i;
    } else if (g.homebrew && !g.sys && (g.where === W_INTERNAL || g.where === W_EXTERNAL)) apps++;
  });
  panel(968, 213, 440, 140);
  text('R', 15, 991, 228, 'L', C.TEXT_MUTED, 'Biggest game');
  if (big >= 0) {
    const g = D.games[big];
    textFit('L', 30, 991, 251, 394, C.TEXT, g.name);
    text('R', 14, 991, 300, 'L', C.TEXT_MUTED, `${sizeLabel(g.bytes)} on the ${g.where === W_EXTERNAL ? 'external' : 'internal'} drive`);
  } else text('L', 30, 991, 251, 'L', C.TEXT_MUTED, 'None installed');
  panel(1424, 213, 440, 140);
  text('R', 15, 1447, 228, 'L', C.TEXT_MUTED, 'Games installed');
  text('L', 34, 1447, 250, 'L', C.TEXT, String(games));
  textFit('R', 14, 1447, 306, 394, C.TEXT_MUTED, `${inn} internal · ${ext} external · plus ${apps} ${plural(apps, 'app', 'apps')}`);
}

function stoChip(id, right, y, g, label) {
  const w = textWidth('R', 16, label) + 56, x = right - w, h = 36;
  box(x, y, w, h, h / 2, C.RAISED, `border:1px solid ${C.RAISED_BORDER}`);
  if (isFocus(id)) focusAround(x, y, w, h, h / 2);
  glyph(g, x + 9, y + 7);
  text('R', 16, x + 39, y + 7, 'L', C.TEXT, label);
  hit(id, x, y, w, h);
  return x;
}

function arcPath(cx, cy, r0, r1, a0, a1) {
  const p = (r, a) => `${(cx + r * Math.sin(a)).toFixed(2)} ${(cy - r * Math.cos(a)).toFixed(2)}`;
  const large = a1 - a0 > Math.PI ? 1 : 0;
  if (a1 - a0 >= Math.PI * 2 - 1e-6) a1 = a0 + Math.PI * 2 - 1e-4;
  if (r0 <= 0) return `M${cx} ${cy}L${p(r1, a0)}A${r1} ${r1} 0 ${large} 1 ${p(r1, a1)}Z`;
  return `M${p(r1, a0)}A${r1} ${r1} 0 ${large} 1 ${p(r1, a1)}L${p(r0, a1)}A${r0} ${r0} 0 ${large} 0 ${p(r0, a0)}Z`;
}

function stoRound(b) {
  const pie = A.sto.chart === 1, cx = 285, cy = 718, r0 = pie ? 0 : 132, r1 = pie ? 190 : 188;
  let a = 0, body = '';
  for (const p of b.p) {
    const a1 = a + (p.gb / b.cap) * Math.PI * 2;
    if (a1 > a) body += `<path d="${arcPath(cx - 85, cy - 518, r0, r1, a, a1)}" fill="${p.color}"/>`;
    a = a1;
  }
  svg(85, 518, 400, 400, '0 0 400 400', body);
  if (!pie) {
    text('L', 56, cx, 662, 'C', C.TEXT, `${Math.round(b.used / b.cap * 100)}%`);
    text('R', 16, cx, 735, 'C', C.TEXT_MUTED, `used of ${fmtGb(b.cap)}`);
  }
  const pitch = b.p.length <= 14 ? 32 : 532 / b.p.length, px = pitch >= 30 ? 17 : 16;
  let y = 718 - (b.p.length * pitch - 8) / 2;
  for (const p of b.p) {
    swatch(541, y + 5, p);
    textFit('R', px, 567, y, 340, C.TEXT, p.name);
    text('R', px, 978, y, 'R', C.TEXT_MUTED, fmtPct(p.gb / b.cap));
    text('S', px, 1091, y, 'R', C.TEXT, fmtGb(p.gb));
    y += pitch;
  }
}
function stoBars(b) {
  const max = Math.max(...b.p.map((p) => p.gb)), pitch = b.p.length <= 12 ? 42 : 536 / b.p.length, bh = pitch - 12, r = bh < 20 ? bh / 2 : 10;
  const px = pitch >= 36 ? 17 : 15;
  let y = 454;
  for (const p of b.p) {
    const ty = y + (bh - px * 1.26) / 2, f = Math.max(0.01, p.gb / max), w = 654 * f;
    textFit('R', px, 85, ty, 226, C.TEXT, p.name);
    box(321, y, 654, bh, r, C.CAL[0]);
    box(321, y, w, bh, w < 2 * r ? w / 2 : r, p.color, p.color === C_FREE ? `border:1px solid ${C.R1_BORDER}` : '');
    text('S', px, 1091, ty, 'R', C.TEXT, fmtGb(p.gb));
    y += pitch;
  }
}
function stoStacked(b) {
  const total = 1006 - 3 * (b.p.length - 1), sum = b.p.reduce((s, p) => s + p.gb, 0);
  let x = 85;
  b.p.forEach((p, i) => {
    const w = Math.max(4, p.gb / sum * total), first = i === 0, last = i === b.p.length - 1;
    box(x, 458, w, 56, 0, p.color, `border-radius:${first ? '12px 0 0 12px' : last ? '0 12px 12px 0' : '0'}`);
    x += w + 3;
  });
  b.p.forEach((p, i) => {
    const lx = i % 2 ? 608 : 85, y = 538 + Math.floor(i / 2) * (b.p.length <= 24 ? 36 : 30);
    swatch(lx, y + 5, p);
    textFit('R', 17, lx + 26, y, 330, C.TEXT, p.name);
    text('S', 17, lx + 483, y, 'R', C.TEXT, fmtGb(p.gb));
  });
}

function largest() {
  return D.games.map((g, i) => i).filter((i) => isInstalledGame(D.games[i]) && D.games[i].bytes > 0)
    .sort((a, b) => D.games[b].bytes - D.games[a].bytes).slice(0, BIG_ROWS);
}

function stoLargest() {
  panel(1140, 373, 724, 637);
  text('S', 22, 1167, 392, 'L', C.TEXT, 'Largest games');
  const big = largest();
  if (!big.length) text('R', 17, 1167, 444, 'L', C.TEXT_MUTED, 'No installed games found.');
  big.forEach((gi, i) => {
    const g = D.games[gi], y = 440 + 52 * i;
    if (isFocus(STO_ID.BIG0 + i)) { box(1155, y - 5, 694, 48, 12, C.ROW_SELECTED); focusRing(1155, y - 5, 694, 48, 12); }
    let tx = 1167;
    if (A.set.t[ST.ICONS]) { gameIcon(g, 1167, y + 1, 36, 9, 12); tx = 1211; }
    const ext = g.where === W_EXTERNAL;
    const bw = badgeRight(1729, y + 1, 24, 13, g.where === W_EXTERNAL ? 1 : 0);
    textFit('R', 17, tx, y, 1729 - bw - 14 - tx, C.TEXT, g.name);
    text('S', 17, 1837, y, 'R', C.TEXT, sizeLabel(g.bytes));
    bar(tx, y + 30, 1837 - tx, 5, 2.5, g.bytes / D.games[big[0]].bytes, C.CAL[0], ext ? '#7fd6c4' : C.LOGO_BRIGHT);
    hit(STO_ID.BIG0 + i, 1155, y - 5, 694, 48);
  });
  const since = dayStart(SL_DAYS - 90), trackedShort = !D.tracking_since || D.tracking_since > since;
  const idle = D.games.map((g, i) => i).filter((i) => {
    if (!isInstalledGame(D.games[i])) return false;
    const [, last] = gamePlayed(D, profileAll(D), i);
    return !(last && last >= since);
  });
  const bytes = idle.reduce((s, i) => s + D.games[i].bytes, 0);
  const top = idle.slice().sort((a, b) => D.games[b].bytes - D.games[a].bytes).slice(0, 3).map((i) => D.games[i].name);
  let body;
  if (!idle.length) body = 'Every installed game has been played recently.';
  else {
    const names = top.length === 1 ? top[0] : top.slice(0, -1).join(', ') + ' and ' + top[top.length - 1];
    body = `${idle.length} ${plural(idle.length, 'game uses', 'games use')} ${sizeLabel(bytes)}, the biggest being ${names}. If you uninstall them, their playtime and trophies stay.`;
  }
  const title = trackedShort && D.tracking_since ? `Not played since tracking began (${dateLabel(D.tracking_since)})` : trackedShort ? 'Not played since tracking began' : 'Not played in 90 days';
  box(1167, 873, 670, 116, 18, C.RAISED);
  textFit('S', 17, 1185, 884, 634, C.TEXT, title);
  textWrap('R', 15, 1185, 909, 634, 21, C.TEXT_SOFT, body);
}

function storageDraw() {
  pageTitle('Storage', `Internal and external drives on ${D.console_name}`);
  stoTiles();
  panel(56, 373, 1064, 637);
  text('S', 22, 85, 394, 'L', C.TEXT, "What's using space");
  const dx = stoChip(STO_ID.DRIVE, 1090, 394, 'square', DRIVE_NAMES[A.sto.drive % driveCount()]);
  stoChip(STO_ID.CHART, dx - 12, 394, 'triangle', CHART_NAMES[A.sto.chart]);
  const b = stoBuild();
  if (!b.p.length) text('R', 17, 85, 460, 'L', C.TEXT_MUTED, 'Nothing to show for this drive.');
  else if (A.sto.chart <= 1) stoRound(b);
  else if (A.sto.chart === 2) stoBars(b);
  else stoStacked(b);
  stoLargest();
  const onGame = ui.focus >= STO_ID.BIG0 && ui.focus < STO_ID.BIG0 + BIG_ROWS;
  hints([['cross', 'Open game'], ['circle', 'Back'], ['triangle', 'Chart'], ['square', 'Drive'], ['options', 'Start game']].slice(0, onGame ? 5 : 4));
}

function storageInput(i) {
  const f = ui.focus;
  if (i === IN.TRIANGLE || (i === IN.CROSS && f === STO_ID.CHART)) { A.sto.chart = (A.sto.chart + 1) % 4; saveSettings(); return 1; }
  if (i === IN.SQUARE || (i === IN.CROSS && f === STO_ID.DRIVE)) {
    if (driveCount() === 1) toast('No external drive found. Extended storage or a USB drive shows up here when connected.');
    A.sto.drive = (A.sto.drive % driveCount() + 1) % driveCount();
    return 1;
  }
  if (i === IN.OPTIONS) {
    const big = largest(), k = f - STO_ID.BIG0;
    if (k >= 0 && k < big.length) startGame(big[k]);
    return 1;
  }
  if (i === IN.CROSS && f >= STO_ID.BIG0 && f < STO_ID.BIG0 + BIG_ROWS) {
    const big = largest(), k = f - STO_ID.BIG0;
    if (k < big.length) { A.tabFocus[TAB_STORAGE] = f; libraryShowGame(big[k]); }
    return 1;
  }
  return 0;
}
