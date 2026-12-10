// sleepless 1.00 in the browser: the example data and everything worked out
// from it. A port of app/source/ui/data_demo.c and data.c: the same two users,
// the same year of evenings and the same trophy sets, plus a few titles that
// show off merging duplicates and the homebrew tools list.
//
// Edits (hidden games, statuses, types, merges, removed sessions) are applied
// when the data is read, like edits.txt on the console.

'use strict';

const SL_DAYS = 365;
const DAY = 86400;
const SL_MON = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
const SL_DOW = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'];
const W_INTERNAL = 0, W_EXTERNAL = 1, W_UNINSTALLED = 2, W_RETROARCH = 3, W_SYSTEM = 4;
const K_GAME = 0, K_TOOL = 1, K_SYSTEM = 2;
const GRADE_PLATINUM = 1, GRADE_GOLD = 2, GRADE_SILVER = 3, GRADE_BRONZE = 4;
const STATUS_NAMES = ['Playing', 'Completed', 'Shelved', 'Abandoned', 'Backlog'];

// Covers: official PlayStation Store pack shots, loaded straight from Sony's
// image server (the same art the console shows as each game's icon). They are
// not copied into this repository. A cover that does not load falls back to
// the game's coloured initials, as on the console.
const COVERS = {
  CUSA00900: 'https://image.api.playstation.com/vulcan/img/rnd/202010/2614/KKLEVc2SIIgrFVjsZChZJk1d.jpg',
  CUSA03173: 'https://image.api.playstation.com/vulcan/img/rnd/202010/2614/KKLEVc2SIIgrFVjsZChZJk1d.jpg',
  CUSA08519: 'https://image.api.playstation.com/cdn/UP1004/CUSA03041_00/Hpl5MtwQgOVF9vJqlfui6SDB5Jl4oBSq.png',
  CUSA07408: 'https://image.api.playstation.com/vulcan/img/rnd/202010/2217/LsaRVLF2IU2L1FNtu9d3MKLq.jpg',
  CUSA11456: 'https://image.api.playstation.com/vulcan/img/rnd/202108/2722/3wDOPP4zx5BlgC92769iQcYM.jpg',
  CUSA00552: 'https://image.api.playstation.com/vulcan/img/rnd/202011/1020/FKgazVvG7BcWouCr39mIiXkW.png',
  CUSA03543: 'https://image.api.playstation.com/gs2-sec/appkgo/prod/CUSA07934_00/1/i_86738fdff2930f7a7b66cb3a5007df894268a86782fa2788679fd23c4341488a/i/icon0.png',
  CUSA05571: 'https://image.api.playstation.com/vulcan/ap/rnd/202211/1412/5YlA3POEEpaAJsUq3eg6U8d6.png',
  CUSA07325: 'https://image.api.playstation.com/vulcan/img/rnd/202009/3000/C14XMwZBi6CYKOacUDf6EzEs.jpg',
  // Classics have no PS4 store art: these are the box scans RetroArch itself uses (libretro-thumbnails).
  CUSA09422: 'https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation/master/Named_Boxarts/Spyro%20the%20Dragon%20(USA).png',
  CUSA10872: 'https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation_Portable/master/Named_Boxarts/Daxter%20(USA).png',
  'RA-0000demo': 'https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Super_Nintendo_Entertainment_System/master/Named_Boxarts/Super%20Metroid%20(Japan,%20USA)%20(En,Ja).png',
};

