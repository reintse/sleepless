// Trophies tab: totals by grade, games with progress (or unlocks per month),
// one game's trophy list with hidden trophies revealed on request. Port of
// trophies.c.

'use strict';

const TRO_ID = { UNLOCKED: 100, GRAPH: 101, SHOW: 102, POP_RANGE0: 400, POP_CLOSE: 410, GAME0: 1000, TRO0: 3000 };
const GAMES_TOP = 408, GAME_PITCH = 96, GAMES_VISIBLE = 6, TRO_TOP = 443, TRO_PITCH = 72, TRO_VISIBLE = 7;
const TRO_SHOW = ['All', 'Unlocked', 'Locked'];
const TROPHY_PATH = 'M8 4h8v5a4 4 0 0 1-8 0zM8 6H5a3 3 0 0 0 3 4M16 6h3a3 3 0 0 1-3 4M12 13v4M8 20h8';
const GRADE_COLOR = [null, '#c9d4e6', '#e8c877', '#b9c2cf', '#d09468'];
const GRADE_NAME = ['', 'Platinum', 'Gold', 'Silver', 'Bronze'];
let SETS = [];

function buildSets() {
  SETS = D.trophy_sets.map((t, i) => i).filter((i) => A.profile >= D.users.length || D.trophy_sets[i].user === A.profile)
    .sort((a, b) => {
      const x = D.trophy_sets[a], y = D.trophy_sets[b];
      return y.last - x.last || x.name.toLowerCase().localeCompare(y.name.toLowerCase());
    });
  return SETS.length;
}
function selSet(n) {
  if (n <= 0) return null;
  A.tro.sel = Math.max(0, Math.min(A.tro.sel, n - 1));
  return D.trophy_sets[SETS[A.tro.sel]];
}
function buildTrophies(t) {
  if (!t) return [];
  return t.list.map((x, i) => i).filter((i) => {
    const got = t.list[i].when !== 0;
    return !((A.tro.show === 1 && !got) || (A.tro.show === 2 && got));
  });
}
function unlocksInRange() {
  const since = dayStart(SL_DAYS - A.tro.range), per = [];
  let total = 0;
  for (const si of SETS) {
    const t = D.trophy_sets[si], c = { set: si, n: 0, g: [0, 0, 0, 0, 0] };
    for (const tr of t.list) if (tr.when > 1 && tr.when >= since) { c.n++; c.g[tr.grade]++; }
    if (c.n) { per.push(c); total += c.n; }
  }
  per.sort((a, b) => b.n - a.n);
  return { per, total };
}

function troTiles() {
  const got = [0, 0, 0, 0, 0];
  for (const si of SETS) for (let g = 1; g <= 4; g++) got[g] += D.trophy_sets[si].got_grade[g];
  for (let i = 0; i < 4; i++) {
    const x = Math.floor(56 + i * 364.75 + 0.5), y = 213;
    panel(x, y, 349, 108);
    icon(TROPHY_PATH, x + 23, y + 34, 40, 24, 1.8, GRADE_COLOR[i + 1]);
    text('R', 15, x + 79, y + 18, 'L', C.TEXT_MUTED, GRADE_NAME[i + 1]);
    text('L', 36, x + 79, y + 37, 'L', C.TEXT, String(got[i + 1]));
  }
  const { total } = unlocksInRange();
  tile(1515, 213, 349, `Unlocked, last ${rangeName(A.tro.range)}`, 'Details', String(total), 0, 0, isFocus(TRO_ID.UNLOCKED));
  hit(TRO_ID.UNLOCKED, 1515, 213, 349, 108);
}

