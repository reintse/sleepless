// Library tab: stat tiles, play calendar, game list (or graph), game details,
// the "Details" popup and the game options panel. Port of library.c.

'use strict';

const L_ID = {
  TILE2: 101, TILE3: 102, TILE4: 103, CAL: 110, STORAGE: 120, SORT: 121, HIDE_SYS: 122, GRAPH: 123, HIDE_TOOLS: 124,
  POP_RANGE0: 400, POP_CLOSE: 410, OPT_ROW0: 420, OPT_CLOSE: 430, SES0: 440, SES_BACK: 470, ROW0: 1000,
};
const ROW_X = 71, ROW_W = 852, ROW_PITCH = 68, ROWS_TOP = 622, ROWS_CLIP_TOP = 616, ROWS_CLIP_BOT = 996, ROWS_VISIBLE = 5, SES_VISIBLE = 9;
const LIB_FILTERS = ['All', 'Internal', 'External', 'Uninstalled', 'RetroArch'];
const LIB_SORTS = ['Playtime', 'Name', 'Size'];
const RANGES = [7, 14, 30, 90, 365];
const KIND_NAMES = ['Game', 'Homebrew tool', 'System app'];
const rangeName = (r) => (r === 365 ? '12 months' : `${r} days`);
const plural = (n, one, many) => (n === 1 ? one : many);

let LIST = { g: [], all: [] };

function buildList() {
  const whereOf = [W_INTERNAL, W_INTERNAL, W_EXTERNAL, W_UNINSTALLED, W_RETROARCH];
  const all = breakdown(D, A.profile, 0), g = [];
  D.games.forEach((x, i) => {
    if (x.hidden) return;
    if (A.lib.filter && x.where !== whereOf[A.lib.filter]) return;
    if (A.set.t[ST.HIDE_SYS] && x.kind === K_SYSTEM) return;
    if (A.set.t[ST.HIDE_TOOLS] && x.kind === K_TOOL) return;
    if (!A.set.t[ST.RETRO] && x.where === W_RETROARCH) return;
    if (x.where === W_UNINSTALLED && all[i].m === 0 && all[i].s === 0 && !x.trophy_sets) return;
    g.push(i);
  });
  const byName = (a, b) => D.games[a].name.toLowerCase().localeCompare(D.games[b].name.toLowerCase()) || a - b;
  if (A.lib.sort === 1) g.sort(byName);
  else if (A.lib.sort === 2) g.sort((a, b) => D.games[b].bytes - D.games[a].bytes || byName(a, b));
  else g.sort((a, b) => all[b].m - all[a].m || byName(a, b));
  LIST = { g, all };
  return LIST;
}

function whenWord(t) {
  const day = dayOf(t);
  return day === SL_DAYS - 1 ? 'today' : day === SL_DAYS - 2 ? 'yesterday' : dateLabel(t);
}
function lastPlayed(gi) {
  let [, last] = gamePlayed(D, A.profile, gi);
  const g = D.games[gi];
  if (!last && g.where === W_RETROARCH && A.profile >= profileAll(D)) last = g.ra_last;
  return last;
}
const fmtSecs = (s) => fmtMinutes(Math.floor((s + 30) / 60));

function libHeader() {
  const line = D.tracking_since ? `${profileName(D, A.profile)} · tracked since ${dateLabel(D.tracking_since)}`
    : `${profileName(D, A.profile)} · the tracker has not recorded any play yet`;
  pageTitle(D.console_name, line);
  const dd = days(D, A.profile);
  let sessions = 0, rm = 0, rs = 0;
  dd.forEach((x, i) => { sessions += x.sessions; if (i >= SL_DAYS - A.lib.range) { rm += x.mins; rs += x.sessions; } });
  let total = 0, played = 0;
  LIST.all.forEach((x) => { total += x.m; played += x.m > 0 ? 1 : 0; });
  const rn = rangeName(A.lib.range);
  tile(56, 213, 440, 'Total playtime', null, fmtMinutes(total), 0, 0, 0);
  tile(512, 213, 440, `Playtime, last ${rn}`, 'Details', fmtMinutes(rm), 0, 0, isFocus(L_ID.TILE2));
  hit(L_ID.TILE2, 512, 213, 440, 108);
  const t3 = [['Sessions tracked', sessions], [`Sessions, last ${rn}`, rs], ['Games played', played]][A.lib.t3];
  tile(968, 213, 440, t3[0], 'Switch', String(t3[1]), 3, A.lib.t3, isFocus(L_ID.TILE3));
  hit(L_ID.TILE3, 968, 213, 440, 108);
  const streak = A.lib.t4 === 0 ? streakCurrent(dd) : streakLongest(dd);
  tile(1424, 213, 440, A.lib.t4 === 0 ? 'Current streak' : 'Longest streak', 'Switch', `${streak} ${plural(streak, 'day', 'days')}`, 2, A.lib.t4, isFocus(L_ID.TILE4));
  hit(L_ID.TILE4, 1424, 213, 440, 108);
}

function calOffset() {
  const weekStart = A.set.s[SS.WEEK] === 1 ? 6 : 0;
  return (dayDow(0) - weekStart + 7) % 7;
}