// Mockup colours for the initials, then a palette picked from the name.
const ICON_COLORS = {
  'Bloodborne': ['Bb', '#3a2d52', '#d7c8f0'],
  'Red Dead Redemption 2': ['RD', '#5a2a1c', '#f4c3a8'],
  'God of War': ['GW', '#24365c', '#b9d0f5'],
  'Ghost of Tsushima': ['GT', '#4d3a14', '#f0d89a'],
  'The Last of Us Remastered': ['LU', '#1f3d33', '#a8e0c8'],
  'Super Metroid (SNES)': ['SM', '#3d2350', '#e2b8f5'],
  'The Witcher 3': ['W3', '#40291c', '#e8c4a4'],
  'Horizon Zero Dawn': ['HZ', '#173d4a', '#a8dcef'],
  'Media Player': ['MP', '#2a3142', '#c3cbd8'],
  'Jak and Daxter (PS2)': ['JD', '#4a3a12', '#f2d98c'],
  'Spyro the Dragon (PS1)': ['Sp', '#3b1f4f', '#dcb4f7'],
  'Daxter (PSP)': ['Dx', '#47301a', '#f0c89c'],
};
const PALETTE = [
  ['#3a2d52', '#d7c8f0'], ['#5a2a1c', '#f4c3a8'], ['#24365c', '#b9d0f5'], ['#4d3a14', '#f0d89a'],
  ['#1f3d33', '#a8e0c8'], ['#3d2350', '#e2b8f5'], ['#40291c', '#e8c4a4'], ['#173d4a', '#a8dcef'],
  ['#4a3a12', '#f2d98c'], ['#47301a', '#f0c89c'],
];

function iconColors(name) {
  if (ICON_COLORS[name]) return ICON_COLORS[name];
  let p = name.startsWith('The ') && name.length > 4 ? name.slice(4) : name;
  const isw = (ch) => /[A-Za-z0-9]/.test(ch);
  let a = '', b = '', word = false;
  for (const ch of p) {
    if (b) break;
    if (isw(ch) && !word) { if (!a) a = ch; else b = ch; }
    word = isw(ch);
  }
  if (a && !b) for (const ch of p) if (isw(ch) && ch !== a) { b = ch; break; }
  if (!a) a = '?';
  a = a.toUpperCase();
  let h = 5381;
  for (let i = 0; i < name.length; i++) h = (Math.imul(h, 33) + name.charCodeAt(i)) >>> 0;
  const k = PALETTE[h % PALETTE.length];
  return [a + b, k[0], k[1]];
}

function mix(h) {
  h = h >>> 0;
  h ^= h >>> 13;
  h = Math.imul(h, 0x5bd1e995) >>> 0;
  h ^= h >>> 15;
  return h >>> 0;
}

// ---------------------------------------------------------------------------
// Time

function localMidnight(t) {
  const d = new Date(t * 1000);
  d.setHours(0, 0, 0, 0);
  return Math.floor(d.getTime() / 1000);
}
let TODAY = localMidnight(Date.now() / 1000);
// The example data is one evening of play that ends at 23:12, so the demo's
// clock starts at 23:15 on today's date and runs from there (stopping before
// midnight), which keeps every example session in the past.
const DEMO_T0 = Date.now();
function nowMs() { return Math.min((TODAY + 23 * 3600 + 15 * 60) * 1000 + (Date.now() - DEMO_T0), (TODAY + 23 * 3600 + 59 * 60) * 1000); }
function nowSec() { return Math.floor(nowMs() / 1000); }

function dayStart(day) {
  const d = new Date(TODAY * 1000);
  d.setDate(d.getDate() - (SL_DAYS - 1 - day));
  return Math.floor(d.getTime() / 1000);
}
function dayOf(t) {
  return SL_DAYS - 1 - Math.round((TODAY - localMidnight(t)) / DAY);
}
function dowOf(t) { return (new Date(t * 1000).getDay() + 6) % 7; }
function dayDow(day) { return dowOf(dayStart(day) + 43200); }
function pad2(n) { return n < 10 ? '0' + n : '' + n; }
function dayLabel(day) {
  const d = new Date((dayStart(day) + 43200) * 1000);
  return `${SL_DOW[(d.getDay() + 6) % 7]} ${d.getDate()} ${SL_MON[d.getMonth()]} ${d.getFullYear()}`;
}
function shortDayLabel(t) {
  const d = new Date(t * 1000);
  return `${SL_DOW[(d.getDay() + 6) % 7]} ${d.getDate()} ${SL_MON[d.getMonth()]}`;
}
function dateLabel(t) {
  const d = new Date(t * 1000);
  return `${d.getDate()} ${SL_MON[d.getMonth()]} ${d.getFullYear()}`;
}
function clockLabel(t, h12) {
  const d = new Date(t * 1000), h = d.getHours(), m = d.getMinutes();
  return h12 ? `${(h + 11) % 12 + 1}:${pad2(m)} ${h < 12 ? 'AM' : 'PM'}` : `${pad2(h)}:${pad2(m)}`;
}
function dateTimeLabel(t, h12) { return `${dateLabel(t)}, ${clockLabel(t, h12)}`; }
function localIso(t) {
  if (t <= 0) return '';
  const d = new Date(t * 1000);
  return `${d.getFullYear()}-${pad2(d.getMonth() + 1)}-${pad2(d.getDate())} ${pad2(d.getHours())}:${pad2(d.getMinutes())}:${pad2(d.getSeconds())}`;
}
function monthKey(t) { const d = new Date(t * 1000); return d.getFullYear() * 12 + d.getMonth(); }
function sizeLabel(bytes) {
  const gb = bytes / 1e9;
  if (bytes <= 0) return 'Unknown';
  if (gb >= 1000) return (gb / 1000).toFixed(2) + ' TB';
  if (gb >= 1) return gb.toFixed(1) + ' GB';
  return Math.max(1, Math.round(bytes / 1e6)) + ' MB';
}
function fmtMinutes(m) { return `${Math.floor(m / 60)}h ${pad2(m % 60)}m`; }

