// Activity tab: a timeline (or playtime per week), next milestones and the
// last 14 days by user. Port of activity.c.

'use strict';

const ACT_ID = { SHOW: 100, GRAPH: 101, EVENT0: 1000 };
const ACT_TYPES = ['Everything', 'Trophies', 'Play sessions', 'Milestones', 'Installs and updates'];
const E_TROPHY = 0, E_SESSION = 1, E_MILESTONE = 2, E_SYSTEM = 3;
const FEED_TOP = 282, FEED_BOT = 986, MAX_EVENTS = 300;
let EVENTS = [];

function buildEvents() {
  const all = [];
  const push = (t, type, who, action, thing, game, extra) => { if (t > 1) all.push({ t, type, who, action, thing, game, extra }); };
  const acc = {};
  const marks = [10, 25, 50, 100, 250, 500, 1000];
  for (const s of D.sessions) {
    if (!sessionIn(D, s, A.profile)) continue;
    const name = D.games[s.game].name, t = fmtMinutes(Math.floor((s.secs + 30) / 60));
    push(s.start, E_SESSION, s.user, s.live ? 'is playing' : 'played', name, s.game, s.live ? `(${t} so far)` : `for ${t}`);
    if (s.user >= 0) {
      const key = s.user + '|' + s.game, before = acc[key] || 0, after = before + s.secs;
      acc[key] = after;
      for (const m of marks)
        if (before < m * 3600 && after >= m * 3600) push(s.start + s.secs, E_MILESTONE, s.user, 'reached', `${m} hours`, s.game, `in ${name}`);
    }
  }
  if (A.profile < D.users.length) {
    const dd = days(D, A.profile), cur = streakCurrent(dd), best = streakLongest(dd);
    if (cur >= 3 && cur === best) {
      const last = dd[SL_DAYS - 1].sessions ? SL_DAYS - 1 : SL_DAYS - 2;
      push(dayStart(last) + 1, E_MILESTONE, A.profile, 'reached a', `${cur}-day play streak`, -1, '(a new best)');
    }
  }
  for (const ts of D.trophy_sets) {
    if (A.profile < D.users.length && ts.user !== A.profile) continue;
    for (const tr of ts.list) if (tr.when > 1) push(tr.when, E_TROPHY, ts.user, 'earned', tr.name, ts.game, `in ${ts.name}`);
  }
  D.games.forEach((g, i) => {
    if (g.sys || g.where === W_UNINSTALLED || g.where === W_RETROARCH) return;
    if (g.installed) push(g.installed, E_SYSTEM, -1, '', g.name, i, 'was installed');
    if (g.updated) push(g.updated, E_SYSTEM, -1, '', g.name, i, g.ver ? `was updated to version ${g.ver}` : 'was updated');
  });
  all.sort((a, b) => b.t - a.t);
  const want = [null, E_TROPHY, E_SESSION, E_MILESTONE, E_SYSTEM][A.act.type];
  EVENTS = all.filter((e) => want === null || e.type === want).slice(0, MAX_EVENTS);
  return EVENTS;
}

function groupOf(e) {
  const day = dayOf(e.t);
  return day === SL_DAYS - 1 ? 'Today' : day === SL_DAYS - 2 ? 'Yesterday' : 'Earlier';
}
function eventTime(e) {
  const day = dayOf(e.t);
  return day >= SL_DAYS - 2 ? appClock(e.t) : `${shortDayLabel(e.t)}, ${appClock(e.t)}`;
}
function eventIcon(type, x, y) {
  const tint = ['#3a3014', '#16295a', '#0f3a3a', '#23293a'][type];
  box(x, y, 40, 40, 20, tint);
  const paths = [
    ['M8 4h8v5a4 4 0 0 1-8 0zM8 6H5a3 3 0 0 0 3 4M16 6h3a3 3 0 0 1-3 4M12 13v4M8 20h8', '#e8c877'],
    ['M8 5l11 7-11 7z', '#9cc4ff'],
    ['M5 21V4M5 4h11l-2 4 2 4H5', '#7fd6c4'],
    ['M12 4v11M7 10l5 5 5-5M5 20h14', '#c3cbd8'],
  ][type];
  icon(paths[0], x + 10, y + 10, 20, 24, 2, paths[1]);
}

function layoutFeed(ev) {
  const items = [];
  let y = 290, grp = null;
  ev.forEach((e, i) => {
    const g = groupOf(e);
    if (grp !== g) {
      if (grp) y += 8;
      items.push({ y, header: true, ev: i });
      y += 28;
      grp = g;
    }
    items.push({ y, header: false, ev: i });
    y += 62;
  });
  return items;
}