function libCalendar() {
  const dd = days(D, A.profile);
  panel(56, 341, 1808, 188);
  text('S', 20, 83, 368, 'L', C.TEXT, 'Play calendar');
  let label = dayLabel(A.lib.hi);
  if (A.lib.hi === SL_DAYS - 1) label += ' (today)';
  const h = dd[A.lib.hi];
  const summary = h.sessions ? `${fmtMinutes(h.mins)} · ${h.sessions} ${plural(h.sessions, 'session', 'sessions')}` : 'No play';
  box(83, 408, 230, 65, 16, C.RAISED);
  textFit('S', 17, 97, 417, 206, C.TEXT, label);
  text('R', 15, 97, 442, 'L', C.TEXT_SOFT, summary);
  let x = 83 + text('R', 13, 83, 483, 'L', C.TEXT_MUTED, 'Less') + 5;
  for (let i = 0; i < 5; i++, x += 19) box(x, 485, 14, 14, 4, C.CAL[i]);
  text('R', 13, x, 483, 'L', C.TEXT_MUTED, 'More');
  const off = calOffset();
  const cells = [];
  for (let i = 0; i < SL_DAYS; i++) {
    const k = i + off, level = dd[i].level ? dd[i].level : dd[i].sessions ? 1 : 0;
    cells.push(`<div class="cal" data-day="${i}" style="left:${345 + Math.floor(k / 7) * 22}px;top:${360 + (k % 7) * 22}px;background:${C.CAL[level]}"></div>`);
  }
  const hk = A.lib.hi + off, hx = 345 + Math.floor(hk / 7) * 22, hy = 360 + (hk % 7) * 22;
  const cols = Math.floor((SL_DAYS - 1 + off) / 7) + 1;
  hit(L_ID.CAL, 345, 360, cols * 22 - 4, 7 * 22 - 4, 'pointer-events:none');
  out(cells.join(''));
  if (isFocus(L_ID.CAL) && A.lib.calOn) {
    strokeBox(hx - 3, hy - 3, 24, 24, 7, 3, C.BG);
    focusRing(hx - 6, hy - 6, 30, 30, 10);
  } else if (isFocus(L_ID.CAL)) focusRing(56, 341, 1808, 188, 24);
  else strokeBox(hx - 2, hy - 2, 22, 22, 7, 1.5, C.TEXT_MUTED);
}

function libRow(pos, y) {
  const gi = LIST.g[pos], g = D.games[gi];
  if (gi === A.lib.sel) {
    box(ROW_X, y, ROW_W, 62, 18, C.ROW_SELECTED);
    if (isFocus(L_ID.ROW0 + pos)) focusRing(ROW_X, y, ROW_W, 62, 18);
    else strokeBox(ROW_X, y, ROW_W, 62, 18, 2, C.SELECTED_EDGE);
  }
  const icons = A.set.t[ST.ICONS];
  if (icons) gameIcon(g, ROW_X + 20, y + 9, 44, 12, 16);
  const tx = icons ? ROW_X + 78 : ROW_X + 20;
  const bw = badgeRight(ROW_X + 696, y + 17, 28, 14, g.where);
  const m = LIST.all[gi].m;
  text('L', 22, ROW_X + 832, y + 15, 'R', m ? C.TEXT : C.TEXT_MUTED, m ? fmtMinutes(m) : 'Not played');
  const last = lastPlayed(gi), id = g.where === W_RETROARCH ? g.core : g.id;
  let sub;
  if (last) sub = `${id} · last played ${whenWord(last)}`;
  else if (m) sub = `${id} · counted by ${g.where === W_RETROARCH ? 'RetroArch' : 'GoldHEN'} before tracking`;
  else sub = `${id} · ${g.kind === K_SYSTEM ? 'system app' : g.kind === K_TOOL ? 'homebrew tool' : g.trophy_sets && g.where === W_UNINSTALLED ? 'trophies only, not installed' : 'not played since tracking began'}`;
  const textW = ROW_X + 696 - bw - 16 - tx;
  textFit('S', 18, tx, y + 7, textW, C.TEXT, g.name);
  textFit('R', 14, tx, y + 34, textW, C.TEXT_MUTED, sub);
  if (y + 62 <= ROWS_CLIP_BOT) hit(L_ID.ROW0 + pos, ROW_X, y, ROW_W, 62);
}

function libGraph() {
  text('R', 15, 81, 628, 'L', C.TEXT_MUTED, 'Playtime per game, all time');
  const order = LIST.g.filter((i) => LIST.all[i].m > 0).sort((a, b) => LIST.all[b].m - LIST.all[a].m);
  const maxm = Math.max(1, ...order.map((i) => LIST.all[i].m));
  let y = 662;
  for (let i = 0; i < order.length && y < 990; i++, y += 36) {
    const m = LIST.all[order[i]].m;
    textFit('R', 16, 81, y, 250, C.TEXT, D.games[order[i]].name);
    bar(345, y, 444, 22, 8, m / maxm, C.CAL[0], C.LOGO_BRIGHT);
    text('R', 17, 913, y - 1, 'R', C.TEXT, fmtMinutes(m));
  }
  if (!order.length) text('R', 17, 81, 662, 'L', C.TEXT_MUTED, 'No playtime to show yet.');
}