function regionOf(g) {
  const k = { UP: 'US and Americas', EP: 'Europe', JP: 'Japan', HP: 'Asia', KP: 'Korea', IP: 'Sony internal', IV: 'Homebrew' };
  const c = g.content_id || '';
  if (c.length < 7 || c[6] !== '-') return null;
  return k[c.slice(0, 2)] || (g.homebrew ? 'Homebrew' : null);
}

// ---------------------------------------------------------------------------
// The example console

const DEMO_GAMES = [
  // name, id, where, ver, GB, add-ons, sys, GoldHEN seconds
  ['Bloodborne', 'CUSA00900', W_INTERNAL, '1.09', 33.2, 1, 0, -1],
  ['Red Dead Redemption 2', 'CUSA08519', W_EXTERNAL, '1.32', 121.6, 0, 0, -1],
  ['God of War', 'CUSA07408', W_INTERNAL, '1.35', 45.9, 0, 0, -1],
  ['Ghost of Tsushima', 'CUSA11456', W_INTERNAL, '2.18', 54.3, 0, 0, -1],
  ['The Last of Us Remastered', 'CUSA00552', W_UNINSTALLED, '', 0, 0, 0, -1],
  ['Jak and Daxter (PS2)', 'CUSA03543', W_INTERNAL, '1.02', 4.4, 0, 0, -1],
  ['Spyro the Dragon (PS1)', 'CUSA09422', W_INTERNAL, '1.00', 0.5, 0, 0, -1],
  ['Daxter (PSP)', 'CUSA10872', W_EXTERNAL, '1.00', 1.2, 0, 0, -1],
  ['The Witcher 3', 'CUSA05571', W_EXTERNAL, '1.62', 47.6, 2, 0, 36000],
  ['Horizon Zero Dawn', 'CUSA07325', W_EXTERNAL, '1.54', 29.8, 1, 0, -1],
  ['Media Player', 'NPXS20107', W_SYSTEM, '', 0, 0, 1, -1],
];
const WEIGHTS = [
  [34, 26, 15, 2, 12, 2, 1, 0, 0, 0, 0],
  [0, 0, 65, 10, 0, 0, 0, 0, 0, 0, 0],
];
const TRO_NAMES = [
  'First Steps', 'Night Owl', 'Explorer', 'Sharp Eye', 'Collector', 'Unbroken', 'Daredevil', 'Old Friend',
  'Cartographer', 'Quick Hands', 'Patience', 'The Long Road', 'Night Shift', 'Treasure Hunter', 'No Rest',
  'Hidden Path', 'Survivor', 'Completionist', 'Lucky Break', 'Steady Aim', 'Pathfinder', 'Second Wind',
  'Archivist', 'Last Light',
];
const TRO_DESCS = [
  'Finish the first chapter', 'Play past midnight', 'Discover every region', 'Find a secret area',
  'Collect 50 items', 'Win without taking damage', 'Beat a boss on hard', 'Return to the first town',
  'Open the whole map', 'Finish a race under the target time', 'Wait for the perfect moment', 'Travel 100 km',
  'Finish a job at night', 'Open every chest', 'Play three days in a row', 'Take the hidden road',
  'Survive the final wave', 'Finish every side quest', 'Win a game of chance', 'Hit 20 targets in a row',
  'Find your way without the map', 'Get back up after a fall', 'Read every note', 'Finish the story',
];