function drawFeed() {
  const ev = buildEvents(), items = layoutFeed(ev);
  if (!ev.length) { text('R', 17, 87, 300, 'L', C.TEXT_MUTED, 'Nothing to show for this filter.'); return; }
  out(`<div class="clip" style="left:57px;top:${FEED_TOP}px;width:1207px;height:${FEED_BOT - FEED_TOP}px"><div style="position:absolute;left:-57px;top:${-FEED_TOP}px">`);
  for (const it of items) {
    const y = it.y - A.act.scroll;
    if (y > FEED_BOT || y + 56 < FEED_TOP) continue;
    const e = ev[it.ev];
    if (it.header) { text('S', 14, 87, y, 'L', C.TEXT_MUTED, groupOf(e).toUpperCase(), { ls: 1.12 }); continue; }
    const id = ACT_ID.EVENT0 + it.ev, focus = isFocus(id);
    box(81, y, 1159, 56, 16, focus ? C.RAISED : C.ROW);
    if (focus) focusRing(81, y, 1159, 56, 16);
    eventIcon(e.type, 93, y + 8);
    let x = 149;
    const at = eventTime(e), right = 1228 - textWidth('R', 15, at) - 24;
    const lead = e.who >= 0 ? `${profileName(D, e.who)} ${e.action} ` : e.type !== E_SYSTEM ? `Someone ${e.action} ` : '';
    if (lead) x += text('R', 17, x, y + 15, 'L', C.TEXT, lead);
    x += text('S', 17, x, y + 15, 'L', C.TEXT, e.thing, { maxw: right - x });
    x += textWidth('R', 17, ' ');
    if (x < right - 20) textFit('R', 17, x, y + 15, right - x, C.TEXT, e.extra);
    text('R', 15, 1228, y + 17, 'R', C.TEXT_MUTED, at);
    if (y >= FEED_TOP && y + 56 <= FEED_BOT) hit(id, 81, y, 1159, 56);
  }
  out('</div></div>');
}

function drawWeeks() {
  const dd = days(D, A.profile);
  text('R', 15, 81, 287, 'L', C.TEXT_MUTED, 'Playtime per week, last 12 weeks');
  const m = [];
  for (let k = 11; k >= 0; k--) {
    const end = SL_DAYS - 1 - 7 * k;
    let sum = 0;
    for (let i = end - 6; i <= end; i++) sum += dd[i].mins;
    m.push(sum);
  }
  const wmax = Math.max(1, ...m);
  for (let i = 0; i < 12; i++) {
    const start = SL_DAYS - 1 - 7 * (11 - i) - 6, cx = 81 + 1159 / 12 * (i + 0.5);
    const h = Math.max(4, Math.round(m[i] / wmax * 360));
    box(cx - 28, 967 - h, 56, h, h < 20 ? h / 2 : 10, C.LOGO_BRIGHT);
    text('R', 14, cx, 967 - h - 28, 'C', C.TEXT, m[i] >= 60 || m[i] === 0 ? `${Math.round(m[i] / 60)}h` : `${m[i]}m`);
    const d = new Date((dayStart(start) + 43200) * 1000);
    text('R', 13, cx, 975, 'C', C.TEXT_MUTED, `${d.getDate()} ${SL_MON[d.getMonth()]}`);
  }
}

function nextMark(hrs) {
  for (const m of [10, 25, 50, 100, 250, 500, 1000, 2500]) if (hrs < m) return m;
  return (Math.floor(hrs / 1000) + 1) * 1000;
}

function drawSide() {
  const dd = days(D, A.profile), all = breakdown(D, A.profile, 0), now = streakCurrent(dd), goals = [];
  const top = D.games.map((g, i) => i).filter((i) => all[i].m > 0 && !D.games[i].sys).sort((a, b) => all[b].m - all[a].m || a - b).slice(0, 2);
  for (const gi of top) {
    const hrs = all[gi].m / 60, target = nextMark(hrs);
    goals.push({ label: `${D.games[gi].name}: ${target} hours`, left: `${fmtMinutes(target * 60 - all[gi].m)} to go`, f: hrs / target });
  }
  const sgoal = now < 7 ? 7 : now < 14 ? 14 : now < 30 ? 30 : (Math.floor(now / 30) + 1) * 30;
  if (now > 0) goals.push({ label: `Play streak: ${sgoal} days`, left: `${sgoal - now} ${plural(sgoal - now, 'day', 'days')} to go`, f: now / sgoal });
  else goals.push({ label: 'Play streak', left: 'Play today to start one', f: 0 });
  let best = null;
  for (const t of D.trophy_sets) {
    if ((A.profile < D.users.length && t.user !== A.profile) || t.got === 0 || t.got >= t.total || !t.total) continue;
    if (!best || t.got / t.total > best.got / best.total) best = t;
  }
  if (best) {
    const left = best.total - best.got;
    goals.push({ label: `${best.name}: every trophy`, left: `${left} ${plural(left, 'trophy', 'trophies')} to go`, f: best.got / best.total });
  }
  const h1 = 74 + 50 * goals.length;
  panel(1285, 213, 579, h1);
  text('S', 22, 1310, 232, 'L', C.TEXT, 'Next milestones');
  goals.forEach((g, i) => {
    const y = 280 + 50 * i, lw = textWidth('R', 16, g.left);
    textFit('R', 16, 1310, y, 1839 - lw - 16 - 1310, C.TEXT, g.label);
    text('R', 16, 1839, y, 'R', C.TEXT_MUTED, g.left);
    bar(1310, y + 28, 529, 8, 4, Math.round(Math.min(g.f, 1) * 100) / 100, C.RAISED, '#7fd6c4');
  });
  const nu = D.users.length;
  const um = D.users.map((u, p) => { const ud = days(D, p); let s = 0; for (let i = SL_DAYS - 14; i < SL_DAYS; i++) s += ud[i].mins; return s; });
  const order = D.users.map((u, p) => p).sort((a, b) => um[b] - um[a] || a - b);
  const rows = Math.min(nu, 6), y2 = 213 + h1 + 20;
  panel(1285, y2, 579, 74 + 46 * (rows || 1));
  text('S', 22, 1310, y2 + 19, 'L', C.TEXT, 'Last 14 days by user');
  if (!rows) text('R', 17, 1310, y2 + 71, 'L', C.TEXT_MUTED, 'No users found.');
  const umax = Math.max(1, ...um), cols = ['#4c8dff', '#a98be0', '#6fcfa8', '#e0a070'];
  for (let r = 0; r < rows; r++) {
    const p = order[r], y = y2 + 67 + 46 * r;
    box(1310, y, 32, 32, 16, AVATARS[p % 4]);
    text('B', 15, 1326, y + 6, 'C', C.TEXT, profileInitials(D, p));
    textFit('R', 17, 1356, y + 4, 84, C.TEXT, profileName(D, p));
    bar(1450, y + 11, 295, 10, 5, Math.round(um[p] / umax * 100) / 100, C.RAISED, cols[p % 4]);
    text('R', 17, 1839, y + 4, 'R', C.TEXT, fmtMinutes(um[p]));
  }
}