function libList() {
  panel(56, 549, 882, 461);
  select(L_ID.STORAGE, 77, 566, 189, 42, 'Storage', LIB_FILTERS[A.lib.filter]);
  select(L_ID.SORT, 278, 566, 150, 42, 'Sort', LIB_SORTS[A.lib.sort]);
  check(L_ID.HIDE_SYS, 440, 577, 'Hide system apps', A.set.t[ST.HIDE_SYS], 15, C.TEXT_SOFT);
  check(L_ID.HIDE_TOOLS, 626, 577, 'Hide tools', A.set.t[ST.HIDE_TOOLS], 15, C.TEXT_SOFT);
  if (A.lib.graph) chipW(L_ID.GRAPH, 833, 569, 84, 36, 'r1', 'List', 15);
  else chipW(L_ID.GRAPH, 817, 569, 100, 36, 'r1', 'Graph', 15);
  if (A.lib.graph) { libGraph(); return; }
  if (!LIST.g.length) { text('R', 17, 81, 640, 'L', C.TEXT_MUTED, 'No games match these filters.'); return; }
  out(`<div class="clip" style="left:${ROW_X - 4}px;top:${ROWS_CLIP_TOP}px;width:${ROW_W + 8}px;height:${ROWS_CLIP_BOT - ROWS_CLIP_TOP}px"><div style="position:absolute;left:${-(ROW_X - 4)}px;top:${-ROWS_CLIP_TOP}px">`);
  for (let i = A.lib.scroll; i < LIST.g.length; i++) {
    const y = ROWS_TOP + (i - A.lib.scroll) * ROW_PITCH;
    if (y >= ROWS_CLIP_BOT) break;
    libRow(i, y);
  }
  out('</div></div>');
  const n = LIST.g.length;
  if (n > ROWS_VISIBLE) {
    const track = ROWS_CLIP_BOT - ROWS_CLIP_TOP - 8, h = Math.max(24, track * ROWS_VISIBLE / n);
    box(ROW_X + ROW_W + 2, ROWS_CLIP_TOP + 4 + (track - h) * A.lib.scroll / (n - ROWS_VISIBLE), 4, h, 2, C.RAISED_BORDER);
  }
}

function setFor(gi) {
  if (A.profile < D.users.length) return trophiesFor(D, A.profile, gi);
  let best = null;
  for (const t of D.trophy_sets) if (t.game === gi && (!best || t.got > best.got)) best = t;
  return best;
}

function libDetails(gi) {
  panel(958, 549, 906, 461);
  const x = 985;
  if (gi < 0 || gi >= D.games.length) { text('R', 17, x, 580, 'L', C.TEXT_MUTED, 'No game selected.'); return; }
  const g = D.games[gi];
  gameIcon(g, x, 568, 64, 16, 22);
  textFit('L', 28, x + 80, 577, 600, C.TEXT, g.name);
  badgeRight(1837, 586, 28, 14, g.where);
  const [first, lastS] = gamePlayed(D, A.profile, gi);
  let last = lastS;
  let id;
  if (g.where === W_RETROARCH) id = `RetroArch · ${g.core}`;
  else {
    const region = A.set.t[ST.REGION] ? regionOf(g) : null;
    id = region ? `${g.id} · ${region}` : g.id;
  }
  const installed = g.where !== W_UNINSTALLED && g.where !== W_RETROARCH;
  const ver = !installed ? 'Not installed' : g.ver || 'Unknown';
  const size = !installed ? (g.where === W_RETROARCH ? 'In RetroArch' : 'Not installed') : sizeLabel(g.bytes);
  if (!last && g.where === W_RETROARCH) last = g.ra_last;
  let lastTxt = 'Not tracked yet';
  if (last) {
    let w = whenWord(last);
    if (w === 'today' || w === 'yesterday') w = w[0].toUpperCase() + w.slice(1);
    lastTxt = `${w}, ${appClock(last)}`;
  }
  const addons = g.addons < 0 ? (installed ? 'Unknown' : 'None installed') : g.addons === 0 ? 'None' : `${g.addons} installed`;
  const saves = g.saves ? `${g.saves} · ${sizeLabel(g.save_bytes)}` : 'None found';
  const labels = [A.set.t[ST.REGION] && g.where !== W_RETROARCH ? 'Title ID and region' : 'Title ID', 'Version', 'Size', 'Sessions', 'First played', 'Last played', 'Add-ons', 'Saves'];
  const values = [id, ver, size, String(LIST.all[gi] ? LIST.all[gi].s : 0), first ? dateLabel(first) : 'Not tracked yet', lastTxt, addons, saves];
  for (let i = 0; i < 8; i++) {
    const cx = x + (i % 4) * 217, cy = 644 + Math.floor(i / 4) * 50;
    text('R', 15, cx, cy, 'L', C.TEXT_MUTED, labels[i]);
    textFit('S', 15, cx, cy + 21, 201, C.TEXT, values[i]);
  }
  text('R', 15, x, 748, 'L', C.TEXT_MUTED, g.where === W_RETROARCH ? 'RetroArch' : 'GoldHEN');
  let cx = x, any = false;
  const chip = (label, on) => {
    const w = textWidth('R', 14, label) + 28;
    if (cx + w > 1837) return;
    box(cx, 781, w, 32, 16, on ? C.CHIP_ON_BG : C.CHIP_OFF_BG);
    text('R', 14, cx + 14, 787, 'L', on ? C.CHIP_ON_FG : C.CHIP_OFF_FG, label);
    cx += w + 8;
  };
  if (g.gh_secs >= 0 && (g.where === W_RETROARCH || D.use_goldhen)) {
    const m = fmtSecs(g.gh_secs);
    chip(g.where === W_RETROARCH ? `Runtime log: ${m}` : g.gh_launches > 0 ? `Play count: ${m} over ${g.gh_launches} ${plural(g.gh_launches, 'launch', 'launches')}` : `Play count: ${m}`, 1);
    any = true;
  }
  if (g.patches) { chip('Patch file found', 1); any = true; }
  if (g.cheats) { chip(`${g.cheats} cheat ${plural(g.cheats, 'file', 'files')}`, 1); any = true; }
  if (!any) chip(g.where === W_RETROARCH ? 'No runtime log' : 'No play count, patches or cheats', 0);
  const ts = setFor(gi);
  text('R', 15, x, 825, 'L', C.TEXT_MUTED, !ts ? (g.npcomm ? 'Trophies: none unlocked on this console yet' : 'No trophies found for this app')
    : `Trophies: ${ts.got} of ${ts.total}${ts.got ? ' · latest' : ''}`);
  if (ts) {
    const newest = ts.list.filter((t) => t.when).sort((a, b) => b.when - a.when).slice(0, 3);
    newest.forEach((tr, i) => {
      const ty = 858 + i * 41;
      box(x, ty, 852, 35, 14, C.RAISED);
      textFit('R', 15, x + 16, ty + 7, 600, C.TEXT, tr.name);
      text('R', 15, x + 836, ty + 7, 'R', C.TEXT_MUTED, tr.when > 1 ? dateTimeLabel(tr.when, A.set.s[SS.CLOCK] === 1) : '');
    });
  }
}

