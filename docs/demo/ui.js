// Drawing for the browser demo: the same 1920 x 1080 layout, colours and
// sizes as the console's software renderer (app/source/ui/theme.h, chrome.c,
// ui.c), drawn with absolutely positioned HTML instead of pixels.

'use strict';

const C = {
  BG: '#071027', PANEL: '#0d1a36', PANEL_BORDER: '#1a2b52', RAISED: '#13244a', RAISED_BORDER: '#23396a',
  ROW_SELECTED: '#16295a', FOCUS: '#9cc4ff', FOCUS_RING: '#f0f6ff', SELECTED_EDGE: '#2d4a85', DOT_IDLE: '#2d4a85',
  TAB_ACTIVE_BG: '#d5deec', CHECKBOX: '#4c8dff', TEXT: '#d5deec', TEXT_BRIGHT: '#e6edf8', TEXT_SOFT: '#b7c3d8',
  TEXT_MUTED: '#8d9bb3', TEXT_ON_LIGHT: '#071027', LINK: '#9cc4ff',
  CAL: ['#12203f', '#183a73', '#2459a8', '#3d7fe0', '#9cc4ff'],
  LOGO_DIM: '#2d5bb0', LOGO_BRIGHT: '#4c8dff', HINT_DISC: '#13244a', R1_BORDER: '#3a5694',
  BADGE: {
    0: ['Internal', '#1a2f5c', '#a9c7ef'], 1: ['External', '#0f3a44', '#86dcd0'],
    2: ['Uninstalled', '#3d2c14', '#f0c27e'], 3: ['RetroArch', '#2e2350', '#cdb6ff'], 4: ['System', '#23293a', '#b4bcc8'],
  },
  CHIP_ON_BG: '#0f3a3a', CHIP_ON_FG: '#9fe6d7', CHIP_OFF_BG: '#1a2337', CHIP_OFF_FG: '#a9b4c6',
  ROW: '#101f40', DANGER_BG: '#3a1820', DANGER_EDGE: '#6a2a36', DANGER_FG: '#f0a0a8',
};

const FONTS = {
  L: "300 SIZEpx 'Source Sans 3'", R: "400 SIZEpx 'Source Sans 3'", S: "600 SIZEpx 'Source Sans 3'",
  B: "700 SIZEpx 'Source Sans 3'", LOGO: "700 SIZEpx 'mononoki'", MONO: "400 SIZEpx 'mononoki'",
};
function fontCss(f, size) { return FONTS[f].replace('SIZE', size); }

const measureCtx = document.createElement('canvas').getContext('2d');
const measureCache = new Map();
function textWidth(f, size, s) {
  const key = f + size + '|' + s;
  let w = measureCache.get(key);
  if (w === undefined) {
    measureCtx.font = fontCss(f, size);
    w = measureCtx.measureText(s).width;
    measureCache.set(key, w);
  }
  return w;
}
function forgetWidths() { measureCache.clear(); }

function esc(s) {
  return String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
}

// The frame being drawn and the focusable things on it.
const ui = { focus: 1, hits: [], html: [] };
function out(s) { ui.html.push(s); }
function isFocus(id) { return ui.focus === id; }
function hitOf(id) { return ui.hits.find((h) => h.id === id) || null; }
function hasHit(id) { return ui.hits.some((h) => h.id === id); }

function box(x, y, w, h, r, bg, extra = '') {
  out(`<div class="b" style="left:${x}px;top:${y}px;width:${w}px;height:${h}px;border-radius:${r}px;background:${bg};${extra}"></div>`);
}
function strokeBox(x, y, w, h, r, t, color) {
  out(`<div class="b" style="left:${x - t / 2}px;top:${y - t / 2}px;width:${w + t}px;height:${h + t}px;border-radius:${r + t / 2}px;border:${t}px solid ${color}"></div>`);
}
function panel(x, y, w, h) { box(x, y, w, h, 24, C.PANEL, `border:1px solid ${C.PANEL_BORDER}`); }
function focusRing(x, y, w, h, r) {
  out(`<div class="b focus" style="left:${x - 1.5}px;top:${y - 1.5}px;width:${w + 3}px;height:${h + 3}px;border-radius:${r + 1.5}px"></div>`);
}
function focusAround(x, y, w, h, r) { focusRing(x - 4, y - 4, w + 8, h + 8, r + 4); }