function activityDraw() {
  pageTitle('Activity', `What happened on ${D.console_name} · ${A.profile >= profileAll(D) ? 'all users' : profileName(D, A.profile)}`);
  panel(56, 213, 1209, 797);
  select(ACT_ID.SHOW, 81, 230, 235, 42, 'Show', ACT_TYPES[A.act.type]);
  if (A.act.graph) chipW(ACT_ID.GRAPH, 1156, 233, 84, 36, 'r1', 'List', 15);
  else chipW(ACT_ID.GRAPH, 1140, 233, 100, 36, 'r1', 'Graph', 15);
  if (A.act.graph) drawWeeks(); else drawFeed();
  drawSide();
  const onEvent = ui.focus >= ACT_ID.EVENT0 && ui.focus < ACT_ID.EVENT0 + MAX_EVENTS;
  hints([['cross', 'Open game'], ['circle', 'Back'], ['options', 'Start game']].slice(0, onEvent ? 3 : 2));
}

function activityInput(i) {
  const f = ui.focus;
  if (i === IN.R1) { A.act.graph ^= 1; A.act.scroll = 0; return 1; }
  if (i === IN.OPTIONS) {
    if (f >= ACT_ID.EVENT0 && f < ACT_ID.EVENT0 + MAX_EVENTS) {
      const ev = buildEvents(), e = ev[f - ACT_ID.EVENT0];
      if (e && e.game >= 0) startGame(e.game);
    }
    return 1;
  }
  if (f >= ACT_ID.EVENT0 && f < ACT_ID.EVENT0 + MAX_EVENTS && (i === IN.UP || i === IN.DOWN)) {
    const ev = buildEvents(), items = layoutFeed(ev);
    const next = f - ACT_ID.EVENT0 + (i === IN.DOWN ? 1 : -1);
    if (next < 0) { A.act.scroll = 0; ui.focus = ACT_ID.SHOW; return 1; }
    if (next >= ev.length) return 1;
    items.forEach((it, k) => {
      if (it.header || it.ev !== next) return;
      const top = it.y - (k > 0 && items[k - 1].header ? 28 : 0);
      if (top - A.act.scroll < FEED_TOP + 8) A.act.scroll = top - FEED_TOP - 8;
      if (it.y + 56 - A.act.scroll > FEED_BOT) A.act.scroll = it.y + 56 - FEED_BOT;
      if (A.act.scroll < 0) A.act.scroll = 0;
    });
    ui.focus = ACT_ID.EVENT0 + next;
    return 1;
  }
  if (i !== IN.CROSS) return 0;
  if (f === ACT_ID.SHOW) { menuOpen(f, ACT_TYPES, A.act.type); return 1; }
  if (f === ACT_ID.GRAPH) { A.act.graph ^= 1; A.act.scroll = 0; return 1; }
  if (f >= ACT_ID.EVENT0 && f < ACT_ID.EVENT0 + MAX_EVENTS) {
    const e = buildEvents()[f - ACT_ID.EVENT0];
    if (e && e.game >= 0) { A.tabFocus[TAB_ACTIVITY] = f; libraryShowGame(e.game); }
    return 1;
  }
  return 0;
}

function activityPick(owner, index) {
  if (owner === ACT_ID.SHOW) { A.act.type = index; A.act.scroll = 0; saveSettings(); }
}