function libDay() {
  panel(958, 549, 906, 461);
  const x = 985, dd = days(D, A.profile)[A.lib.hi];
  let label = dayLabel(A.lib.hi);
  if (A.lib.hi === SL_DAYS - 1) label += ' (today)';
  text('L', 28, x, 570, 'L', C.TEXT, label);
  if (!dd.sessions) { text('R', 17, x, 622, 'L', C.TEXT_MUTED, A.profile >= profileAll(D) ? 'Nobody played on this day.' : 'No play on this day.'); return; }
  text('R', 16, x, 614, 'L', C.TEXT_MUTED, `${fmtMinutes(dd.mins)} played · ${dd.sessions} ${plural(dd.sessions, 'session', 'sessions')}`);
  const ses = daySessions(D, A.profile, A.lib.hi);
  const shown = ses.length > 6 ? 5 : ses.length, all = A.profile >= profileAll(D) && D.users.length > 1;
  for (let i = 0; i < shown; i++) {
    const s = ses[i], g = D.games[s.game], y = 652 + i * 52;
    box(x, y, 852, 44, 14, C.RAISED);
    let tx = x + 14;
    if (A.set.t[ST.ICONS]) { gameIcon(g, x + 8, y + 6, 32, 9, 12); tx = x + 52; }
    const span = s.live ? `${appClock(s.start)} – playing now` : `${appClock(s.start)} – ${appClock(s.start + s.secs)}`;
    const mins = Math.floor((s.secs + 30) / 60);
    const len = mins >= 60 ? `${Math.floor(mins / 60)}h ${pad2(mins % 60)}m` : mins > 0 ? `${mins}m` : '<1m';
    textFit('S', 17, tx, y + 10, x + 470 - tx, C.TEXT, all && s.user >= 0 ? `${g.name} · ${D.users[s.user].name}` : g.name);
    text('R', 15, x + 700, y + 12, 'R', C.TEXT_MUTED, span);
    text('S', 17, x + 836, y + 10, 'R', C.TEXT, len);
  }
  if (ses.length > shown) text('R', 15, x, 652 + shown * 52 + 6, 'L', C.TEXT_MUTED, `and ${ses.length - shown} more ${plural(ses.length - shown, 'session', 'sessions')}`);
}

// "Played in the last ..." popup, also used by the Trophies tab.
function rangePopup(title, range, rows, empty, foot, total, barColor) {
  const more = rows.length > 12 ? rows.length - 11 : 0;
  const nrows = more ? 12 : rows.length || 1;
  const h = Math.max(300, 360 + (nrows - 3) * 40), py = (1080 - h) / 2;
  resetHits('rgba(3,8,20,.72)');
  box(460, py, 1000, h, 32, C.PANEL, `border:1px solid ${C.DOT_IDLE};box-shadow:0 30px 80px rgba(0,0,0,.5)`);
  text('L', 32, 501, py + 30, 'L', C.TEXT, title);
  chipW(L_ID.POP_CLOSE, 1315, py + 36, 105, 40, 'circle', 'Close', 16);
  let x = 501;
  RANGES.forEach((r, i) => { x += pill(L_ID.POP_RANGE0 + i, x, py + 99, rangeName(r), r === range) + 8; });
  let y = py + 161;
  if (!rows.length) text('R', 18, 501, y, 'L', C.TEXT_MUTED, empty);
  const show = more ? 11 : rows.length, top = rows.length ? rows[0].v : 1;
  for (let i = 0; i < show; i++, y += 40) {
    const r = rows[i];
    textFit('R', 18, 501, y, 300, C.TEXT, r.name);
    bar(817, y + 5, 290, 14, 7, r.v / (top || 1), C.CAL[0], barColor);
    text('L', 20, 1253, y - 2, 'R', C.TEXT, r.value);
    if (r.noteLeft) textFit('R', 15, 1270, y + 2, 149, C.TEXT_MUTED, r.note);
    else text('R', 15, 1419, y + 2, 'R', C.TEXT_MUTED, r.note);
  }
  if (more) text('R', 16, 501, y + 2, 'L', C.TEXT_MUTED, `and ${more} more ${plural(more, 'game', 'games')}`);
  const fy = py + h - 73;
  box(501, fy, 918, 1, 0, C.PANEL_BORDER);
  text('R', 18, 501, fy + 15, 'L', C.TEXT_MUTED, foot);
  text('S', 18, 1419, fy + 15, 'R', C.TEXT, total);
}