function makeGame(o) {
  return Object.assign({
    id: '', name: '', where: W_INTERNAL, sys: 0, homebrew: 0, ver: '', bytes: 0, installed: 0, updated: 0,
    addons: 0, saves: 0, save_bytes: 0, patches: 0, cheats: 0, core: '', gh_secs: -1, gh_launches: -1,
    ra_last: 0, npcomm: '', trophy_sets: 0, hidden: 0, status: -1, kind: K_GAME, kind_default: K_GAME,
    content_id: '', alt_id: '', merged: 0,
  }, o);
}

function kindGuess(g) {
  if (g.sys || g.where === W_SYSTEM) return K_SYSTEM;
  if (!g.homebrew || g.where === W_RETROARCH) return K_GAME;
  const ids = ['APOL00004', 'LAPY20006', 'LAPY20009', 'ITEM00001', 'CHTM00777', 'SSNE20000', 'SLPL00001'];
  if (ids.includes(g.id)) return K_TOOL;
  const words = ['tool', 'manager', 'installer', 'xplorer', 'explorer', 'ftp', 'payload', 'store', 'temperature',
    'debug', 'dumper', 'backup', 'updater', 'cheat', 'save', 'patch', 'pkg', 'remote', 'browser', 'launcher',
    'settings', 'server', 'loader', 'enabler', 'toolbox', 'goldhen', 'fan control', 'itemz', 'sleepless'];
  const n = g.name.toLowerCase();
  return words.some((w) => n.includes(w)) ? K_TOOL : K_GAME;
}