// Text with its top-left (or right / centre) at x, y. Returns its width.
function text(f, size, x, y, align, color, s, opt = {}) {
  s = String(s);
  let w = textWidth(f, size, s);
  const fit = opt.maxw !== undefined && w > opt.maxw;
  if (fit) w = Math.max(0, opt.maxw);
  const left = align === 'R' ? x - w : align === 'C' ? x - w / 2 : x;
  const ls = opt.ls ? `letter-spacing:${opt.ls}px;` : '';
  out(`<div class="t${fit ? ' fit' : ''}" style="left:${left}px;top:${y}px;font:${fontCss(f, size)};color:${color};${fit ? `width:${w}px;` : ''}${ls}">${esc(s)}</div>`);
  return w;
}
function textFit(f, size, x, y, maxw, color, s) { return text(f, size, x, y, 'L', color, s, { maxw }); }
function textWrap(f, size, x, y, w, lh, color, s) {
  out(`<div class="t wrap" style="left:${x}px;top:${y}px;width:${w}px;font:${fontCss(f, size)};line-height:${lh}px;color:${color}">${esc(s)}</div>`);
}

function hit(id, x, y, w, h, extra = '') {
  ui.hits.push({ id, x, y, w, h });
  out(`<div class="hit" data-id="${id}" style="left:${x}px;top:${y}px;width:${w}px;height:${h}px;${extra}"></div>`);
}
// An overlay: everything under it stops being focusable or clickable.
function resetHits(dimColor) {
  ui.hits = [];
  out(`<div class="dim" data-dim="1" style="background:${dimColor || 'transparent'}"></div>`);
}

function bar(x, y, w, h, r, f, track, fill) {
  box(x, y, w, h, r, track);
  f = Math.min(f, 1);
  if (f > 0) box(x, y, w * f, h, r, fill);
}

function svg(x, y, w, h, view, body, extra = '') {
  out(`<svg class="b" style="left:${x}px;top:${y}px;${extra}" width="${w}" height="${h}" viewBox="${view}" fill="none">${body}</svg>`);
}
function icon(path, x, y, size, view, stroke, color) {
  svg(x, y, size, size, `0 0 ${view} ${view}`,
    `<path d="${path}" stroke="${color}" stroke-width="${stroke}" stroke-linecap="round" stroke-linejoin="round"/>`);
}

const GLYPHS = {
  cross: `<circle cx="11" cy="11" r="10" fill="${C.HINT_DISC}"/><path d="M7 7l8 8M15 7l-8 8" stroke="#7aa7e8" stroke-width="2" stroke-linecap="round"/>`,
  circle: `<circle cx="11" cy="11" r="10" fill="${C.HINT_DISC}"/><circle cx="11" cy="11" r="5" stroke="#e08a8a" stroke-width="2"/>`,
  triangle: `<circle cx="11" cy="11" r="10" fill="${C.HINT_DISC}"/><path d="M11 6l5.5 9h-11z" stroke="#6cc7a8" stroke-width="2" stroke-linejoin="round"/>`,
  square: `<circle cx="11" cy="11" r="10" fill="${C.HINT_DISC}"/><rect x="5.5" y="5.5" width="11" height="11" stroke="#d99ac8" stroke-width="2"/>`,
};
function glyph(g, x, y) {
  if (g === 'r1') {
    svg(x, y, 30, 22, '0 0 30 22', `<rect x="0.5" y="1.5" width="29" height="19" rx="6.5" fill="${C.HINT_DISC}" stroke="${C.R1_BORDER}"/>` +
      `<text x="15" y="15" text-anchor="middle" font-family="Source Sans 3" font-weight="700" font-size="11" fill="${C.TEXT_SOFT}">R1</text>`);
  } else if (g === 'options') {
    svg(x, y, 30, 22, '0 0 30 22', `<rect x="0.5" y="1.5" width="29" height="19" rx="9.5" fill="${C.HINT_DISC}" stroke="${C.R1_BORDER}"/>` +
      `<path d="M9 7.5h12M9 11h12M9 14.5h12" stroke="${C.TEXT_SOFT}" stroke-width="1.6" stroke-linecap="round"/>`);
  } else svg(x, y, 22, 22, '0 0 22 22', GLYPHS[g]);
}