function libPop() {
  const win = breakdown(D, A.profile, A.lib.range);
  const order = D.games.map((g, i) => i).filter((i) => win[i].s > 0).sort((a, b) => win[b].m - win[a].m || a - b);
  const dd = days(D, A.profile);
  let tm = 0, ts = 0;
  for (let i = SL_DAYS - A.lib.range; i < SL_DAYS; i++) { tm += dd[i].mins; ts += dd[i].sessions; }
  const rows = order.map((i) => ({ name: D.games[i].name, v: win[i].m, value: fmtMinutes(win[i].m), note: `${win[i].s} ${plural(win[i].s, 'session', 'sessions')}` }));
  rangePopup(`Played in the last ${rangeName(A.lib.range)}`, A.lib.range, rows, 'Nothing played in this period.',
    `${order.length} ${plural(order.length, 'game', 'games')} · ${ts} ${plural(ts, 'session', 'sessions')}`, fmtMinutes(tm), C.LOGO_BRIGHT);
}

function optionRows() {
  const g = D.games[A.lib.sel], played = LIST.all[A.lib.sel] && LIST.all[A.lib.sel].s > 0;
  return [
    { label: 'Start game', sub: g.where === W_UNINSTALLED ? 'Not installed' : g.where === W_RETROARCH ? 'Open RetroArch to play it' : 'Closes sleepless and starts it', disabled: g.where === W_UNINSTALLED || g.where === W_RETROARCH },
    { label: `Status: ${g.status >= 0 ? STATUS_NAMES[g.status] : 'Not set'}`, sub: 'Used for the Backloggd export. Press to change.' },
    { label: `Type: ${KIND_NAMES[g.kind]}`, sub: g.kind === K_GAME ? 'Press to file it under homebrew tools or system apps' : g.kind === K_TOOL ? 'Hidden with "Hide tools". Press to change.' : 'Hidden with "Hide system apps". Press to change.' },
    { label: 'Fix playtime', sub: played ? 'Remove a session that ran by mistake' : 'No tracked sessions to fix', disabled: !played },
    { label: 'Hide from Library', sub: 'Still counted in totals. Undo in Settings, Data.' },
    { label: 'Merge a duplicate into this game', sub: g.merged ? 'Has merged games. Undo in Settings, Data.' : 'Same game listed twice? Pick the other one.' },
    { label: "Delete this game's history", sub: played ? 'Asks you to confirm first' : 'No tracked sessions to delete', danger: 1, disabled: !played },
  ];
}

function sidePanel(kicker, title, x0 = 1360) {
  resetHits('rgba(3,8,20,.55)');
  box(x0, 0, 1920 - x0, 1080, 0, '#0b1730', 'box-shadow:0 0 80px rgba(0,0,0,.45)');
  text('R', 16, x0 + 53 - (x0 === 1360 ? 0 : 13), 48, 'L', C.TEXT_MUTED, kicker);
  textFit('L', 32, x0 + 53 - (x0 === 1360 ? 0 : 13), 74, 460, C.TEXT, title);
}

function libOptions() {
  sidePanel('Game options', D.games[A.lib.sel].name);
  optionRows().forEach((r, i) => {
    const y = 148 + i * 83, id = L_ID.OPT_ROW0 + i;
    if (!r.disabled) {
      if (isFocus(id)) { box(1393, y, 495, 75, 16, C.RAISED); focusRing(1393, y, 495, 75, 16); }
      hit(id, 1393, y, 495, 75);
    }
    text('R', 18, 1413, y + 13, 'L', r.disabled ? '#5d6b85' : r.danger ? C.DANGER_FG : C.TEXT, r.label);
    text('R', 14, 1413, y + 41, 'L', C.TEXT_MUTED, r.sub);
  });
  chipW(L_ID.OPT_CLOSE, 1393, 992, 105, 40, 'circle', 'Close', 16);
}

function squash(s) { return s.toLowerCase().replace(/[^a-z0-9\u0080-￿]/g, ''); }
function likelyDuplicate(a, b) {
  if (a.npcomm && a.npcomm === b.npcomm) return true;
  const x = squash(a.name), y = squash(b.name);
  if (x.length < 4 || y.length < 4) return false;
  const n = Math.min(x.length, y.length);
  return x.slice(0, n) === y.slice(0, n);
}
function mergeCands() {
  if (A.lib.sel < 0 || A.lib.sel >= D.games.length) return [];
  const into = D.games[A.lib.sel];
  return D.games.map((g, i) => i).filter((i) => i !== A.lib.sel && D.games[i].where !== W_RETROARCH && D.games[i].where !== W_SYSTEM)
    .sort((p, q) => {
      const a = D.games[p], b = D.games[q], la = likelyDuplicate(into, a), lb = likelyDuplicate(into, b);
      if (la !== lb) return lb - la;
      return a.name.toLowerCase().localeCompare(b.name.toLowerCase()) || a.id.localeCompare(b.id);
    });
}

function listScrollNote(scroll, n, visible, right) {
  if (n > visible) text('R', 15, right, 1000, 'R', C.TEXT_MUTED, `${scroll + 1} to ${Math.min(scroll + visible, n)} of ${n}`);
}

function libMerge() {
  sidePanel('Merge: pick the duplicate of', D.games[A.lib.sel].name);
  const c = mergeCands(), into = D.games[A.lib.sel];
  if (A.lib.sesScroll > c.length - 1) A.lib.sesScroll = Math.max(0, c.length - 1);
  for (let i = A.lib.sesScroll, row = 0; i < c.length && row < SES_VISIBLE; i++, row++) {
    const g = D.games[c[i]], y = 148 + row * 88, id = L_ID.SES0 + row;
    if (isFocus(id)) { box(1393, y, 495, 80, 16, C.RAISED); focusRing(1393, y, 495, 80, 16); }
    let tx = 1413;
    if (A.set.t[ST.ICONS]) { gameIcon(g, 1413, y + 16, 48, 12, 17); tx = 1475; }
    const where = g.where === W_UNINSTALLED ? 'not installed' : g.where === W_EXTERNAL ? 'external drive' : 'installed';
    textFit('R', 18, tx, y + 13, 1868 - tx, C.TEXT, g.name);
    textFit('R', 14, tx, y + 43, 1868 - tx, C.TEXT_MUTED, `${g.id} · ${where}${likelyDuplicate(into, g) ? ' · likely duplicate' : ''}`);
    hit(id, 1393, y, 495, 80);
  }
  if (!c.length) text('R', 17, 1413, 160, 'L', C.TEXT_MUTED, 'No other games to merge.');
  listScrollNote(A.lib.sesScroll, c.length, SES_VISIBLE, 1888);
  chipW(L_ID.SES_BACK, 1393, 992, 105, 40, 'circle', 'Back', 16);
}