// Builds the console as sleepless would read it, before any edits.
function buildBase(minSecs) {
  const d = {
    demo: 1, console_name: 'Living Room PS4', firmware: '13.02',
    users: [{ id: 0x1bb325a1, name: 'User1' }, { id: 0x1bb325a2, name: 'User2' }],
    games: [], sessions: [], trophy_sets: [],
    internal: { known: 1, total: 862e9, free: 214e9 },
    external: { known: 1, total: 1.8e12, free: 1.41e12 },
    external_name: 'Extended storage',
    retroarch_logs: 1, goldhen_titles: 2,
  };
  d.tracker_seen = TODAY + 23 * 3600;
  const regions = ['EP9000', 'UP1004', 'EP9000', 'UP9000', 'JP9000'];
  DEMO_GAMES.forEach((k, i) => {
    const g = makeGame({ name: k[0], id: k[1], where: k[2], ver: k[3], bytes: k[4] * 1e9, addons: k[5], sys: k[6], gh_secs: k[7] });
    g.content_id = `${regions[i % 5]}-${g.id}_00-EXAMPLE000000000`;
    g.installed = g.where === W_UNINSTALLED ? 0 : TODAY - (40 + i * 23) * DAY;
    g.saves = g.where === W_SYSTEM ? 0 : 1 + i % 3;
    g.save_bytes = g.saves * 1.3e6;
    g.patches = i % 3 === 0 ? 1 : 0;
    g.gh_launches = g.gh_secs > 0 ? 12 : -1;
    d.games.push(g);
  });
  d.games[0].npcomm = 'NPWR07890_00';
  d.games[2].updated = TODAY - 3 * DAY + 14 * 3600 + 5 * 60;   // God of War 1.35
  d.games[3].cheats = 2;
  d.games.push(makeGame({ id: 'RA-0000demo', name: 'Super Metroid (SNES)', where: W_RETROARCH, core: 'Snes9x', platform: 'SNES',
    gh_secs: 9 * 3600 + 40 * 60, ra_last: TODAY - DAY + 13 * 3600, addons: -1 }));
  // Extras for the browser demo: an old disc copy that only has trophies left
  // (a likely duplicate of Bloodborne) and a few homebrew tools.
  d.games.push(makeGame({ id: 'CUSA03173', name: 'Bloodborne', where: W_UNINSTALLED, npcomm: 'NPWR07890_00',
    content_id: 'UP9000-CUSA03173_00-BLOODBORNE0000NA', gh_secs: 5 * 3600 + 12 * 60, gh_launches: 4, addons: -1 }));
  d.games.push(makeGame({ id: 'APOL00004', name: 'Apollo Save Tool', homebrew: 1, ver: '1.70', bytes: 52e6,
    content_id: 'IV0000-APOL00004_00-APOLLO0000000PS4', installed: TODAY - 200 * DAY }));
  d.games.push(makeGame({ id: 'LAPY20006', name: 'PS4-Xplorer', homebrew: 1, ver: '2.10', bytes: 31e6,
    content_id: 'IV0000-LAPY20006_00-PS4XPLORER000000', installed: TODAY - 180 * DAY }));
  d.games.push(makeGame({ id: 'ITEM00001', name: 'Itemzflow', homebrew: 1, ver: '1.13', bytes: 74e6,
    content_id: 'IV0000-ITEM00001_00-STOREUPD00000000', installed: TODAY - 150 * DAY }));
  d.games.push(makeGame({ id: 'SLPL00001', name: 'sleepless', homebrew: 1, ver: '1.00', bytes: 6e6,
    content_id: 'IV0000-SLPL00001_00-SLEEPLESS0000000', installed: TODAY - 1 * DAY }));
  d.goldhen_titles = 3;

  // A year of evenings, the way the mockup's calendar looks.
  const NG = DEMO_GAMES.length;
  for (let u = 0; u < 2; u++) {
    for (let i = 0; i < SL_DAYS; i++) {
      const w = Math.floor(i / 7), seed = u ? 11 : 0;
      const v = (i * 73 + w * 31 + seed * 7) % 17;
      let l = v < 6 ? 0 : v < 10 ? 1 : v < 13 ? 2 : v < 15 ? 3 : 4;
      if (u) l = (v < 14 || i < 200) ? 0 : (l < 2 ? l : 2);
      const day = dayStart(i);
      const mins = [0, 25 + i % 30, 70 + (i * 7) % 50, 150 + (i * 11) % 80, 260 + (i * 13) % 90];
      const n = l === 0 ? 0 : l + (i % 2);
      let left = mins[l];
      let t = day + (17 * 60 + (i % 4) * 15) * 60;
      for (let k = 0; k < n; k++) {
        const h = mix((Math.imul(i, 2654435761) ^ ((Math.imul(k, 40503) + 7 + u) >>> 0)) >>> 0);
        let total = 0;
        for (let g = 0; g < NG; g++) total += WEIGHTS[u][g];
        let r = h % total, pick = 0;
        for (let g = 0; g < NG; g++) {
          if (r < WEIGHTS[u][g]) { pick = g; break; }
          r -= WEIGHTS[u][g];
        }
        let m = k === n - 1 ? left : Math.floor(mins[l] / n);
        if (m < 3) m = 3;
        left -= m;
        const s = { game: pick, user: u, start: t, secs: m * 60, live: u === 0 && i === SL_DAYS - 1 && k === n - 1, recovered: 0 };
        // One evening ended by a power cut, to show "ended by power loss".
        if (u === 0 && i === SL_DAYS - 9 && k === 0) s.recovered = 1;
        if (s.live || s.secs >= minSecs) d.sessions.push(s);
        t += (m + 20) * 60;
      }
    }
  }

  const grades = [GRADE_BRONZE, GRADE_BRONZE, GRADE_SILVER, GRADE_BRONZE, GRADE_GOLD, GRADE_BRONZE];
  function addSet(user, game, np, total, got, newest) {
    const t = { user, game, npcomm: np, name: d.games[game].name, total, got: 0, got_grade: [0, 0, 0, 0, 0], total_grade: [0, 0, 0, 0, 0], last: 0, list: [] };
    for (let i = 0; i < total; i++) {
      const tr = { grade: i === 0 ? GRADE_PLATINUM : grades[i % 6], hidden: i % 7 === 6 ? 1 : 0, when: 0, revealed: 0 };
      const k = (i - 1 + game * 5) % TRO_NAMES.length;
      tr.name = i === 0 ? 'Every Trophy' : TRO_NAMES[k];
      tr.desc = i === 0 ? 'Unlock every other trophy' : TRO_DESCS[k];
      t.total_grade[tr.grade]++;
      if (i > 0 && i <= got) {
        tr.when = newest - (got - i) * DAY * 3 - (mix(i) % 7200);
        t.got++;
        t.got_grade[tr.grade]++;
        if (tr.when > t.last) t.last = tr.when;
      }
      t.list.push(tr);
    }
    d.trophy_sets.push(t);
  }
  addSet(0, 0, 'NPWR07890_00', 40, 31, TODAY + 20 * 3600);
  addSet(0, 1, 'NPWR12345_00', 52, 38, TODAY - 3 * DAY);
  addSet(0, 2, 'NPWR13348_00', 37, 29, TODAY - 15 * DAY);
  addSet(1, 2, 'NPWR13348_00', 37, 4, TODAY - 40 * DAY);
  addSet(0, 4, 'NPWR06221_00', 58, 44, TODAY - 115 * DAY);
  addSet(0, 3, 'NPWR21029_00', 52, 6, TODAY - 97 * DAY);
  addSet(1, 12, 'NPWR07890_00', 40, 9, TODAY - 300 * DAY);   // the old disc copy, played by User2

  d.games.forEach((g) => { g.kind = g.kind_default = kindGuess(g); });
  for (const t of d.trophy_sets) if (t.game >= 0) d.games[t.game].trophy_sets++;
  return d;
}