function troGames(n) {
  if (!n) {
    textWrap('R', 17, 79, 420, 720, 24, C.TEXT_MUTED, A.profile < D.users.length ? `No trophy data found for ${profileName(D, A.profile)} on this console.` : 'No trophy data found on this console.');
    return;
  }
  A.tro.scroll = Math.max(0, Math.min(A.tro.scroll, n - GAMES_VISIBLE));
  const names = A.profile >= D.users.length && D.users.length > 1;
  for (let i = A.tro.scroll; i < n && i < A.tro.scroll + GAMES_VISIBLE; i++) {
    const g = D.trophy_sets[SETS[i]], x = 71, y = GAMES_TOP + GAME_PITCH * (i - A.tro.scroll), w = 741, focus = isFocus(TRO_ID.GAME0 + i);
    if (i === A.tro.sel) {
      box(x, y, w, 90, 18, C.ROW_SELECTED);
      if (focus) focusRing(x, y, w, 90, 18); else strokeBox(x, y, w, 90, 18, 2, C.SELECTED_EDGE);
    }
    let tx = 149;
    if (A.set.t[ST.ICONS]) {
      const gg = g.game >= 0 && g.game < D.games.length ? D.games[g.game] : makeGame({ id: g.npcomm, name: g.name, where: W_UNINSTALLED });
      gameIcon(gg, 91, y + 23, 44, 12, 16);
    } else tx = 91;
    const pct = g.total ? Math.round(100 * g.got / g.total) : 0;
    const sub = `${g.got} of ${g.total}${names && g.user >= 0 ? ' · ' + D.users[g.user].name : ''} · ${g.last ? 'last unlocked ' + dateLabel(g.last) : 'nothing unlocked yet'}`;
    textFit('S', 18, tx, y + 13, 720 - tx, C.TEXT, g.name);
    text('L', 20, 792, y + 11, 'R', C.TEXT, `${pct}%`);
    bar(tx, y + 46, 792 - tx, 6, 3, pct / 100, C.CAL[0], C.LOGO_BRIGHT);
    textFit('R', 14, tx, y + 58, 792 - tx, C.TEXT_MUTED, sub);
    hit(TRO_ID.GAME0 + i, x, y, w, 90);
  }
  if (n > GAMES_VISIBLE) text('R', 14, 690, 368, 'R', C.TEXT_MUTED, `${A.tro.scroll + 1} to ${A.tro.scroll + GAMES_VISIBLE} of ${n}`);
}

function troMonths() {
  const now = monthKey(TODAY + 43200), ym = [], m = new Array(12).fill(0);
  for (let i = 0; i < 12; i++) ym.push(now - (11 - i));
  for (const si of SETS) for (const tr of D.trophy_sets[si].list) {
    if (tr.when <= 1) continue;
    const k = monthKey(tr.when) - ym[0];
    if (k >= 0 && k < 12) m[k]++;
  }
  const mmax = Math.max(1, ...m);
  text('R', 15, 71, 413, 'L', C.TEXT_MUTED, `Trophies per month, ${SL_MON[ym[0] % 12]} ${Math.floor(ym[0] / 12)} to ${SL_MON[ym[11] % 12]} ${Math.floor(ym[11] / 12)}`);
  for (let i = 0; i < 12; i++) {
    const cx = 71 + 741 / 12 * (i + 0.5), h = Math.max(4, Math.round(m[i] / mmax * 330));
    box(cx - 22, 969 - h, 44, h, h < 20 ? h / 2 : 10, '#e8c877');
    text('R', 14, cx, 969 - h - 28, 'C', C.TEXT, String(m[i]));
    text('R', 13, cx, 977, 'C', C.TEXT_MUTED, SL_MON[ym[i] % 12]);
  }
}

function troList(n) {
  panel(847, 341, 1017, 669);
  select(TRO_ID.SHOW, 1674, 360, 163, 42, 'Show', TRO_SHOW[A.tro.show]);
  const g = selSet(n);
  if (!g) {
    text('L', 28, 874, 358, 'L', C.TEXT, 'No trophies yet');
    text('R', 15, 874, 412, 'L', C.TEXT_MUTED, 'Trophies appear here once a game with trophies has been started.');
    return;
  }
  textFit('L', 28, 874, 358, 780, C.TEXT, g.name);
  text('R', 15, 874, 412, 'L', C.TEXT_MUTED, `${g.got} of ${g.total} unlocked · ${g.total ? Math.round(100 * g.got / g.total) : 0}%`);
  const idx = buildTrophies(g), cnt = idx.length;
  A.tro.listScroll = Math.max(0, Math.min(A.tro.listScroll, cnt - TRO_VISIBLE));
  if (!cnt) { text('R', 17, 874, TRO_TOP + 6, 'L', C.TEXT_MUTED, A.tro.show === 1 ? 'None unlocked yet.' : 'All of them are unlocked.'); return; }
  for (let k = A.tro.listScroll; k < cnt && k < A.tro.listScroll + TRO_VISIBLE; k++) {
    const t = g.list[idx[k]], y = TRO_TOP + (k - A.tro.listScroll) * TRO_PITCH, got = t.when !== 0, focus = isFocus(TRO_ID.TRO0 + k);
    const op = got || focus ? 1 : 0.75;
    box(874, y, 963, 64, 16, focus ? C.ROW_SELECTED : got ? C.RAISED : '#0f1c39', `opacity:${focus || got ? 1 : op}`);
    if (focus) focusRing(874, y, 963, 64, 16);
    out(`<div class="b" style="left:0;top:0;opacity:${op}">`);
    icon(TROPHY_PATH, 890, y + 17, 30, 24, 1.8, got ? GRADE_COLOR[t.grade] : '#4a5a7a');
    const secret = t.hidden && !got && !t.revealed;
    const when = t.when > 1 ? dateTimeLabel(t.when, A.set.s[SS.CLOCK] === 1) : got ? 'Unlocked' : 'Locked';
    const ww = textWidth('R', 15, when);
    textFit('S', 17, 936, y + 9, 1821 - ww - 30 - 936, C.TEXT, secret ? 'Hidden trophy' : t.name);
    textFit('R', 14, 936, y + 34, 1821 - ww - 30 - 936, C.TEXT_MUTED, `${GRADE_NAME[t.grade]} · ${secret ? 'Press Cross to reveal it' : t.desc}`);
    text('R', 15, 1821, y + 21, 'R', C.TEXT_SOFT, when);
    out('</div>');
    hit(TRO_ID.TRO0 + k, 874, y, 963, 64);
  }
  if (cnt > TRO_VISIBLE) text('R', 14, 1655, 372, 'R', C.TEXT_MUTED, `${A.tro.listScroll + 1} to ${A.tro.listScroll + TRO_VISIBLE} of ${cnt}`);
}