function gameSessions() {
  const out = [];
  for (let i = D.sessions.length - 1; i >= 0; i--) {
    const s = D.sessions[i];
    if (s.game === A.lib.sel && sessionIn(D, s, A.profile) && !s.live) out.push(i);
  }
  return out.slice(0, 200);
}

function libSessions() {
  sidePanel('Fix playtime: pick a session to remove', D.games[A.lib.sel].name);
  const idx = gameSessions();
  if (A.lib.sesScroll > idx.length - 1) A.lib.sesScroll = Math.max(0, idx.length - 1);
  const all = A.profile >= profileAll(D) && D.users.length > 1;
  for (let i = A.lib.sesScroll, row = 0; i < idx.length && row < SES_VISIBLE; i++, row++) {
    const s = D.sessions[idx[i]], y = 148 + row * 88, id = L_ID.SES0 + row;
    if (isFocus(id)) { box(1393, y, 495, 80, 16, C.RAISED); focusRing(1393, y, 495, 80, 16); }
    text('R', 18, 1413, y + 13, 'L', C.TEXT, `${shortDayLabel(s.start)}, ${appClock(s.start)} – ${appClock(s.start + s.secs)}`);
    textFit('R', 14, 1413, y + 43, 455, C.TEXT_MUTED, `${fmtSecs(s.secs)}${s.recovered ? ' · ended by power loss' : ''}${all && s.user >= 0 ? ' · ' + D.users[s.user].name : ''}`);
    hit(id, 1393, y, 495, 80);
  }
  listScrollNote(A.lib.sesScroll, idx.length, SES_VISIBLE, 1888);
  chipW(L_ID.SES_BACK, 1393, 992, 105, 40, 'circle', 'Back', 16);
}

function libraryDraw() {
  buildList();
  if (!LIST.g.includes(A.lib.sel) && LIST.g.length && !A.lib.opt) A.lib.sel = LIST.g[0];
  A.lib.scroll = Math.max(0, Math.min(A.lib.scroll, LIST.g.length - ROWS_VISIBLE));
  libHeader();
  libCalendar();
  libList();
  if (!isFocus(L_ID.CAL)) A.lib.calOn = 0;
  if (A.lib.calOn) libDay();
  else libDetails(LIST.g.length ? A.lib.sel : -1);
  if (isFocus(L_ID.CAL)) hints(A.lib.calOn ? [['circle', 'Done with days']] : [['cross', 'Choose a day'], ['circle', 'Back']]);
  else {
    const onGame = ui.focus >= L_ID.ROW0 && ui.focus < L_ID.ROW0 + 600;
    hints([['cross', 'Select'], ['circle', 'Back'], ['triangle', 'Game options'], ['options', 'Start game']].slice(0, onGame ? 4 : 3));
  }
  const ok = A.lib.sel >= 0 && A.lib.sel < D.games.length;
  if (A.lib.pop) libPop();
  else if (A.lib.opt === 1 && ok) libOptions();
  else if (A.lib.opt === 2 && ok) libSessions();
  else if (A.lib.opt === 3 && ok) libMerge();
  else A.lib.opt = 0;
}

function selectPos(pos) {
  A.lib.sel = LIST.g[pos];
  if (pos < A.lib.scroll) A.lib.scroll = pos;
  if (pos >= A.lib.scroll + ROWS_VISIBLE) A.lib.scroll = pos - ROWS_VISIBLE + 1;
  ui.focus = L_ID.ROW0 + pos;
}
const isToolbar = (f) => [L_ID.STORAGE, L_ID.SORT, L_ID.HIDE_SYS, L_ID.HIDE_TOOLS, L_ID.GRAPH].includes(f);
function closePanel() { A.lib.opt = 0; ui.focus = A.lib.returnFocus; }

function runOption(row) {
  const g = D.games[A.lib.sel];
  switch (row) {
    case 0: startGame(A.lib.sel); closePanel(); break;
    case 1: {
      const next = g.status + 1 >= STATUS_NAMES.length ? -1 : g.status + 1;
      STORE.edits.status[g.id] = next;
      g.status = next;
      saveEdits();
      break;
    }
    case 2: {
      const next = (g.kind + 1) % 3;
      STORE.edits.kind[g.id] = next;
      g.kind = next;
      saveEdits();
      break;
    }
    case 3: A.lib.opt = 2; A.lib.sesScroll = 0; ui.focus = L_ID.SES0; break;
    case 4: {
      STORE.edits.hidden[g.id] = 1;
      saveEdits();
      reload();
      toast(`${g.name} is hidden. Show it again in Settings, Data.`);
      closePanel();
      break;
    }
    case 5: A.lib.opt = 3; A.lib.sesScroll = 0; ui.focus = mergeCands().length ? L_ID.SES0 : L_ID.SES_BACK; break;
    case 6: {
      const all = A.profile >= profileAll(D);
      closePanel();
      confirmOpen(CONFIRM.DELETE_GAME, A.lib.sel, "Delete this game's history?",
        `This removes every tracked session of ${g.name}${all ? ' for all users' : ' for ' + profileName(D, A.profile)}. GoldHEN's own play count and your trophies stay. sleepless keeps the original log, so a backup made before still has them.`,
        'Delete history');
      break;
    }
    default:
  }
}