// Edits made in the demo. Kept in the browser (localStorage), like
// /data/sleepless/edits.txt on the console.
function emptyEdits() {
  return { hidden: {}, status: {}, kind: {}, merges: {}, deleted: {}, deletedGames: [], deletedAllAt: 0, revealed: {} };
}

function sessionKey(d, s) { return `${d.games[s.game].id}|${s.user}|${s.start}`; }

// Reads the console: the example data with the edits applied.
function loadData(edits, opts) {
  const d = buildBase(opts.minSecs);
  // Sessions removed with Fix playtime, Delete this game's history or Delete all.
  d.sessions = d.sessions.filter((s) => {
    if (edits.deleted[sessionKey(d, s)]) return false;
    const id = d.games[s.game].id;
    for (const dg of edits.deletedGames)
      if (dg.id === id && (dg.user < 0 || dg.user === s.user) && s.start < dg.at) return false;
    if (edits.deletedAllAt && s.start < edits.deletedAllAt) return false;
    return true;
  });
  for (const g of d.games) {
    if (edits.hidden[g.id]) g.hidden = 1;
    if (g.id in edits.status) g.status = edits.status[g.id];
    if (g.id in edits.kind) g.kind = edits.kind[g.id];
  }
  // Merges: follow A into B into C, never back to the start.
  const find = (id) => d.games.findIndex((g) => g.id === id);
  const n = d.games.length, to = [];
  let any = false;
  for (let i = 0; i < n; i++) {
    let cur = i;
    for (let hop = 0; hop < 8; hop++) {
      const next = edits.merges[d.games[cur].id];
      const j = next ? find(next) : -1;
      if (j < 0 || j === i) break;
      cur = j;
    }
    to[i] = cur;
    any = any || cur !== i;
  }
  if (any) {
    for (let i = 0; i < n; i++) if (to[i] !== i && to[to[i]] !== to[i]) to[i] = i;
    for (let i = 0; i < n; i++) {
      if (to[i] === i) continue;
      const from = d.games[i], into = d.games[to[i]];
      if (from.gh_secs >= 0) into.gh_secs = (into.gh_secs > 0 ? into.gh_secs : 0) + from.gh_secs;
      if (from.gh_launches >= 0) into.gh_launches = (into.gh_launches > 0 ? into.gh_launches : 0) + from.gh_launches;
      if (from.ra_last > into.ra_last) into.ra_last = from.ra_last;
      if (!into.npcomm) into.npcomm = from.npcomm;
      if (!into.content_id) into.content_id = from.content_id;
      if (!into.alt_id) into.alt_id = from.id;
      into.trophy_sets += from.trophy_sets;
      into.merged += 1 + from.merged;
      if (into.status < 0) into.status = from.status;
    }
    const pos = [], kept = [];
    for (let i = 0; i < n; i++) if (to[i] === i) { pos[i] = kept.length; kept.push(d.games[i]); }
    for (const s of d.sessions) s.game = pos[to[s.game]];
    for (const t of d.trophy_sets) if (t.game >= 0) { t.game = pos[to[t.game]]; t.name = kept[t.game].name; }
    d.games = kept;
  }
  for (const t of d.trophy_sets)
    t.list.forEach((tr, k) => { tr.revealed = edits.revealed[`${t.user}|${t.npcomm}|${k}`] ? 1 : 0; });
  d.sessions.sort((a, b) => a.start - b.start);
  d.tracking_since = d.sessions.length ? d.sessions[0].start : 0;
  d.use_goldhen = opts.useGoldhen;
  d.dayCache = {};
  return d;
}