function troPop() {
  const { per, total } = unlocksInRange();
  const lower = ['', 'platinum', 'gold', 'silver', 'bronze'];
  const rows = per.map((p) => ({
    name: D.trophy_sets[p.set].name, v: p.n, value: `${p.n} ${plural(p.n, 'trophy', 'trophies')}`, noteLeft: true,
    note: [1, 2, 3, 4].filter((k) => p.g[k]).map((k) => `${p.g[k]} ${lower[k]}`).join(', '),
  }));
  rangePopup(`Trophies, last ${rangeName(A.tro.range)}`, A.tro.range, rows, 'No trophies unlocked in this period.',
    `${per.length} ${plural(per.length, 'game', 'games')}`, `${total} ${plural(total, 'trophy', 'trophies')}`, '#e8c877');
}

const inTroList = (f) => f >= TRO_ID.TRO0 && f < TRO_ID.TRO0 + 1024;

function trophiesDraw() {
  const n = buildSets();
  pageTitle('Trophies', `${profileName(D, A.profile)} · read from this console's trophy database`);
  troTiles();
  panel(56, 341, 771, 669);
  text('S', 20, 77, 360, 'L', C.TEXT, 'Games');
  if (A.tro.graph) chipW(TRO_ID.GRAPH, 722, 358, 84, 36, 'r1', 'List', 15);
  else chipW(TRO_ID.GRAPH, 706, 358, 100, 36, 'r1', 'Graph', 15);
  if (A.tro.graph) troMonths(); else troGames(n);
  troList(n);
  if (inTroList(ui.focus)) {
    const gs = selSet(n), idx = buildTrophies(gs), k = ui.focus - TRO_ID.TRO0;
    const t = gs && k >= 0 && k < idx.length ? gs.list[idx[k]] : null;
    hints(t && t.hidden && !t.when ? [['cross', 'Reveal or hide'], ['circle', 'Back to games']] : [['circle', 'Back to games']]);
  } else {
    const onGame = ui.focus >= TRO_ID.GAME0 && ui.focus < TRO_ID.GAME0 + n;
    hints([['cross', 'Show its trophies'], ['circle', 'Back'], ['options', 'Start game']].slice(0, onGame ? 3 : 2));
  }
  if (A.tro.pop) troPop();
}

function troSelectGame(i) {
  if (i !== A.tro.sel) A.tro.listScroll = 0;
  A.tro.sel = i;
  if (i < A.tro.scroll) A.tro.scroll = i;
  if (i >= A.tro.scroll + GAMES_VISIBLE) A.tro.scroll = i - GAMES_VISIBLE + 1;
  ui.focus = TRO_ID.GAME0 + i;
}
function troEnterList(n) {
  const cnt = buildTrophies(selSet(n)).length;
  if (!cnt) return 0;
  if (A.tro.listScroll >= cnt) A.tro.listScroll = 0;
  ui.focus = TRO_ID.TRO0 + A.tro.listScroll;
  return 1;
}