function libraryConfirmed(action, arg, argTime) {
  if (action === CONFIRM.DELETE_SESSION) {
    const s = D.sessions[arg];
    if (!s || s.start !== argTime) { toast('That session is no longer there. Nothing was removed.'); return; }
    STORE.edits.deleted[sessionKey(D, s)] = 1;
    saveEdits();
    reload();
    toast('Session removed.');
  } else if (action === CONFIRM.MERGE) {
    if (arg < 0 || arg >= D.games.length || A.lib.sel < 0 || arg === A.lib.sel) return;
    let f = arg, t = A.lib.sel;
    if (D.games[t].where === W_UNINSTALLED && D.games[f].where !== W_UNINSTALLED) { f = A.lib.sel; t = arg; }
    const same = D.games[f].name === D.games[t].name;
    const from = D.games[f].name + (same ? ` (${D.games[f].id})` : ''), into = D.games[t].name + (same ? ` (${D.games[t].id})` : ''), intoId = D.games[t].id;
    STORE.edits.merges[D.games[f].id] = intoId;
    saveEdits();
    reload();
    A.lib.sel = D.games.findIndex((g) => g.id === intoId);
    toast(`${from} is now part of ${into}. Undo in Settings, Data, Merged games.`);
  } else if (action === CONFIRM.DELETE_GAME) {
    if (arg < 0 || arg >= D.games.length) return;
    const g = D.games[arg];
    STORE.edits.deletedGames.push({ id: g.id, user: A.profile < D.users.length ? A.profile : -1, at: nowSec() });
    saveEdits();
    reload();
    toast(`Deleted the tracked history of ${g.name}.`);
  }
}