// ---------------------------------------------------------------------------
// Totals, as data.c works them out

function profileAll(d) { return d.users.length; }
function profileName(d, p) { return p >= 0 && p < d.users.length ? d.users[p].name : 'All users'; }
function profileInitials(d, p) { return p >= 0 && p < d.users.length ? d.users[p].name[0].toUpperCase() : 'All'; }
function sessionIn(d, s, p) { return p >= d.users.length || s.user === p; }
function levelOf(m) { return m === 0 ? 0 : m < 60 ? 1 : m < 150 ? 2 : m < 260 ? 3 : 4; }

function days(d, p) {
  if (p < 0 || p > d.users.length) p = d.users.length;
  if (d.dayCache[p]) return d.dayCache[p];
  const secs = new Array(SL_DAYS).fill(0), out = [];
  for (let i = 0; i < SL_DAYS; i++) out.push({ mins: 0, sessions: 0, level: 0 });
  for (const s of d.sessions) {
    if (!sessionIn(d, s, p)) continue;
    const day = dayOf(s.start);
    if (day < 0 || day >= SL_DAYS) continue;
    secs[day] += s.secs;
    out[day].sessions++;
  }
  for (let i = 0; i < SL_DAYS; i++) {
    out[i].mins = Math.floor((secs[i] + 30) / 60);
    out[i].level = levelOf(out[i].mins);
  }
  return (d.dayCache[p] = out);
}
function goldhenCounts(d, p) { return d.use_goldhen && (p >= d.users.length || d.users.length === 1); }

// Minutes and sessions per game over the last `range` days (0: all time).
function breakdown(d, p, range) {
  const out = d.games.map(() => ({ m: 0, s: 0 })), secs = d.games.map(() => 0);
  for (const s of d.sessions) {
    if (!sessionIn(d, s, p)) continue;
    if (range > 0) { const day = dayOf(s.start); if (day < SL_DAYS - range) continue; }
    secs[s.game] += s.secs;
    out[s.game].s++;
  }
  d.games.forEach((g, i) => {
    let v = secs[i];
    if (range <= 0 && goldhenCounts(d, p) && g.gh_secs > v) v = g.gh_secs;
    out[i].m = Math.floor((v + 30) / 60);
  });
  return out;
}
function gameSecs(d, p, game) {
  let v = 0;
  for (const s of d.sessions) if (s.game === game && sessionIn(d, s, p)) v += s.secs;
  if (goldhenCounts(d, p) && d.games[game].gh_secs > v) v = d.games[game].gh_secs;
  return v;
}
function gamePlayed(d, p, game) {
  let first = 0, last = 0;
  for (const s of d.sessions) {
    if (s.game !== game || !sessionIn(d, s, p)) continue;
    if (!first || s.start < first) first = s.start;
    if (s.start + s.secs > last) last = s.start + s.secs;
  }
  return [first, last];
}
function streakCurrent(dd) {
  let n = 0, i = SL_DAYS - 1;
  if (dd[i].mins === 0) i--;
  for (; i >= 0 && dd[i].mins > 0; i--) n++;
  return n;
}
function streakLongest(dd) {
  let best = 0, run = 0;
  for (let i = 0; i < SL_DAYS; i++) { run = dd[i].mins > 0 ? run + 1 : 0; if (run > best) best = run; }
  return best;
}
function daySessions(d, p, day) { return d.sessions.filter((s) => sessionIn(d, s, p) && dayOf(s.start) === day); }
function trophiesFor(d, user, game) { return d.trophy_sets.find((t) => t.user === user && t.game === game) || null; }