function trophiesInput(i) {
  const n = buildSets();
  if (A.tro.pop) {
    if (i === IN.CIRCLE || (i === IN.CROSS && ui.focus === L_ID.POP_CLOSE)) { A.tro.pop = 0; ui.focus = A.tro.returnFocus; return 1; }
    if (i === IN.CROSS && ui.focus >= L_ID.POP_RANGE0 && ui.focus < L_ID.POP_RANGE0 + 5) A.tro.range = RANGES[ui.focus - L_ID.POP_RANGE0];
    else if (isDir(i)) uiMove(i);
    return 1;
  }
  const f = ui.focus;
  if (i === IN.OPTIONS) {
    if (f >= TRO_ID.GAME0 && f < TRO_ID.GAME0 + n) {
      const t = D.trophy_sets[SETS[f - TRO_ID.GAME0]];
      if (t.game >= 0) startGame(t.game); else toast(`${t.name} is not installed.`);
    }
    return 1;
  }
  if (i === IN.R1) {
    A.tro.graph ^= 1;
    if (A.tro.graph && f >= TRO_ID.GAME0 && f < TRO_ID.GAME0 + 600) ui.focus = TRO_ID.GRAPH;
    return 1;
  }
  if (inTroList(f)) {
    const gs = selSet(n), idx = buildTrophies(gs), k = f - TRO_ID.TRO0;
    if (i === IN.CIRCLE || i === IN.LEFT) {
      if (A.tro.graph) ui.focus = TRO_ID.GRAPH; else troSelectGame(A.tro.sel);
      return 1;
    }
    if (i === IN.DOWN) {
      if (k + 1 < idx.length) {
        ui.focus = f + 1;
        if (k + 1 >= A.tro.listScroll + TRO_VISIBLE) A.tro.listScroll = k + 2 - TRO_VISIBLE;
      }
      return 1;
    }
    if (i === IN.UP) {
      if (k > 0) { ui.focus = f - 1; if (k - 1 < A.tro.listScroll) A.tro.listScroll = k - 1; }
      else ui.focus = TRO_ID.SHOW;
      return 1;
    }
    if (i === IN.CROSS && k >= 0 && k < idx.length) {
      const t = gs.list[idx[k]];
      if (t.hidden && !t.when) {
        t.revealed = t.revealed ? 0 : 1;
        const key = `${gs.user}|${gs.npcomm}|${idx[k]}`;
        if (t.revealed) STORE.edits.revealed[key] = 1; else delete STORE.edits.revealed[key];
      }
      return 1;
    }
    return i === IN.RIGHT ? 1 : 0;
  }
  if (f >= TRO_ID.GAME0 && f < TRO_ID.GAME0 + 600) {
    const k = f - TRO_ID.GAME0;
    if (i === IN.UP || i === IN.DOWN) {
      const next = k + (i === IN.DOWN ? 1 : -1);
      if (next >= 0 && next < n) troSelectGame(next);
      else if (next < 0) ui.focus = TRO_ID.GRAPH;
      return 1;
    }
    if (i === IN.CROSS || i === IN.RIGHT) {
      A.tro.sel = k;
      if (!troEnterList(n) && i === IN.CROSS) toast(A.tro.show === 1 ? 'No trophies unlocked in this game yet.' : 'Nothing to show with this filter.');
      return 1;
    }
  }
  if (f === TRO_ID.GRAPH && i === IN.DOWN && !A.tro.graph && n) { troSelectGame(A.tro.sel < n ? A.tro.sel : 0); return 1; }
  if (f === TRO_ID.SHOW && i === IN.DOWN) { troEnterList(n); return 1; }
  if (f === TRO_ID.SHOW && i === IN.LEFT && n && !A.tro.graph) { troSelectGame(A.tro.sel); return 1; }
  if (i !== IN.CROSS) return 0;
  if (f === TRO_ID.UNLOCKED) {
    A.tro.pop = 1;
    A.tro.returnFocus = f;
    ui.focus = L_ID.POP_RANGE0 + RANGES.indexOf(A.tro.range);
    return 1;
  }
  if (f === TRO_ID.GRAPH) { A.tro.graph ^= 1; return 1; }
  if (f === TRO_ID.SHOW) { menuOpen(f, TRO_SHOW, A.tro.show); return 1; }
  return 0;
}

function trophiesPick(owner, index) {
  if (owner === TRO_ID.SHOW) { A.tro.show = index; A.tro.listScroll = 0; }
}

function trophiesPoint(id) {
  if (id >= TRO_ID.GAME0 && id < TRO_ID.GAME0 + 600 && !A.tro.pop && ui.focus !== id) {
    buildSets();
    troSelectGame(id - TRO_ID.GAME0);
    return 'done';
  }
  return null;
}