function libraryInput(i) {
  const f = ui.focus;
  if (A.lib.pop) {
    if (i === IN.CIRCLE || (i === IN.CROSS && f === L_ID.POP_CLOSE)) { A.lib.pop = 0; ui.focus = A.lib.returnFocus; return 1; }
    if (i === IN.CROSS && f >= L_ID.POP_RANGE0 && f < L_ID.POP_RANGE0 + 5) A.lib.range = RANGES[f - L_ID.POP_RANGE0];
    else if (isDir(i)) uiMove(i);
    return 1;
  }
  if (A.lib.opt && (A.lib.sel < 0 || A.lib.sel >= D.games.length)) A.lib.opt = 0;
  if (A.lib.opt === 2 || A.lib.opt === 3) {
    const merge = A.lib.opt === 3;
    const list = merge ? mergeCands() : gameSessions(), n = list.length;
    if (i === IN.CIRCLE || (i === IN.CROSS && f === L_ID.SES_BACK)) { A.lib.opt = 1; ui.focus = L_ID.OPT_ROW0 + (merge ? 5 : 3); return 1; }
    if (f >= L_ID.SES0 && f < L_ID.SES0 + SES_VISIBLE) {
      const k = A.lib.sesScroll + f - L_ID.SES0;
      if (i === IN.DOWN) {
        if (k + 1 >= n) ui.focus = L_ID.SES_BACK;
        else if (f - L_ID.SES0 + 1 >= SES_VISIBLE) A.lib.sesScroll++;
        else ui.focus = f + 1;
        return 1;
      }
      if (i === IN.UP) {
        if (f > L_ID.SES0) ui.focus = f - 1;
        else if (A.lib.sesScroll > 0) A.lib.sesScroll--;
        return 1;
      }
      if (i === IN.CROSS && k >= 0 && k < n) {
        if (merge) {
          const from = D.games[list[k]], into = D.games[A.lib.sel];
          A.lib.opt = 0;
          ui.focus = A.lib.returnFocus;
          confirmOpen(CONFIRM.MERGE, list[k], 'Merge these games?',
            `${from.name} (${from.id}) is folded into ${into.name} (${into.id}): its sessions, play counts and trophies count as one game, and it leaves the list. Nothing is deleted, and Settings, Data, "Merged games" undoes it.`, 'Merge');
        } else {
          const s = D.sessions[list[k]];
          confirmOpen(CONFIRM.DELETE_SESSION, list[k], 'Remove this session?',
            `The ${fmtSecs(s.secs)} session of ${D.games[s.game].name} on ${shortDayLabel(s.start)} at ${appClock(s.start)} will no longer count anywhere in sleepless.`, 'Remove');
          A.confirm.argTime = s.start;
        }
        return 1;
      }
      return 1;
    }
    if (i === IN.UP && f === L_ID.SES_BACK && n) {
      const last = n - A.lib.sesScroll - 1;
      ui.focus = L_ID.SES0 + Math.min(last, SES_VISIBLE - 1);
      return 1;
    }
    if (isDir(i)) uiMove(i);
    return 1;
  }
  if (A.lib.opt) {
    if (i === IN.OPTIONS) { runOption(0); return 1; }
    if (i === IN.CIRCLE || i === IN.TRIANGLE || (i === IN.CROSS && f === L_ID.OPT_CLOSE)) { closePanel(); return 1; }
    if (i === IN.CROSS && f >= L_ID.OPT_ROW0 && f < L_ID.OPT_ROW0 + 7) runOption(f - L_ID.OPT_ROW0);
    else if (isDir(i)) uiMove(i);
    return 1;
  }

  buildList();
  if (i === IN.R1) { A.lib.graph = A.lib.graph ? 0 : 1; return 1; }
  if (i === IN.OPTIONS) { if (f >= L_ID.ROW0 && f < L_ID.ROW0 + LIST.g.length) startGame(LIST.g[f - L_ID.ROW0]); return 1; }
  if (i === IN.TRIANGLE) {
    if (!LIST.g.length) return 1;
    A.lib.opt = 1;
    A.lib.returnFocus = f;
    ui.focus = L_ID.OPT_ROW0;
    return 1;
  }
  if (f === L_ID.CAL && !A.lib.calOn) {
    if (i === IN.CROSS) { A.lib.calOn = 1; A.lib.hi = SL_DAYS - 1; return 1; }
    if (i === IN.DOWN) { ui.focus = L_ID.STORAGE; return 1; }
    return 0;
  }
  if (f === L_ID.CAL && i === IN.CIRCLE) { A.lib.calOn = 0; return 1; }
  if (f === L_ID.CAL && i === IN.CROSS) return 1;
  if (f === L_ID.CAL && isDir(i)) {
    const hi = A.lib.hi, row = (hi + calOffset()) % 7;
    let next = hi;
    if (i === IN.UP && row > 0 && hi > 0) next = hi - 1;
    if (i === IN.DOWN && row < 6 && hi + 1 < SL_DAYS) next = hi + 1;
    if (i === IN.LEFT && hi - 7 >= 0) next = hi - 7;
    if (i === IN.RIGHT && hi + 7 < SL_DAYS) next = hi + 7;
    A.lib.hi = next;
    return 1;
  }
  if (f >= L_ID.ROW0 && f < L_ID.ROW0 + 600 && (i === IN.UP || i === IN.DOWN)) {
    const pos = f - L_ID.ROW0;
    if (i === IN.DOWN && pos + 1 < LIST.g.length) selectPos(pos + 1);
    else if (i === IN.UP && pos > 0) selectPos(pos - 1);
    else if (i === IN.UP) ui.focus = L_ID.STORAGE;
    return 1;
  }
  if (i === IN.DOWN && isToolbar(f)) {
    if (!A.lib.graph && LIST.g.length) selectPos(Math.max(0, LIST.g.indexOf(A.lib.sel)));
    return 1;
  }
  if (i === IN.UP && isToolbar(f)) { ui.focus = L_ID.CAL; return 1; }
  if (i !== IN.CROSS) return 0;
  switch (f) {
    case L_ID.TILE2:
      A.lib.pop = 1;
      A.lib.returnFocus = f;
      ui.focus = L_ID.POP_RANGE0 + RANGES.indexOf(A.lib.range);
      return 1;
    case L_ID.TILE3: A.lib.t3 = (A.lib.t3 + 1) % 3; return 1;
    case L_ID.TILE4: A.lib.t4 = (A.lib.t4 + 1) % 2; return 1;
    case L_ID.HIDE_SYS: A.set.t[ST.HIDE_SYS] ^= 1; saveSettings(); return 1;
    case L_ID.HIDE_TOOLS: A.set.t[ST.HIDE_TOOLS] ^= 1; saveSettings(); return 1;
    case L_ID.GRAPH: A.lib.graph = A.lib.graph ? 0 : 1; return 1;
    case L_ID.STORAGE: menuOpen(f, LIB_FILTERS, A.lib.filter); return 1;
    case L_ID.SORT: menuOpen(f, LIB_SORTS, A.lib.sort); return 1;
    default:
      if (f >= L_ID.ROW0 && f < L_ID.ROW0 + 600) {
        A.lib.opt = 1;
        A.lib.returnFocus = f;
        ui.focus = L_ID.OPT_ROW0;
        return 1;
      }
      return 0;
  }
}

function libraryPick(owner, index) {
  if (owner === L_ID.STORAGE) A.lib.filter = index;
  else if (owner === L_ID.SORT) { A.lib.sort = index; saveSettings(); }
  A.lib.scroll = 0;
}

// Opens a game in the Library (Cross on an Activity event or a Storage game).
function libraryShowGame(gi) {
  if (gi < 0 || gi >= D.games.length) return;
  const g = D.games[gi];
  A.lib.sel = gi;
  A.lib.filter = 0;
  A.lib.graph = 0;
  A.tab = TAB_LIBRARY;
  if (g.kind === K_SYSTEM && A.set.t[ST.HIDE_SYS]) A.set.t[ST.HIDE_SYS] = 0;
  if (g.kind === K_TOOL && A.set.t[ST.HIDE_TOOLS]) A.set.t[ST.HIDE_TOOLS] = 0;
  if (g.where === W_RETROARCH) A.set.t[ST.RETRO] = 1;
  buildList();
  const pos = LIST.g.indexOf(gi);
  if (pos >= 0) { A.lib.scroll = 0; selectPos(pos); return; }
  ui.focus = ID_TAB0 + TAB_LIBRARY;
  toast(g.hidden ? `${g.name} is hidden from the Library. Show it again in Settings, Data.` : `${g.name} has no history to show in the Library.`);
}

// Mouse: pointing at a row or day selects it, as moving there would.
function libraryPoint(id, day) {
  if (day !== undefined) {
    ui.focus = L_ID.CAL;
    if (A.lib.calOn && A.lib.hi === day) return;
    A.lib.calOn = 1;
    A.lib.hi = day;
    return 'done';
  }
  if (id >= L_ID.ROW0 && id < L_ID.ROW0 + 600 && !A.lib.opt && !A.lib.pop) {
    buildList();
    const pos = id - L_ID.ROW0;
    if (ui.focus !== id) { selectPos(pos); return 'done'; }
  }
  return null;
}