// Chip with a controller glyph ("R1 Graph", "Close").
function chipW(id, x, y, w, h, g, label, size) {
  const gw = !g ? 0 : g === 'r1' ? 30 : 22;
  const tw = textWidth('R', size, label);
  if (w <= 0) w = 9 + gw + (gw ? 8 : 9) + tw + 15;
  box(x, y, w, h, h / 2, C.RAISED, `border:1px solid ${C.RAISED_BORDER}`);
  if (isFocus(id)) focusAround(x, y, w, h, h / 2);
  const gx = x + (g === 'r1' ? 9 : 18);
  if (g) glyph(g, gx, y + (h - 22) / 2);
  const lh = size * 1.26;
  text('R', size, gw ? gx + gw + 8 : x + (w - tw) / 2, y + (h - lh) / 2, 'L', C.TEXT, label);
  hit(id, x, y, w, h);
  return w;
}
function pill(id, x, y, label, on) {
  const f = on ? 'S' : 'R', w = textWidth(f, 16, label) + 42, h = 40;
  box(x, y, w, h, 20, on ? C.TAB_ACTIVE_BG : C.RAISED, `border:1px solid ${on ? C.TAB_ACTIVE_BG : C.RAISED_BORDER}`);
  if (isFocus(id)) focusAround(x, y, w, h, 20);
  text(f, 16, x + 21, y + 9, 'L', on ? C.TEXT_ON_LIGHT : C.TEXT_SOFT, label);
  hit(id, x, y, w, h);
  return w;
}
function chevron(x, y) {
  svg(x - 1, y - 1, 11, 8, '-1 -1 11 8', `<path d="M0 0l4.5 4.5L9 0" stroke="${C.TEXT}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>`);
}
function select(id, x, y, w, h, label, value, noFocus) {
  box(x, y, w, h, h / 2, C.RAISED, `border:1px solid ${C.RAISED_BORDER}`);
  if (isFocus(id) && !noFocus) focusAround(x, y, w, h, h / 2);
  let tx = x + 17;
  if (label) tx += text('R', 15, tx, y + (h - 21) / 2 - 1, 'L', C.TEXT_MUTED, label) + 12;
  textFit('S', 16, tx, y + (h - 22) / 2 - 1, x + w - 30 - tx, C.TEXT, value);
  chevron(x + w - 29.5, y + h / 2 - 2.2);
  hit(id, x, y, w, h);
}
function tick(x, y, size, color) { icon('M5 12l5 5 9-10', x, y, size, 24, 3, color); }
function check(id, x, y, label, on, size, labelColor) {
  const lh = size * 1.26, by = y + (lh - 18) / 2;
  if (on) {
    box(x, by, 18, 18, 3, C.CHECKBOX);
    svg(x, by, 18, 18, '0 0 18 18', '<path d="M4.5 9l3.3 3.5 5.7-8" stroke="#fff" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>');
  } else box(x, by, 18, 18, 3, '#fff', 'border:1px solid #767676');
  const tw = text('R', size, x + 26, y, 'L', isFocus(id) ? C.TEXT_BRIGHT : labelColor, label);
  if (isFocus(id)) focusRing(x - 8, y - 5, 26 + tw + 16, lh + 10, 10);
  hit(id, x - 8, y - 5, 26 + tw + 16, lh + 10);
}
function toggle(id, x, y, on, noFocus) {
  if (isFocus(id) && !noFocus) focusRing(x - 4, y - 4, 72, 44, 22);
  box(x, y, 64, 36, 18, on ? C.CHECKBOX : '#2a3654');
  box(x + (on ? 32 : 4), y + 4, 28, 28, 14, C.TEXT_BRIGHT);
  hit(id, x, y, 64, 36);
}
function badgeRight(right, y, h, size, kind) {
  const [label, bg, fg] = Array.isArray(kind) ? kind : C.BADGE[kind];
  const pad = size < 14 ? 10 : 12, w = textWidth('S', size, label) + pad * 2;
  box(right - w, y, w, h, h / 2, bg);
  text('S', size, right - w + pad, y + (h - size * 1.26) / 2, 'L', fg, label);
  return w;
}
function tile(x, y, w, label, link, value, dots, active, focus) {
  box(x, y, w, 108, 24, C.PANEL, `border:1px solid ${C.PANEL_BORDER}`);
  if (focus) focusAround(x, y, w, 108, 24);
  text('R', 15, x + 23, y + 13, 'L', C.TEXT_MUTED, label);
  if (link) text('R', 14, x + w - 23, y + 14, 'R', C.LINK, link);
  text('L', 36, x + 23, y + 36, 'L', C.TEXT, value);
  let dx = x + 23;
  for (let i = 0; i < dots; i++) {
    const dw = i === active ? 18 : 6;
    box(dx, y + 89, dw, 6, 3, i === active ? C.FOCUS : C.DOT_IDLE);
    dx += dw + 6;
  }
}
function pageTitle(title, sub) {
  text('L', 46, 56, 98, 'L', C.TEXT, title);
  text('R', 16, 56, 171, 'L', C.TEXT_MUTED, sub);
}

// A game's cover, or its initials on a colour when it has none (or the cover
// does not load).
function gameIcon(g, x, y, size, radius, fontPx) {
  const [ini, bg, fg] = iconColors(g.name);
  const url = COVERS[g.id] || (g.alt_id && COVERS[g.alt_id]);
  out(`<div class="b ico" style="left:${x}px;top:${y}px;width:${size}px;height:${size}px;border-radius:${radius}px;background:${bg};color:${fg};font:700 ${fontPx}px 'Source Sans 3';letter-spacing:${fontPx * 0.02}px">${esc(ini)}` +
    (url ? `<img src="${url}" alt="" loading="lazy" referrerpolicy="no-referrer" onerror="this.remove()">` : '') + '</div>');
}

function dimLayer(color) { out(`<div class="b" style="left:0;top:0;width:1920px;height:1080px;background:${color}"></div>`); }
