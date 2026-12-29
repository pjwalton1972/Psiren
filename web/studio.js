// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Psiren Studio: apps laid out by hand, with their code beside them, run on an emulated 5mx. The drawing and the compiler are Psiren's own
// (studio.cpp), and what's made is ordinary files: Pascal, and forms as kit.h has them.
'use strict';
(async () => {
const $ = id => document.getElementById(id), body = document.body;
const make = (tag, o = {}, ...kids) => { const e = document.createElement(tag); for (const [k, v] of Object.entries(o)) if (k.startsWith('on')) e.addEventListener(k.slice(2), v); else if (k === 'text') e.textContent = v; else if (k === 'class') e.className = v; else if (v !== false && v != null) e.setAttribute(k, v === true ? '' : v); e.append(...kids.filter(k => k != null)); return e; };
const wide = matchMedia('(min-width: 1000px)'), touch = matchMedia('(pointer: coarse)');

// ---- what there is to put on a form. p: what each has, besides where it is; e: what can happen to it, the first being what it's mostly for
const KINDS = {
  Form: { p: ['Text', 'Width', 'Height'], e: ['OnShow', 'OnClose', 'OnKey', 'OnPenDown', 'OnPenMove', 'OnPenUp'] },
  Label: { about: 'Some words', p: ['Text+', 'Font', 'Align'], e: ['OnClick'], i: '<path d="M4 15 10 4l6 11M6 11.500h8M19 15v-6"/>' },
  Button: { about: 'Something to press', p: ['Text', 'Default', 'Cancel', 'ModalResult'], e: ['OnClick'], i: '<path d="M2 4h22v12H2z"/><path class="f" d="M7 9h12v2H7z"/>' },
  Edit: { about: 'One line to type in', p: ['Text', 'Numbers', 'Password'], e: ['OnChange'], i: '<path d="M2 4h22v12H2zM6 7v6M4.500 7h3M4.500 13h3"/>' },
  Memo: { about: 'Lots of lines to type in', p: ['Text+', 'ReadOnly'], e: ['OnChange'], i: '<path d="M2 2h22v16H2zM5 6h16M5 10h16M5 14h9"/>' },
  CheckBox: { about: 'On or off', p: ['Text', 'Checked'], e: ['OnClick'], i: '<path d="M2 4h12v12H2zM5 10l2.500 3L12 6M17 10h7"/>' },
  RadioButton: { about: 'One of a few', p: ['Text', 'Checked', 'Group'], e: ['OnClick'], i: '<circle cx="8" cy="10" r="6"/><circle class="f" cx="8" cy="10" r="2.800"/><path d="M17 10h7"/>' },
  ListBox: { about: 'A list to choose from', p: ['Items', 'ItemIndex'], e: ['OnChange', 'OnDblClick'], i: '<path d="M2 2h22v16H2zM5 6h12M5 14h12"/><path class="f" d="M4 8.500h15v3H4z"/>' },
  ComboBox: { about: 'A list that drops down', p: ['Items', 'ItemIndex'], e: ['OnChange'], i: '<path d="M2 5h22v11H2zM16 5v11"/><path class="f" d="m17.500 9 5 0-2.500 3.500z"/>' },
  ProgressBar: { about: 'How far it\'s got', p: ['Position', 'Min', 'Max'], e: [], i: '<path d="M2 6h22v8H2z"/><path class="f" d="M4 8h11v4H4z"/>' },
  GroupBox: { about: 'A line round some others', p: ['Text'], e: [], i: '<path d="M5 4H2v14h22V4H13M6.500 4h5"/>' },
  PaintBox: { about: 'Somewhere to draw', p: [], e: ['OnPaint', 'OnPenDown', 'OnPenMove', 'OnPenUp', 'OnClick'], i: '<path d="M2 2h22v16H2zM5 15l5-7 4 5 3-3 4 5"/><circle cx="18" cy="6.500" r="1.500"/>' },
  Timer: { about: 'Something every so often', p: ['Interval', 'Enabled'], e: ['OnTimer'], bare: true, i: '<circle cx="13" cy="10" r="8"/><path d="M13 5v5l3.500 2"/>' },
  MenuItem: { about: 'Something in the menu', p: ['Text', 'Key', 'Enabled'], e: ['OnClick'], bare: true, i: '<path d="M4 2h18v16H4zM7 6h12M7 14h12"/><path class="f" d="M6 8.500h14v3H6z"/>' },
};
const ORDER = ['Left', 'Top', 'Width', 'Height', 'Text'], NAMES = Object.keys(KINDS);
const EVENTS = { OnClick: 'Pressed', OnChange: 'Changed', OnDblClick: 'Tapped twice, or Enter', OnPaint: 'Needs drawing', OnTimer: 'Time\'s up', OnShow: 'Has come up', OnClose: 'Being closed', OnKey: 'A key', OnPenDown: 'Pen down', OnPenMove: 'Pen moved', OnPenUp: 'Pen up' };
const LABELS = { ModalResult: 'ModalResult', ItemIndex: 'ItemIndex' };
const HELP = { Default: 'Enter presses it', Cancel: 'Esc presses it', ModalResult: 'Closes the form, and is what ShowModal gives', Group: 'Those with the same number go together', ItemIndex: 'Which is chosen: 0 is the first, -1 is none', Interval: 'In thousandths of a second', Key: 'With Ctrl', Numbers: 'Only lets numbers be typed', Password: 'Shows dots' };
const CHECKS = new Set(['Default', 'Cancel', 'Numbers', 'Password', 'ReadOnly', 'Checked', 'Visible', 'Enabled']);
const FONTS = ['Ordinary', 'Small', 'Bold', 'Big', 'Huge', 'Clock (numbers)'];
const yes = v => /^(1|true|yes)$/i.test(v), escaped = s => s.replace(/\\/g, '\\\\').replace(/\r?\n/g, '\\n'), plain = s => s.replace(/\\(.)/g, (_, c) => c === 'n' ? '\n' : c);
const RESERVED = new Set('and array asm begin case const constructor destructor div do downto else end file for function goto if implementation in inline interface label mod nil not object of or packed procedure program record repeat set shl shr string then to type unit until uses var virtual while with xor property'.split(' '));
const isPlain = s => /^[a-z_][a-z0-9_]*$/i.test(s) && !RESERVED.has(s.toLowerCase());
const isName = s => isPlain(s) && !(inBasic() && basicWord(s));

// ---- Psiren's own drawing and compiler
let core;
try { core = await makeStudio(); } catch (e) { $('state').textContent = `Studio can't start here: ${e.message || e}. It needs a newer browser.`; return; }
const lend = (l, f) => { const at = l.map(s => { const b = new TextEncoder().encode(s + '\0'), p = core._room(b.length); core.HEAPU8.set(b, p); return p; }); try { return f(...at); } finally { at.forEach(p => core._done(p)); } };
const said = p => core.UTF8ToString(p);
const size = kind => { const k = NAMES.indexOf(kind); return [core._usual(k, 0), core._usual(k, 1)]; };
const BASIC = []; for (let i = 0, w; (w = said(core._word(i))); i++) BASIC.push(w);
const basicWord = s => BASIC.find(w => s.startsWith(w));      // one of BASIC's words that a name begins with, which it would take it for
const EXAMPLES = []; for (let i = 0, n; (n = said(core._example(i, 0))); i++) EXAMPLES.push([n, said(core._example(i, 1))]);
// Their icons: 24 lines of 24, . for paper, - and + for the greys, and # for ink. That's how one's kept in a project too, as NAME.icn.
const ICONS = { Shopping: '......................../....################..../....#++++++++++++++#..../....#++++++++++++++#..../....#++++++++++++++#..../....#..............#..../....#....#.........#..../....#.#.#..........#..../....#..#..#######..#..../....#..............#..../....#....#.........#..../....#.#.#..........#..../....#..#..#######..#..../....#..............#..../....#....#.........#..../....#.#.#..........#..../....#..#..#######..#..../....#..............#..../....#..............#..../....#.+++..........#..../....#.+.+.#######..#..../....#.+++..........#..../....################..../........................', Bill: '......................../...##################.../...#----------------#.../...#----------------#.../...#----------------#.../...#................#.../...#................#.../...#..+++++++..###..#.../...#................#.../...#................#.../...#..+++++++..###..#.../...#................#.../...#................#.../...#..############..#.../...#................#.../...#.........#####..#.../...#.........#####..#.../...#................#.../...##################.../...###..##..##..##..#.../...#..##..##..##..##..../......................../......................../........................', Taps: '......................../...................#..../..................#.#.../.................#...#../................#.+...#./...............#.+.#.#../..............#.+...#.../.............#.+...#..../............#.+...#...../......----.#.+...#....../....--....#.+...#......./...-......#....#......../..-...++++#...#........./..-..+...#..##........../.-..+..#####..-........./.-..+.####.+..-........./.-..+.####.+..-........./.-..+..##..+..-........./..-..+....+..-........../..-...++++...-........../...-........-.........../....--....--............/......----............../........................', Curves: '......................../......................../......................../.###.....++......--...../#...#...+..+....-..-...#/.....#.+....+..-....-..#/.....#.+.....+-......-#./......#......+-......-#./......#......-+......#../.....+.#.....-+......#-./.....+.#....-..+....#.-./....+..#....-..+....#..-/-...+...#...-..+...#...-/.-..+...#..-....+..#..../.-.+.....#.-....+.#...../.-.+.....#-......+#...../..+.......#......+#...../..+.......#......#+...../.+.-.....-.#.....#+...../.+.-....-..#....#..+..../+...-..-....#..#...+...+/.....--......##.....+++./......................../........................', Tea: '......................../.......+...+...+......../.......+...+...+......../......+...+...+........./......+...+...+........./.......+...+...+......../......+...+...+........./......................../......................../...##############......./...##############......./...##############.##..../...################.#.../...#------------#..#.#../...#------------#...##../...#------------#...##../...#------------#..#.#../...#------------###.#.../...#------------#.##..../...#------------#......./...#------------#......./...##############......./.##################...../........................', Dice: '......................../......................../.....##############...../...##..............##.../...#................#.../..#.................-#../..#...###......###..-#../..#...###......###..-#../..#...###......###..-#../..#.................-#../..#.......####......-#../..#.......####......-#../..#.......####......-#../..#.......####......-#../..#.................-#../..#...###......###..-#../..#...###......###..-#../..#...###......###..-#../..#.................-#../...#................#.../...##--------------##.../.....##############...../......................../........................' };
for (const [n, t] of Object.entries(ICONS)) EXAMPLES.push([`${n}.icn`, `${t.replace(/\//g, '\n')}\n`]);

// ---- a form, as text and as what's on it. Comments stay with whatever they come after
function read(text) {
  const f = { top: [], parts: [] };
  for (const raw of text.split(/\r?\n/)) {
    const s = raw.trim(), q = s.indexOf('=');
    if (!s) continue;
    const p = f.parts[f.parts.length - 1];
    if (s[0] === ';') { (p ? p.p : f.top).push([null, s]); continue; }
    if (q < 0) { const [k, ...n] = s.split(/\s+/); f.parts.push({ kind: NAMES.find(x => x.toLowerCase() === k.toLowerCase()) || k, name: n.join(' '), p: [] }); }
    else if (p) { const k = s.slice(0, q).trim(); p.p.push([/^caption$/i.test(k) ? 'Text' : k, s.slice(q + 1).trim()]); }
  }
  return f;
}
const write = f => [...f.top.map(c => c[1]), ...f.parts.flatMap(p => [`${p.kind} ${p.name}`, ...p.p.map(([k, v]) => k === null ? `  ${v}` : `  ${k}=${v}`)])].join('\n') + '\n';
const same = (a, b) => a !== null && a.toLowerCase() === b.toLowerCase();
const get = (p, k) => { const x = p.p.findLast(x => x[0] !== null && same(x[0], k)); return x ? x[1] : undefined; };
function set(p, k, v) {                                  // nothing for v takes it out
  const i = p.p.findIndex(x => x[0] !== null && same(x[0], k));
  if (v === undefined || v === null) { if (i >= 0) p.p.splice(i, 1); return; }
  if (i >= 0) { p.p[i][1] = String(v); return; }
  const rank = x => x === null ? 50 : /^on/i.test(x) ? 90 : (ORDER.findIndex(o => same(x, o)) + 100) % 100 === 99 ? 40 : ORDER.findIndex(o => same(x, o));
  let at = p.p.findIndex(x => x[0] !== null && rank(x[0]) > rank(k)); if (at < 0) at = p.p.length;
  p.p.splice(at, 0, [k, String(v)]);
}
const num = (p, k, other = 0) => { const v = get(p, k); return v === undefined ? other : parseInt(v, 10) || 0; };
function rect(p) { const [w, h] = size(p.kind); return { x: num(p, 'Left'), y: num(p, 'Top'), w: num(p, 'Width', w), h: num(p, 'Height', h) }; }
function place(p, r) {
  const [w, h] = size(p.kind);
  if (p.kind !== 'Form') { set(p, 'Left', Math.round(r.x)); set(p, 'Top', Math.round(r.y)); }
  set(p, 'Width', Math.round(r.w) === w ? undefined : Math.round(r.w)); set(p, 'Height', Math.round(r.h) === h ? undefined : Math.round(r.h));
}
const bare = p => KINDS[p.kind] && KINDS[p.kind].bare;

// ---- the project: its files, which are what's undone and kept
const STORE = 'psiren-studio';
const ICON = 24;
let project = { name: 'MyApp', files: {} }, formName = '', fileName = '', form = null, chosen = [], mistake = null, wrongForm = '';
const past = [], ahead = []; let lastKind = '', lastTime = 0;
const isBas = n => /\.bas$/i.test(n), inBasic = () => isBas(mainFile() || '');
const isForm = n => /\.frm$/i.test(n), isIcon = n => /\.icn$/i.test(n), base = n => n.replace(/\.[^.]*$/, '');
const forms = () => Object.keys(project.files).filter(isForm), codes = () => Object.keys(project.files).filter(n => !isForm(n) && !isIcon(n));
const bare_ = s => s.replace(/\W/g, '\\$&');
const mainFile = () => { const c = codes(); return c.find(n => same(base(n), project.name)) || c.find(n => isBas(n) ? /\bPROCform\b|^\s*LIBRARY\b/m.test(project.files[n]) : !/^\s*(unit)\b/i.test(quiet(project.files[n]))) || c[0]; };
const holds = f => inBasic() ? codes().find(n => new RegExp(`PROCform\\("${bare_(base(f))}(\\.frm)?"`, 'i').test(project.files[n])) || mainFile() : codes().find(n => new RegExp(`\\{\\$R\\s+(${base(f).replace(/\W/g, '\\$&')}|\\*)\\.frm\\s*\\}`, 'i').test(project.files[n]) && (!/\{\$R\s+\*/i.test(project.files[n]) || same(base(n), base(f)) || new RegExp(`\\{\\$R\\s+${base(f).replace(/\W/g, '\\$&')}\\.`, 'i').test(project.files[n]))) || mainFile();
const moment = () => ({ files: { ...project.files }, formName, fileName, chosen: [...chosen], at: [$('text').selectionStart, $('text').selectionEnd] });
// Something's about to change. Those of the same kind, soon after each other, are undone together.
function before(kind) {
  const t = Date.now();
  if (kind && kind === lastKind && t - lastTime < 900) { lastTime = t; return; }
  lastKind = kind || ''; lastTime = t;
  past.push(moment()); if (past.length > 300) past.shift(); ahead.length = 0;
}
function back(from, to) {
  if (!from.length) return;
  to.push(moment()); const m = from.pop(); lastKind = '';
  project.files = { ...m.files }; formName = m.formName; fileName = m.fileName; chosen = m.chosen;
  $('text').value = project.files[fileName] || ''; $('text').setSelectionRange(...m.at);
  badge(); changed();
}
let keepIn = 0;
// They're kept in this browser: or by Psiren Link, if it's Link that this has come from.
const link = document.documentElement.hasAttribute('data-link');
async function api(what, body, method = 'POST') {
  const r = await fetch('/api/' + what, method === 'GET' ? {} : { method, body: method === 'PUT' ? body : JSON.stringify(body || {}) }).catch(() => null);
  if (!r) throw new Error('Psiren Link has stopped. Start it again.');
  const v = await r.json().catch(() => ({ error: `Psiren Link said ${r.status}` }));
  if (!r.ok) throw new Error(v.error);
  return v;
}
let shelf = {}, putting = Promise.resolve();
const queued = f => { putting = putting.then(f).catch(e => hint(`It isn't being kept: ${e.message}`)); };
const all = () => { if (link) return shelf; try { return (JSON.parse(localStorage.getItem(STORE)) || {}).projects || {}; } catch { return {}; } };
const lastOne = () => { if (link) return Object.keys(shelf).sort((a, b) => shelf[b].when - shelf[a].when)[0]; try { return JSON.parse(localStorage.getItem(STORE)).last; } catch { return undefined; } };
function keepProject(name, p) {
  if (!link) { const a = all(); a[name] = p; localStorage.setItem(STORE, JSON.stringify({ projects: a, last: name })); return; }
  const was = shelf[name], fresh = !was || JSON.stringify({ ...was, when: 0 }) !== JSON.stringify({ ...p, when: 0 });
  shelf[name] = p;
  if (fresh) queued(() => api(`project?name=${encodeURIComponent(name)}`, JSON.stringify(p), 'PUT'));
}
function dropProject(name) {
  if (link) { delete shelf[name]; queued(() => api('projectdel', { name })); return; }
  const a = all(); delete a[name]; try { localStorage.setItem(STORE, JSON.stringify({ projects: a, last: project.name })); } catch { /* it'll say so when something's kept */ }
}
function keep(now) {
  clearTimeout(keepIn);
  const go = () => { try { keepProject(project.name, { files: { ...project.files }, when: Date.now(), form: formName, file: fileName, sent: { ...project.sent } }); } catch { hint("This browser won't keep your work: save it from Projects"); } };
  if (now) go(); else keepIn = setTimeout(go, 500);
}
addEventListener('pagehide', () => keep(true));
function load(name, files, o = {}) {
  project = { name, files: { ...files }, sent: { ...o.sent } }; past.length = ahead.length = 0; lastKind = '';
  formName = o.form in files ? o.form : forms().find(f => same(base(f), name)) || forms()[0] || '';
  fileName = o.file in files ? o.file : mainFile() || Object.keys(files)[0] || '';
  chosen = formName ? [0] : [];
  $('text').value = project.files[fileName] || ''; $('text').scrollTop = $('text').scrollLeft = 0; $('text').setSelectionRange(0, 0);
  $('called').textContent = name; $('hint').textContent = ''; badge();
  if (!formName && body.dataset.view === 'form' && !wide.matches) view('code');
  changed();
}

// ---- everything that shows what's in it
let checkIn = 0;
function changed(typing) {
  form = null; wrongForm = '';
  if (formName && !(formName in project.files)) formName = forms()[0] || '';
  if (formName) {
    const t = project.files[formName];
    wrongForm = lend([t], p => said(core._look(p)));
    if (!wrongForm) { form = read(t); const p = core._shown(); $('look').getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(core.HEAPU8.slice(p, p + 640 * 240 * 4)), 640, 240), 0, 0); }
  }
  chosen = form ? chosen.filter(i => i < form.parts.length) : [];
  bar(); outline(); if (!typing || !form || document.activeElement !== $('text')) settings();
  tabs(); colour();
  $('undo').disabled = !past.length; $('redo').disabled = !ahead.length;
  clearTimeout(checkIn); checkIn = setTimeout(check, typing ? 350 : 60);
  keep();
}
function put(f) { project.files[formName] = write(f); }
function edit(kind, f) { before(kind); f(); put(form); changed(); }
let hintIn = 0;
function hint(t) { $('hint').textContent = t; clearTimeout(hintIn); hintIn = setTimeout(() => { $('hint').textContent = ''; }, 6000); }
function bar() {
  const l = forms();
  $('which').replaceChildren(...l.map(n => make('option', { value: n, text: base(n), selected: n === formName })));
  $('which').hidden = !l.length; $('which').previousElementSibling.textContent = l.length ? 'Form' : 'This program has no form.';
  $('addform').textContent = l.length ? 'Add another form' : 'Add a form'; $('glass').hidden = !l.length;
  $('parts').querySelectorAll('button').forEach(b => { b.disabled = !form; });
}
$('which').onchange = e => { formName = e.target.value; chosen = [0]; changed(); };

// ---- the form: choosing, moving and sizing
const board = $('board'), look = $('look');
const origin = () => { const r = rect(form.parts[0]); return r.w >= 640 ? { x: 0, y: 24, w: 640, h: 216 } : { x: (640 - r.w) >> 1, y: Math.trunc((240 - r.h - 24) / 2) + 24, w: r.w, h: r.h }; };
const pct = (x, y, w, h) => `left:${x / 6.4}%;top:${y / 2.4}%;width:${w / 6.4}%;height:${h / 2.4}%`;
const spot = e => { const r = look.getBoundingClientRect(); return [(e.clientX - r.left) / r.width * 640, (e.clientY - r.top) / r.height * 240]; };
let guides = [];
function outline() {
  if (wrongForm) {
    board.replaceChildren(make('div', { class: 'wrong' }, make('b', { text: wrongForm }), make('button', { text: 'Show me', onclick: () => { const n = /line (\d+)/.exec(wrongForm); openFile(formName); view('code'); goLine(n ? +n[1] : 1); } })));
    $('unseen').replaceChildren(); return;
  }
  if (!form) { board.replaceChildren(); $('unseen').replaceChildren(); return; }
  const o = origin(), l = [];
  form.parts.forEach((p, i) => {
    if (!i || bare(p)) return;
    const r = rect(p), on = chosen.includes(i);
    if (!on && (p.kind === 'PaintBox' || p.kind === 'Label' && !get(p, 'Text') || get(p, 'Visible') !== undefined && !yes(get(p, 'Visible')))) l.push(make('div', { class: 'faint', style: pct(o.x + r.x, o.y + r.y, r.w, r.h) }));
  });
  for (const i of chosen) {
    const p = form.parts[i]; if (bare(p)) continue;
    const r = i ? rect(p) : { x: 0, y: -24, w: o.w, h: o.h + 24 }, one = chosen.length === 1;
    const k = look.getBoundingClientRect().width / 640, small = i && touch.matches && Math.min(r.w, r.h) * k < 56;       // too small for all of its corners, with a finger
    const b = make('div', { class: (i ? 'box' : 'box of') + (small ? ' small' : ''), style: pct(o.x + r.x, o.y + r.y, r.w, r.h) });
    if (one && (i || o.w < 640)) for (const h of small ? ['se'] : i ? ['nw', 'n', 'ne', 'e', 'se', 's', 'sw', 'w'] : ['e', 's', 'se']) b.append(make('b', { 'data-h': h, style: `left:${h.includes('w') ? 0 : h.includes('e') ? 100 : 50}%;top:${h.includes('n') ? 0 : h.includes('s') ? 100 : 50}%;cursor:${h}-resize` }));
    l.push(b);
  }
  for (const g of guides) l.push(make('div', { class: 'guide', style: g[0] === 'x' ? `left:${g[1] / 6.4}%;top:0;width:1px;height:100%` : `top:${g[1] / 2.4}%;left:0;height:1px;width:100%` }));
  board.replaceChildren(...l);
  const un = form.parts.map((p, i) => [p, i]).filter(([p]) => bare(p));
  $('unseen').replaceChildren(...un.map(([p, i]) => make('button', { text: `${p.kind === 'Timer' ? 'Timer' : 'Menu'}: ${p.kind === 'Timer' ? p.name : plain(get(p, 'Text') || p.name)}`, 'aria-pressed': String(chosen.includes(i)), onclick: () => { chosen = [i]; outline(); settings(); }, ondblclick: () => code(i) })));
}
function under(x, y) {                                   // which one's there: the one in front, but a box round others only if it's none of them
  const o = origin(); let g = 0;
  for (let i = form.parts.length - 1; i > 0; i--) { const p = form.parts[i]; if (bare(p)) continue; const r = rect(p); if (x >= o.x + r.x && y >= o.y + r.y && x < o.x + r.x + r.w && y < o.y + r.y + r.h) { if (p.kind !== 'GroupBox') return i; g = g || i; } }
  return g;
}
// Lines up with the others, and with the edges, if it's near. Gives how much further to go
function snap(r, not, sides) {
  guides = [];
  const o = origin(), xs = [16, o.w - 16, o.w / 2], ys = [];
  form.parts.forEach((p, i) => { if (!i || not.includes(i) || bare(p)) return; const q = rect(p); xs.push(q.x, q.x + q.w); ys.push(q.y, q.y + q.h, q.y + q.h / 2); });
  const by = (l, mine) => { let best = null; for (const v of l) for (const m of mine) { const d = v - m; if (Math.abs(d) <= 3 && (best === null || Math.abs(d) < Math.abs(best[0]))) best = [d, v]; } return best; };
  const mx = by(xs, sides.includes('m') ? [r.x, r.x + r.w, r.x + r.w / 2] : [...sides.includes('w') ? [r.x] : [], ...sides.includes('e') ? [r.x + r.w] : []]);
  const my = by(ys, sides.includes('m') ? [r.y, r.y + r.h, r.y + r.h / 2] : [...sides.includes('n') ? [r.y] : [], ...sides.includes('s') ? [r.y + r.h] : []]);
  if (mx) guides.push(['x', o.x + mx[1]]); if (my) guides.push(['y', o.y + my[1]]);
  const grid = v => Math.round(v / 2) * 2 - v;
  return [mx ? mx[0] : grid(sides.includes('e') ? r.x + r.w : r.x), my ? my[0] : grid(sides.includes('s') ? r.y + r.h : r.y)];
}
const within = (a, b) => a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h;
let drag = null, tapped = null, twice = -1;
// Its code comes up once the second tap's over, or the rest of the tap would go to what's there by then.
board.addEventListener('click', () => { if (twice >= 0) { const i = twice; twice = -1; code(i); } });
board.addEventListener('pointerdown', e => {
  if (!form || e.button) return;
  if (e.target.closest('button')) return;
  e.preventDefault(); board.focus({ preventScroll: true }); twice = -1;
  const [x, y] = spot(e), h = e.target.dataset.h, n = Date.now();
  if (h) { const i = chosen[0]; drag = { h, x, y, from: rect(form.parts[i]), l: [i], id: e.pointerId }; board.setPointerCapture(e.pointerId); return; }
  const i = under(x, y);
  if (tapped && tapped.i === i && n - tapped.n < 400) { tapped = null; twice = i; return; }
  tapped = { i, n };
  if (e.shiftKey || e.ctrlKey || e.metaKey) { if (i) chosen = chosen.includes(i) ? chosen.filter(c => c !== i) : [...chosen.filter(c => c), i]; outline(); settings(); return; }
  if (!chosen.includes(i)) { chosen = [i]; outline(); settings(); }
  if (!i) { drag = { band: true, x, y, id: e.pointerId }; board.setPointerCapture(e.pointerId); return; }
  // A box goes with what's in it.
  const l = new Set(chosen.filter(c => c && !bare(form.parts[c])));
  for (const c of [...l]) if (form.parts[c].kind === 'GroupBox') { const g = rect(form.parts[c]); form.parts.forEach((p, j) => { if (j && !bare(p) && within(rect(p), g)) l.add(j); }); }
  drag = { x, y, l: [...l], from: rect(form.parts[i]), was: [...l].map(j => rect(form.parts[j])), id: e.pointerId };
  board.setPointerCapture(e.pointerId);
});
board.addEventListener('pointermove', e => {
  if (!drag || e.pointerId !== drag.id) return;
  const [x, y] = spot(e); let dx = x - drag.x, dy = y - drag.y;
  if (!drag.on) { if (Math.hypot(dx, dy) < 3) return; drag.on = true; tapped = null; if (!drag.band) before(); }
  if (drag.band) {
    const o = origin(), r = { x: Math.min(x, drag.x), y: Math.min(y, drag.y), w: Math.abs(dx), h: Math.abs(dy) };
    chosen = form.parts.map((p, i) => i).filter(i => { if (!i || bare(form.parts[i])) return false; const q = rect(form.parts[i]); return q.x + o.x < r.x + r.w && q.x + o.x + q.w > r.x && q.y + o.y < r.y + r.h && q.y + o.y + q.h > r.y && !(form.parts[i].kind === 'GroupBox' && !within({ ...q, x: q.x + o.x, y: q.y + o.y }, r)); });
    outline(); board.append(make('div', { class: 'band', style: pct(r.x, r.y, r.w, r.h) })); return;
  }
  const f = drag.from;
  if (drag.h) {
    const r = { ...f }, h = drag.h, form0 = drag.l[0] === 0;
    if (form0) { if (h.includes('e')) r.w = Math.round(Math.min(620, Math.max(120, f.w + dx * 2)) / 2) * 2; if (h.includes('s')) r.h = Math.round(Math.min(204, Math.max(50, f.h + dy * 2)) / 2) * 2; }
    else {
      if (h.includes('w')) { dx = Math.min(dx, f.w - 10); r.x += dx; r.w -= dx; } if (h.includes('e')) r.w = Math.max(10, r.w + dx);
      if (h.includes('n')) { dy = Math.min(dy, f.h - 10); r.y += dy; r.h -= dy; } if (h.includes('s')) r.h = Math.max(10, r.h + dy);
      const [sx, sy] = e.altKey ? [0, 0] : snap(r, drag.l, h);
      if (h.includes('w')) { r.x += sx; r.w -= sx; } if (h.includes('e')) r.w += sx;
      if (h.includes('n')) { r.y += sy; r.h -= sy; } if (h.includes('s')) r.h += sy;
    }
    place(form.parts[drag.l[0]], r);
  } else {
    const o = origin(), r = { ...f, x: f.x + dx, y: f.y + dy }, [sx, sy] = e.altKey ? [0, 0] : snap(r, drag.l, 'm');
    dx += sx; dy += sy;
    const left = Math.min(...drag.was.map(w => w.x)), top = Math.min(...drag.was.map(w => w.y)), right = Math.max(...drag.was.map(w => w.x + w.w)), foot = Math.max(...drag.was.map(w => w.y + w.h));
    dx = Math.max(-left, Math.min(o.w - right, dx)); dy = Math.max(-top, Math.min(o.h - foot, dy));
    drag.l.forEach((j, k) => place(form.parts[j], { ...drag.was[k], x: drag.was[k].x + dx, y: drag.was[k].y + dy }));
  }
  put(form); changed();
});
function let_go(e) { if (!drag || e.pointerId !== drag.id) return; const band = drag.band; drag = null; guides = []; if (band && !chosen.length) chosen = [0]; outline(); settings(); }
board.addEventListener('pointerup', let_go); board.addEventListener('pointercancel', let_go);

const taken = n => forms().some(f => (f === formName && form ? form : read(project.files[f])).parts.some(p => same(p.name, n)));
function fresh(kind) { for (let i = 1; ; i++) if (!taken(kind + i)) return kind + i; }
function add(kind, x, y) {                               // where its middle goes, or wherever there's room
  if (!form) return;
  const [w, h] = size(kind), o = origin(), p = { kind, name: fresh(kind), p: [] };
  if (!bare(p)) {
    const r = { x: 16, y: 12, w: Math.min(w, o.w - 8), h: Math.min(h, o.h - 8) };
    if (x !== undefined) { r.x = x - o.x - w / 2; r.y = y - o.y - h / 2; const s = snap(r, [], 'm'); guides = []; r.x += s[0]; r.y += s[1]; }
    else {
      const free = q => q.x + q.w <= o.w && q.y + q.h <= o.h && !form.parts.some((z, i) => { if (!i || bare(z)) return false; const t = rect(z); return q.x < t.x + t.w + 6 && q.x + q.w + 6 > t.x && q.y < t.y + t.h + 4 && q.y + q.h + 4 > t.y; });
      search: for (let a = 16; a < o.w; a += 24) for (let b = 12; b < o.h; b += 8) if (free({ ...r, x: a, y: b })) { r.x = a; r.y = b; break search; }
    }
    r.x = Math.max(0, Math.min(o.w - r.w, r.x)); r.y = Math.max(0, Math.min(o.h - r.h, r.y));
    place(p, r);
  }
  if (KINDS[kind].p.some(k => /^Text/.test(k)) && !/^(Edit|Memo)$/.test(kind)) set(p, 'Text', p.name);
  edit(null, () => { form.parts.push(p); chosen = [form.parts.length - 1]; });
  settings();
}
function remove() { const l = chosen.filter(i => i); if (l.length) edit(null, () => { form.parts = form.parts.filter((_, i) => !l.includes(i)); chosen = [0]; }); }
let clip = [];
const copy = () => { const l = chosen.filter(i => i).sort((a, b) => a - b); if (l.length) clip = l.map(i => JSON.parse(JSON.stringify(form.parts[i]))); return l.length; };
function paste() {
  if (!clip.length || !form) return;
  edit(null, () => { const o = origin(); chosen = clip.map(c => { const p = JSON.parse(JSON.stringify(c)), r = rect(p); if (taken(p.name)) p.name = fresh(p.kind); if (!bare(p)) place(p, { ...r, x: Math.max(0, Math.min(o.w - r.w, r.x + 12)), y: Math.max(0, Math.min(o.h - r.h, r.y + 12)) }); form.parts.push(p); return form.parts.length - 1; }); });
}
function nudge(dx, dy, sizing) {
  const l = chosen.filter(i => i && !bare(form.parts[i])); if (!l.length) return;
  edit('nudge', () => { const o = origin(); for (const i of l) { const r = rect(form.parts[i]); if (sizing) { r.w = Math.max(10, r.w + dx); r.h = Math.max(10, r.h + dy); } else { r.x = Math.max(0, Math.min(o.w - r.w, r.x + dx)); r.y = Math.max(0, Math.min(o.h - r.h, r.y + dy)); } place(form.parts[i], r); } });
}
board.addEventListener('keydown', e => {
  if (!form) return;
  const c = e.ctrlKey || e.metaKey, by = c ? 8 : 1, k = e.key, to = { ArrowLeft: [-by, 0], ArrowRight: [by, 0], ArrowUp: [0, -by], ArrowDown: [0, by] }[k];
  if (to) nudge(...to, e.shiftKey);
  else if (k === 'Delete' || k === 'Backspace') remove();
  else if (k === 'Enter') code(chosen[0] || 0);
  else if (k === 'Escape' && !(chosen.length === 1 && !chosen[0])) { chosen = [0]; outline(); settings(); }
  else if (k === 'Tab' && !c) { const n = form.parts.length, i = (chosen[0] ?? 0) + (e.shiftKey ? -1 : 1); if (i < 0 || i >= n) return; chosen = [i]; outline(); settings(); }
  else if (c && /^c$/i.test(k)) copy(); else if (c && /^x$/i.test(k)) { if (copy()) remove(); } else if (c && /^v$/i.test(k)) paste();
  else if (c && /^d$/i.test(k)) { if (copy()) paste(); } else if (c && /^a$/i.test(k)) { chosen = form.parts.map((_, i) => i).slice(1); outline(); settings(); }
  else return;
  e.preventDefault();
});

// ---- what there is to add: dragged on, or tapped
for (const kind of NAMES.slice(1)) {
  const b = make('button', { title: KINDS[kind].about, 'data-kind': kind }); b.innerHTML = `<svg viewBox="0 0 26 20" aria-hidden="true">${KINDS[kind].i}</svg>${kind}`;
  let from = null, ghost = null;
  const stop = () => { if (ghost) ghost.remove(); from = ghost = null; };
  b.addEventListener('pointerdown', e => { if (e.button || b.disabled) return; from = [e.clientX, e.clientY]; if (e.pointerType === 'mouse') e.preventDefault(); b.setPointerCapture(e.pointerId); });
  b.addEventListener('pointermove', e => {
    if (!from) return;
    if (!ghost) { if (Math.hypot(e.clientX - from[0], e.clientY - from[1]) < 6) return; const r = look.getBoundingClientRect(), [w, h] = size(kind); ghost = body.appendChild(make('div', { class: 'ghost', text: kind, style: `width:${Math.max(70, w * r.width / 640)}px;height:${Math.max(24, h * r.width / 640)}px` })); }
    ghost.style.left = `${e.clientX - ghost.offsetWidth / 2}px`; ghost.style.top = `${e.clientY - ghost.offsetHeight / 2}px`;
  });
  b.addEventListener('pointerup', e => { if (!from) return; const was = ghost; stop(); if (was) { b.moved = true; setTimeout(() => { b.moved = false; }, 50); const r = look.getBoundingClientRect(); if (e.clientX >= r.left && e.clientX < r.right && e.clientY >= r.top && e.clientY < r.bottom) add(kind, ...spot(e)); } });
  b.addEventListener('pointercancel', stop);
  b.addEventListener('click', () => { if (!b.moved) add(kind); });
  $('parts').append(b);
}

// ---- its settings
function row(label, input, about) { const id = `s${row.n = (row.n || 0) + 1}`; input.id = id; if (about) input.title = about; return make('div', { class: 'row' }, make('label', { for: id, text: label, title: about }), input); }
function settings() {
  const box = $('settings'), top = box.scrollTop;
  if (!form) { box.replaceChildren(make('p', { text: wrongForm ? 'Put the form right first.' : 'Add a form to lay out what\'s on the screen, or carry on without one.' })); return; }
  const many = chosen.length > 1, i = chosen[0] ?? 0, p = form.parts[i], l = [];
  const now = () => form.parts[i];                        // the form's read again after each change, so p is only how it was
  if (many) l.push(make('h2', { text: `${chosen.length} chosen` }), make('p', { text: 'Drag them, or use the arrow keys.' }));
  else {
    const K = KINDS[p.kind], r = rect(p);
    const input = (k, v, kind, how) => { const e = make('input', { value: v, ...how }); e.oninput = () => { edit(`set ${i} ${k}`, () => how.set(e.value)); }; return e; };
    l.push(make('h2', {}, make('span', { text: i ? p.kind : 'Form (the screen)' }), make('button', { class: 'what', text: '?', 'aria-label': `About a ${p.kind}`, title: `About a ${p.kind}`, onclick: () => openBook(p.kind) })));
    const name = make('input', { value: p.name, spellcheck: 'false', autocapitalize: 'off' });
    name.onchange = () => { const w = rename(i, name.value.trim()); if (w) { hint(w); name.classList.add('bad-in'); } };
    l.push(row('Name', name, 'What the program calls it'));
    for (const k of K.p) {
      if (/^Text/.test(k)) {
        const t = make(k === 'Text+' ? 'textarea' : 'input', k === 'Text+' ? { rows: 3 } : {}); t.value = plain(get(p, 'Text') || '');
        t.oninput = () => edit(`set ${i} Text`, () => set(now(), 'Text', escaped(t.value)));
        l.push(row('Text', t));
      } else if (k === 'Items') {
        const t = make('textarea', { rows: 4 }); t.value = (get(p, k) || '').split('|').map(plain).join('\n');
        t.oninput = () => edit(`set ${i} Items`, () => set(now(), k, t.value ? t.value.split('\n').map(s => s.replace(/\|/g, '/').replace(/\\/g, '\\\\')).join('|') : undefined));
        l.push(row('Items', t, 'One on each line'));
      } else if (k === 'Font' || k === 'Align') {
        const o = k === 'Font' ? FONTS : ['Left', 'Centre', 'Right'], v = get(p, k) || '0', at = /^\d/.test(v) ? +v : { centre: 1, right: 2 }[v.toLowerCase()] || 0;
        const s = make('select', {}, ...o.map((t, n) => make('option', { value: n, text: k === 'Font' ? `${n}: ${t}` : t, selected: n === at })));
        s.onchange = () => edit(null, () => set(now(), k, s.value === '0' ? undefined : k === 'Align' ? ['', 'centre', 'right'][+s.value] : s.value));
        l.push(row(k, s));
      } else if (k === 'Key') l.push(row('Ctrl and', input(k, get(p, k) || '', '', { maxlength: 1, set: v => set(now(), k, v ? v.toUpperCase() : undefined) }), HELP[k]));
      else if (!CHECKS.has(k) && k !== 'Width' && k !== 'Height') { const other = { ItemIndex: -1, Max: 100, Interval: 1000 }[k] ?? 0; l.push(row(LABELS[k] || k, input(k, num(p, k, other), '', { type: 'number', set: v => set(now(), k, v === '' || +v === other ? undefined : Math.trunc(+v)) }), HELP[k])); }
    }
    if (!K.bare) {
      const pair = make('div', { class: 'pair' });
      const one = (k, f) => pair.append(row(k, input(k, Math.round(r[f]), '', { type: 'number', set: v => { const q = rect(now()); q[f] = Math.trunc(+v) || 0; if (f === 'w' || f === 'h') q[f] = Math.max(1, q[f]); if (!i) { set(now(), 'Width', Math.min(640, q.w) === 640 ? undefined : q.w); set(now(), 'Height', q.w >= 640 ? undefined : Math.min(216, q.h)); } else place(now(), q); } })));
      if (i) { one('Left', 'x'); one('Top', 'y'); }
      if (i || r.w < 640) { one('Width', 'w'); one('Height', 'h'); }
      l.push(pair);
      if (!i) l.push(make('div', { class: 'checks' }, make('label', {}, make('input', { type: 'checkbox', checked: r.w >= 640, onchange: e => { const whole = e.target.checked; edit(null, () => { set(now(), 'Width', whole ? undefined : 360); set(now(), 'Height', whole ? undefined : 150); }); } }), 'Fills the screen')));
    }
    const checks = [...K.p.filter(k => CHECKS.has(k)), ...i && !K.bare ? ['Visible', 'Enabled'] : []];
    if (checks.length) l.push(make('div', { class: 'checks' }, ...checks.map(k => { const on = k === 'Visible' || k === 'Enabled', v = get(p, k); return make('label', { title: HELP[k] }, make('input', { type: 'checkbox', checked: v === undefined ? on : yes(v), onchange: e => { const c = e.target.checked; edit(null, () => set(now(), k, c === on ? undefined : c ? 1 : 0)); } }), k); })));
    if (K.e.length) {
      l.push(make('h2', { text: 'What it does' }));
      const procs = procedures();
      for (const ev of K.e) {
        const has = get(p, ev) || '', own = handler(p, ev), names = [...new Set([...procs, ...has ? [has] : []])], s = make('select', {}, make('option', { value: '', text: 'Nothing' }), ...names.map(n => make('option', { value: n, text: n, selected: same(n, has) })), names.some(n => same(n, own)) ? null : make('option', { value: '+', text: `New: ${own}` }));
        s.onchange = () => { if (s.value === '+') code(i, ev); else edit(null, () => set(now(), ev, s.value || undefined)); };
        l.push(make('div', { class: 'row' }, make('label', { text: EVENTS[ev], title: ev }), make('div', { class: 'does' }, s, make('button', { text: '\u2192', title: 'Go to its code', 'aria-label': `Go to the code for ${EVENTS[ev]}`, onclick: () => code(i, ev) }))));
      }
    }
  }
  if (chosen.some(c => c)) l.push(make('div', { class: 'acts' }, make('button', { text: 'Another', onclick: () => { copy(); paste(); } }), many ? null : make('button', { text: 'In front', title: 'Last to be drawn, and last with Tab', onclick: () => edit(null, () => { const [x] = form.parts.splice(i, 1); form.parts.push(x); chosen = [form.parts.length - 1]; }) }), many ? null : make('button', { text: 'Behind', title: 'First to be drawn, and first with Tab', onclick: () => edit(null, () => { const [x] = form.parts.splice(i, 1); form.parts.splice(1, 0, x); chosen = [1]; }) }), make('button', { text: 'Remove', onclick: remove })));
  else if (!many) l.push(make('div', { class: 'acts' }, make('button', { text: iconOf() ? 'Change the app\'s icon' : 'Draw an icon for the app', onclick: drawIcon }), forms().length < 2 ? null : make('button', { text: 'Remove this form', onclick: async () => { if (await ask('Remove this form?', `${formName} goes from the project.`, 'Remove it')) dropFile(formName); } })));
  // What's being typed in stays as it is: only the rest is new.
  const a = document.activeElement, at = box.contains(a) && a.matches('input:not([type=checkbox]), textarea') ? [...box.querySelectorAll('input, textarea, select')].indexOf(a) : -1;
  if (at >= 0 && box.dataset.of === `${formName} ${p.kind} ${i}`) return;
  box.dataset.of = `${formName} ${p.kind} ${i}`;
  box.replaceChildren(...l); box.scrollTop = top;
}
$('settings').addEventListener('focusout', () => setTimeout(() => { if (!$('settings').contains(document.activeElement) && document.activeElement !== board) settings(); }));

// ---- the code. Its words, with what's in comments and quotes known for what it is
const TOKEN = /(\{[^}]*\}?|\(\*[\s\S]*?(?:\*\)|$)|\/\/[^\n]*)|('(?:[^'\n]|'')*'?|#\$?[0-9a-f]+)|(\$[0-9a-f]+|\d+(?:\.\d+)?(?:e[+-]?\d+)?)|([a-z_]\w*)|\s+|[^]/gi;
const TOKEN_B = new RegExp(`(\\bREM[^\\n]*)|("[^"\\n]*"?)|(&[0-9A-Fa-f]+|%[01]+\\b|\\d+(?:\\.\\d*)?(?:E[+-]?\\d+)?|\\.\\d+)|((?:PROC|FN)[A-Za-z0-9_\`]+)|(${[...BASIC].sort((a, b) => b.length - a.length).map(w => w.replace(/[$(]/g, '\\$&')).join('|')})|[A-Za-z_\`][A-Za-z0-9_\`]*[%$]?|\\s+|[^]`, 'g');
const quietB = s => s.replace(TOKEN_B, (t, c, q) => c || q ? t.replace(/[^\n]/g, ' ') : t);
const quiet = s => s.replace(TOKEN, (t, c, q) => c || q ? t.replace(/[^\n]/g, ' ') : t);
const html = s => s.replace(/[&<>]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;' }[c]));
const text = $('text');
function tinted(s, fileName) {
  return isForm(fileName) ? html(s).replace(/^(\s*)(;.*)$/gm, '$1<span class="c">$2</span>').replace(/^([A-Za-z]+)( \w+)?$/gm, '<span class="k">$1</span>$2')
    : isBas(fileName) ? s.replace(TOKEN_B, (t, c, q, n, p, k) => c ? `<span class="c">${html(t)}</span>` : q ? `<span class="s">${html(t)}</span>` : n ? `<span class="n">${html(t)}</span>` : p ? `<span class="d">${t}</span>` : k ? `<span class="k">${t}</span>` : html(t))
    : s.replace(TOKEN, (t, c, q, n, w) => c ? `<span class="${/^(\{|\(\*)\$/.test(c) ? 'd' : 'c'}">${html(t)}</span>`.replace(/\n/g, `</span>\n<span class="${/^(\{|\(\*)\$/.test(c) ? 'd' : 'c'}">`) : q ? `<span class="s">${html(t)}</span>` : n ? `<span class="n">${t}</span>` : w && RESERVED.has(w.toLowerCase()) ? `<span class="k">${t}</span>` : html(t));
}
function colour() {
  const s = project.files[fileName] || '', bad = mistake && same(mistake.file, fileName) ? mistake.line : 0;
  const h = tinted(s, fileName);
  const l = h.split('\n'), pad = String(l.length).length;
  if (bad && bad <= l.length) l[bad - 1] = `<mark>${l[bad - 1] || ' '}</mark>`;
  $('coloured').innerHTML = l.join('\n') + '\n\n';
  $('numbers').innerHTML = l.map((_, i) => { const n = String(i + 1).padStart(Math.max(2, pad)); return i + 1 === bad ? `<mark>${n}</mark>` : n; }).join('\n') + '\n\n\n';
  scrolled();
}
function scrolled() { $('coloured').scrollTop = $('numbers').scrollTop = text.scrollTop; $('coloured').scrollLeft = text.scrollLeft; }
text.addEventListener('scroll', scrolled, { passive: true });
text.addEventListener('beforeinput', e => { if (e.inputType === 'historyUndo') { e.preventDefault(); back(past, ahead); } else if (e.inputType === 'historyRedo') { e.preventDefault(); back(ahead, past); } else before(/^insertText|^insertComposition|^deleteContent/.test(e.inputType) ? `type ${e.inputType.slice(0, 6)}` : null); });
text.addEventListener('input', () => { project.files[fileName] = text.value; changed(true); });
function type(s, from = text.selectionStart, to = text.selectionEnd, how = 'end') { before('type insert'); text.setRangeText(s, from, to, how); project.files[fileName] = text.value; changed(true); }
let leave = false;
text.addEventListener('keydown', e => {
  const s = text.value, a = text.selectionStart, b = text.selectionEnd, c = e.ctrlKey || e.metaKey;
  if (e.key === 'Escape') { leave = true; return; }       // so that Tab can go on to the next thing
  if (e.key === 'Tab' && !leave && !c) {
    e.preventDefault();
    const from = s.lastIndexOf('\n', a - 1) + 1;
    if (a === b && !e.shiftKey) type(' '.repeat(2 - (a - from) % 2));
    else { let to = s.indexOf('\n', Math.max(a, b - 1)); if (to < 0) to = s.length; const t = s.slice(from, to).split('\n').map(l => e.shiftKey ? l.replace(/^ {1,2}/, '') : l && '  ' + l).join('\n'); type(t, from, to, 'select'); }
  } else if (e.key === 'Enter' && !c && !e.isComposing) {
    e.preventDefault();
    const line = s.slice(s.lastIndexOf('\n', a - 1) + 1, a), more = isBas(fileName) ? /\b(THEN|OF|REPEAT)\s*$|^\s*(ELSE|WHILE\b.*|FOR\b.*|WHEN\b[^:]*|OTHERWISE)\s*$/.test(quietB(line)) && !/NEXT|ENDWHILE/.test(line) : /\b(begin|then|else|do|repeat|of|record|var|const|type|try)\s*$/i.test(quiet(line)) && !isForm(fileName);
    type('\n' + /^ */.exec(line)[0] + (more ? '  ' : '')); caret();
  }
  leave = false;
});
function caret() { const s = text.value.slice(0, text.selectionStart), h = parseFloat(getComputedStyle($('paper')).lineHeight), y = (s.split('\n').length - 1) * h; if (y < text.scrollTop) text.scrollTop = Math.max(0, y - h); else if (y + h * 2.5 > text.scrollTop + text.clientHeight) text.scrollTop = y + h * 2.5 - text.clientHeight; }
function goLine(n, column = 1) {
  const l = text.value.split('\n'); n = Math.max(1, Math.min(n, l.length));
  const at = l.slice(0, n - 1).reduce((a, s) => a + s.length + 1, 0) + Math.min(l[n - 1].length, Math.max(0, column - 1));
  text.focus({ preventScroll: true }); text.setSelectionRange(at, at);
  const h = parseFloat(getComputedStyle($('paper')).lineHeight); text.scrollTop = Math.max(0, (n - 1) * h - text.clientHeight / 2.5); text.scrollLeft = 0; scrolled();
}
function openFile(n) { if (!(n in project.files)) return; fileName = n; text.value = project.files[n]; text.scrollTop = text.scrollLeft = 0; text.setSelectionRange(0, 0); lastKind = ''; tabs(); colour(); keep(); }
function tabs() {
  $('files').replaceChildren(...[...codes(), ...forms()].map(n => make('button', { role: 'tab', text: n, 'aria-selected': String(n === fileName), onclick: () => openFile(n) })), make('button', { text: '+', 'aria-label': inBasic() ? 'Add a library' : 'Add a unit', title: `Add a ${inBasic() ? 'library' : 'unit'}: more code, in a file of its own`, onclick: addUnit }));
}

// ---- the code and the form together
const parsed = {};
function procedures(n = holds(formName)) { const s = project.files[n] || ''; if (isBas(n)) return [...quietB(s).matchAll(/^\s*DEF\s*PROC(\w+)(?!\w|\()/gm)].map(m => m[1]); if (parsed.s !== s) { parsed.s = s; const q = quiet(s); parsed.l = [...q.matchAll(/^[ \t]*procedure\s+(\w+)\s*;(?!\s*forward)/gim)].map(m => s.substr(m.index + m[0].search(/\w+\s*;/), m[1].length)); } return parsed.l; }
const handler = (p, ev) => p.name.replace(/_$/, '') + ev.slice(2);
function mainBegin(s) {                                  // where the program's own begin is, or the end of a unit
  const l = [...quiet(s).matchAll(/\b(begin|end|case|record|object|asm|try|implementation|initialization)\b(\s*\.(?!\.))?/gi)];
  let i = l.findLastIndex(m => /^end/i.test(m[1]) && m[2]); if (i < 0) return -1;
  for (let deep = 1, j = i - 1; j >= 0; j--) { const w = l[j][1].toLowerCase(); if (w === 'end') deep++; else if (w === 'implementation' || w === 'initialization') return w === 'initialization' ? l[j].index : l[i].index; else if (!--deep) return l[j].index; }
  return l[i].index;
}
function code(i, ev) {                                   // to what it does, which is made if there isn't one yet
  if (!form) return;
  const p = form.parts[i]; ev = ev || KINDS[p.kind].e.find(x => get(p, x)) || KINDS[p.kind].e[0];
  if (!ev) { hint(`Nothing happens to a ${p.kind}: your code changes it`); return; }
  const n = holds(formName); let name = get(p, ev);
  if (!n) return;
  let s = project.files[n];
  const find = () => { const m = isBas(n) ? new RegExp(`^\\s*DEF\\s*PROC${name}(?!\\w)`, 'm').exec(quietB(s)) : new RegExp(`^[ \\t]*procedure\\s+${name}\\s*;(?!\\s*forward)`, 'im').exec(quiet(s)); return m ? m.index : -1; };
  if (!name || find() < 0) {
    before();
    name = name || handler(p, ev);
    set(p, ev, name); put(form);
    if (find() < 0 && isBas(n)) { s = `${s.trimEnd()}\n\nDEF PROC${name}\n\nENDPROC\n`; project.files[n] = s; }
    else if (find() < 0) { const at = mainBegin(s), t = `procedure ${name};\nbegin\n  \nend;\n\n`; s = at < 0 ? `${s.trimEnd()}\n\n${t}` : s.slice(0, at) + t + s.slice(at); project.files[n] = s; }
  }
  fileName = n; text.value = s; changed();
  if (!wide.matches) view('code');
  const at = find(), first = s.slice(0, at).split('\n').length + (isBas(n) ? /^\s*/.exec(s.slice(at))[0].split('\n').length - 1 : 0), l = s.split('\n'); if (isBas(n)) { goLine(first + 1, 99); return; } let k = first; while (k < l.length && !/^\s*begin\b/i.test(l[k])) k++;
  goLine(k + 2 <= l.length ? k + 2 : first, 99);
}
const wordsB = (s, from, to, own) => s.replace(TOKEN_B, (t, c, q, n, p) => own ? t === `${from}%` ? `${to}%` : t : p && t === `PROC${from}` ? `PROC${to}` : t);
const words = (s, from, to) => { const r = new RegExp(`^${from}$`, 'i'); return s.replace(TOKEN, (t, c, q, n, w) => w && r.test(w) ? to : t); };
function rename(i, to) {
  const p = form.parts[i], from = p.name;
  if (to === from) return '';
  if (isPlain(to) && !isName(to)) return `BASIC would take that for its word ${basicWord(to)}`;
  if (!isName(to)) return 'A name has letters, numbers and _, and can\'t be one of the language\'s own words';
  if (!same(to, from) && taken(to)) return `There's already something called ${to}`;
  const n = holds(formName);
  if (n && !isBas(n) && new RegExp(`\\b(procedure|function)\\s+${to}\\b`, 'i').test(quiet(project.files[n]))) return `The program already has something called ${to}`;
  edit(null, () => {
    p.name = to;
    const swaps = [[from, to]];
    for (const x of p.p) if (x[0] !== null && /^on/i.test(x[0]) && same(x[1], from.replace(/_$/, '') + x[0].slice(2))) { const t = to.replace(/_$/, '') + x[0].slice(2); swaps.push([x[1], t]); x[1] = t; }
    for (const [a, b] of swaps) { for (const q of form.parts) for (const x of q.p) if (x[0] !== null && /^on/i.test(x[0]) && same(x[1], a)) x[1] = b; for (const c of codes()) project.files[c] = isBas(c) ? wordsB(project.files[c], a, b, a === from) : words(project.files[c], a, b); }
  });
  text.value = project.files[fileName]; settings();
  return '';
}
async function addForm() {
  let k = 1; const have = Object.keys(project.files); while (have.some(n => same(base(n), k === 1 && !forms().length ? project.name : `Form${k + 1}`))) k++;
  const first = !forms().length, n = first ? 'Main' : `Form${k + 1}`, file = first && !(`${project.name}.frm` in project.files) ? `${project.name}.frm` : `${n}.frm`;
  before();
  project.files[file] = first ? `Form ${n}\n  Text=${project.name}\n` : `Form ${n}\n  Width=360\n  Height=150\n  Text=${n}\nButton ${n}OK\n  Left=234\n  Top=110\n  Text=OK\n  Default=1\n  ModalResult=1\n`;
  const m = mainFile(); let s = project.files[m];
  if (isBas(m)) {
    const l = s.split('\n'), had = l.findLastIndex(x => /^\s*PROCform\(/.test(x)), lib = l.findIndex(x => /^\s*LIBRARY\s*"FORMS"/i.test(x));
    if (had >= 0) l.splice(had + 1, 0, `PROCform("${file}")`);
    else { let at = lib + 1; if (lib < 0) { while (at < l.length && /^\s*(REM\b.*)?$/.test(l[at])) at++; l.splice(at++, 0, 'LIBRARY "FORMS"'); } l.splice(at, 0, `PROCform("${file}")`, ...first && !/PROCrun\(/.test(s) ? [`PROCrun(${n}%)`] : []); }
    project.files[m] = l.join('\n'); formName = file; chosen = [0]; text.value = project.files[fileName];
    changed(); hint(first ? `PROCrun(${n}%) in the program starts it` : `PROCrun(${n}%) in the program shows it, and FNshow(${n}%) says which button was pressed`); return;
  }
  const last = [...s.matchAll(/\{\$R\s+[\w*]+\.frm\s*\}[^\n]*\n?/gi)].pop();
  if (last) s = `${s.slice(0, last.index + last[0].length).trimEnd()}\n{$R ${file}}\n${s.slice(last.index + last[0].length)}`;
  else {
    const q = quiet(s), u = /\buses\b([^;]*);/i.exec(q), h = /\bprogram\b[^;]*;/i.exec(q);
    if (u) { const has = /\bforms\b/i.test(u[1]), at = u.index + u[0].length; s = `${s.slice(0, at - 1)}${has ? '' : ', Forms'};\n{$R ${file}}${s.slice(at)}`; }
    else { const at = h ? h.index + h[0].length : 0; s = `${s.slice(0, at)}\nuses Forms;\n{$R ${file}}${s.slice(at)}`; }
  }
  project.files[m] = s; formName = file; chosen = [0]; text.value = project.files[fileName];
  changed(); hint(first ? 'Main.Run in the program starts it' : `${n}.ShowModal in the program shows it`);
}
$('addform').onclick = addForm;
function dropFile(n) {
  before(); delete project.files[n];
  for (const c of codes()) project.files[c] = isForm(n) ? isBas(c) ? project.files[c].replace(new RegExp(`^\\s*PROCform\\("${bare_(base(n))}(\\.frm)?"\\)[ \\t]*\\n?`, 'gim'), '') : project.files[c].replace(new RegExp(`\\{\\$R\\s+${base(n)}\\.frm\\s*\\}[ \\t]*\\n?`, 'gi'), '') : project.files[c];
  if (formName === n) formName = forms()[0] || ''; if (fileName === n) fileName = mainFile() || Object.keys(project.files)[0]; chosen = [0]; text.value = project.files[fileName] || ''; changed();
}
async function addUnit() {
  const b = inBasic(), n = await askName(b ? 'Add a library' : 'Add a unit', 'More code, in a file of its own. What should it be called?', b ? 'Library1' : 'Unit1');
  if (!n) return;
  if (Object.keys(project.files).some(f => same(base(f), n))) { tell("That name's taken", `There's already a ${n} in this project.`); return; }
  if (b) {
    const m = mainFile(), l = project.files[m].split('\n'), at = l.findLastIndex(x => /^\s*LIBRARY\b/.test(x)); let k = at + 1; if (at < 0) while (k < l.length && /^\s*(REM\b.*)?$/.test(l[k])) k++;
    before(); l.splice(k, 0, `LIBRARY "${n}"`); project.files[m] = l.join('\n'); project.files[`${n}.bas`] = `REM > ${n}\nREM Procedures and functions for the program to use.\n\n`; openFile(`${n}.bas`); changed(); if (!wide.matches) view('code'); return;
  }
  before(); project.files[`${n}.pas`] = `unit ${n};\n\ninterface\n\nimplementation\n\nend.\n`; fileName = `${n}.pas`; text.value = project.files[fileName]; changed(); if (!wide.matches) view('code');
}

// ---- is it right? It's compiled as it's typed
function check() {
  clearTimeout(checkIn); checkIn = 0;
  const main = mainFile(); mistake = null;
  if (!main) { state(''); return false; }
  if (isBas(main)) {
    mistake = checkBasic(main);
    state(mistake ? `${mistake.file}, line ${mistake.line}: ${mistake.why}` : 'It looks right. BASIC finds anything else as it runs', !!mistake);
    colour(); return !mistake;
  }
  core._empty(); for (const [n, t] of Object.entries(project.files)) lend([n, t], (a, b) => core._file(a, b));
  const m = lend([main], p => said(core._make(p)));
  if (m) { const [file, line, column, why] = m.split('\t'); const f = /^(.*), at line (\d+) of (\S+\.frm)$/i.exec(why), at = f ? f[3] : file; mistake = { file: Object.keys(project.files).find(n => same(n, at)) || main, line: +(f ? f[2] : line), column: f ? 1 : +column, why: f ? f[1] : why }; }
  state(mistake ? `${mistake.file}, line ${mistake.line}: ${mistake.why}` : 'No mistakes', !!mistake);
  colour(); return !mistake;
}
// BASIC isn't compiled, so this only finds what can be seen by looking: what's begun and never ended, and what isn't there.
const OURS = 'form run show close text value get set index count add clear delete item load save focus refresh draw update message confirm input fixed'.split(' ');
function checkBasic(main) {
  const wrong = (file, line, why, column = 1) => ({ file, line, column, why });
  const defined = new Set(), used = []; let forms_ = false, strange = false;
  for (const f of codes().filter(isBas)) {
    const l = project.files[f].split('\n'), open = []; let def = null, loops = {};
    const over = at => {
      const o = open[0]; if (o) return wrong(f, o.at, `This ${o.w} has no ${o.w === 'IF' ? 'ENDIF' : 'ENDCASE'}`);
      for (const [w, x] of Object.entries(loops)) if (x.n && !x.shut) return wrong(f, x.at, `This ${w} has no ${{ REPEAT: 'UNTIL', WHILE: 'ENDWHILE', FOR: 'NEXT' }[w]}`);
      if (def && !def.shut) return wrong(f, def.at, `This has no ${def.fn ? 'line that begins with =, to say what it gives' : 'ENDPROC'}`);
      return null;
    };
    for (let i = 0; i < l.length; i++) {
      const t = l[i].replace(/^\s*\d+/, ''); if (/^\s*(REM|\*|DATA)/.test(t)) continue;
      const rem = t.replace(/"[^"]*"/g, m => '_'.repeat(m.length)), cut = rem.search(/\bREM/), s = cut < 0 ? rem : rem.slice(0, cut);
      if (s.includes('"')) return wrong(f, i + 1, 'This text never ends: it needs another "', s.indexOf('"') + 1);
      const q = quietB(cut < 0 ? t : t.slice(0, cut)); let deep = 0; for (const c of q) { deep += c === '(' ? 1 : c === ')' ? -1 : 0; if (deep < 0) break; }
      if (deep) return wrong(f, i + 1, deep > 0 ? 'A ) is missing' : 'There\'s a ) too many');
      const d = /^\s*DEF\s*(PROC|FN)([\w`]+)/.exec(q);
      if (d) { const e = over(i); if (e) return e; def = { at: i + 1, fn: d[1] === 'FN' }; loops = {}; defined.add(d[1] + d[2]); }
      if (def && (/\bENDPROC/.test(q) || /(^|:|\bTHEN|\bELSE)\s*=/.test(q))) def.shut = true;
      const lib = /\bLIBRARY\s*"([^"]*)"/i.exec(t); if (lib) { if (same(lib[1].replace(/\.bas$/i, ''), 'FORMS')) forms_ = true; else if (!codes().some(n => isBas(n) && same(base(n), lib[1].replace(/\.bas$/i, '')))) strange = true; } else if (/\b(LIBRARY|OVERLAY|INSTALL)/.test(q)) strange = true;
      for (const m of q.matchAll(/(PROC|FN)([\w`]+)/g)) if (!d || m.index > d.index + d[0].length - m[0].length) used.push([f, i + 1, m[1] + m[2], m.index + 1]);
      const w = [...q.matchAll(TOKEN_B)].filter(m => m[5]).map(m => m[5]);
      if (/^\s*ENDIF/.test(q)) { if (!open.length || open[open.length - 1].w !== 'IF') return wrong(f, i + 1, 'There\'s no IF for this ENDIF'); open.pop(); }
      if (/^\s*ENDCASE/.test(q)) { if (!open.length || open[open.length - 1].w !== 'CASE') return wrong(f, i + 1, 'There\'s no CASE for this ENDCASE'); open.pop(); }
      if (/\bTHEN\s*$/.test(q)) open.push({ w: 'IF', at: i + 1 }); if (/\bOF\s*$/.test(q) && w.includes('CASE')) open.push({ w: 'CASE', at: i + 1 });
      for (const [a, b] of [['REPEAT', 'UNTIL'], ['WHILE', 'ENDWHILE'], ['FOR', 'NEXT']]) { if (w.includes(a)) { loops[a] = loops[a] || { at: i + 1 }; loops[a].n = 1; } if (w.includes(b)) { loops[a] = loops[a] || { at: i + 1 }; loops[a].shut = true; } }
    }
    const e = over(l.length); if (e) return e;
  }
  for (const [f, line, n, column] of used) if (!defined.has(n) && !strange && !(forms_ && OURS.includes(n.replace(/^(PROC|FN)/, '')))) return wrong(f, line, n === 'PROCform' ? 'LIBRARY "FORMS" has to come before this' : `There's no DEF ${n}`, column);
  for (const f of forms()) {
    const bad = lend([project.files[f]], p => said(core._look(p))), at = /, at line (\d+) of the form$/.exec(bad); if (bad) return wrong(f, at ? +at[1] : 1, bad.replace(/, at line \d+ of the form$/, ''));
    project.files[f].split('\n').forEach((t, i) => {
      const e = /^\s*(On\w+)\s*=\s*(\w+)/i.exec(t), k = /^\s*([A-Za-z]+)\s+(\w+)\s*$/.exec(t);
      if (!mistake_ && e && !defined.has('PROC' + e[2]) && !strange) mistake_ = wrong(f, i + 1, `There's no DEF PROC${e[2]}`);
      if (!mistake_ && k && !t.includes('=') && basicWord(k[2])) mistake_ = wrong(f, i + 1, `BASIC would take ${k[2]} for its word ${basicWord(k[2])}`);
    });
    if (mistake_) { const m = mistake_; mistake_ = null; return m; }
  }
  return null;
}
let mistake_ = null;
// Which line of the text that is, by the number that BASIC has for it.
function lineOf(file, n) { const l = (project.files[file] || '').split('\n'), has = l.filter(t => t.trim()); if (has.length && has.every(t => /^\s*\d/.test(t))) return l.findIndex(t => parseInt(t, 10) === n) + 1 || 1; return Math.max(1, Math.min(l.length, n - 9)); }
function state(t, bad) { $('state').textContent = t; $('state').classList.toggle('bad', !!bad); }
$('state').onclick = () => { if (mistake) { const m = mistake; openFile(m.file); view('code'); goLine(m.line, m.column); } };

// ---- running it
const machine = $('machine'); let up = false, waiting = null;
function view(v) {
  if (v === 'code' && wide.matches) v = body.dataset.view === 'psion' ? 'psion' : 'form';
  body.dataset.view = v;
  document.querySelectorAll('.views button').forEach(b => b.setAttribute('aria-selected', String(b.dataset.to === v)));
  if (up) machine.contentWindow.postMessage({ psiren: 'pause', on: v !== 'psion' }, location.origin);
  if (v === 'code') scrolled();
}
document.querySelectorAll('.views button').forEach(b => { b.onclick = () => { shutBook_(); view(b.dataset.to); if (b.dataset.to === 'psion' && up) machine.focus(); }; });
wide.addEventListener('change', () => { if (wide.matches && body.dataset.view === 'code') view('form'); });
const made = () => { const p = core._made(), n = core._madeSize(); return core.HEAPU8.slice(p, p + n); };
const HOME = () => inBasic() ? 'BASIC' : 'PASCAL', APPS = 'APPS', appName = () => `${project.name}.APP`;
const bytes_ = p => { const n = core._madeSize(); return core.HEAPU8.slice(p, p + n); };
// What goes in the app: in BASIC the program first, and then its forms and libraries. In Pascal it's the made program, and then what it's made from, in case Psiren's compiler has changed since.
function app() {
  const main = mainFile(), order = [main, ...codes().filter(n => n !== main), ...forms()], data = n => isBas(n) ? lend([project.files[n]], p => bytes_(core._basicMade(p))) : onCard(project.files[n], n);
  const files = [...inBasic() ? [] : [[`${base(main)}.KPP`, made()]], ...order.map(n => [n, data(n)])], icon = dotsOf(iconOf());
  const out = [new TextEncoder().encode(`PSIAPP01${inBasic() ? 'B' : 'P'}`), Uint8Array.of(icon ? 1 : 0, files.length & 255, files.length >> 8)], small = new Uint8Array(ICON * ICON / 4);
  if (icon) icon.forEach((v, i) => { small[i >> 2] |= v << (i & 3) * 2; });
  out.push(small);
  for (const [n, b] of files) { const t = new TextEncoder().encode(n); out.push(Uint8Array.of(t.length), t, Uint8Array.of(b.length, b.length >> 8, b.length >> 16, b.length >>> 24), b); }
  const all_ = new Uint8Array(out.reduce((a, b) => a + b.length, 0)); let at = 0; for (const b of out) { all_.set(b, at); at += b.length; }
  return all_;
}
// What's in one, as [name, bytes], with its icon as text.
function unapp(b, name) {
  const no = () => new Error(`${name} is damaged, or isn't an app`), get = n => { if (at + n > b.length) throw no(); at += n; return b.subarray(at - n, at); }; let at = 0;
  if (said_(get(8)) !== 'PSIAPP01') throw no();
  const [language, has, lo, hi] = get(4), small = get(ICON * ICON / 4), l = [];
  for (let n = lo | hi << 8; n; n--) { const t = said_(get(get(1)[0])), z = get(4); l.push([t, get((z[0] | z[1] << 8 | z[2] << 16 | z[3] << 24) >>> 0).slice()]); }
  const f = l.filter(([n]) => !/\.kpp$/i.test(n)); if (!f.length || !/[PB]/.test(String.fromCharCode(language))) throw no();
  if (has & 1) f.push([`${base(f[0][0])}.icn`, new TextEncoder().encode(textOf(Array.from({ length: ICON * ICON }, (_, i) => small[i >> 2] >> (i & 3) * 2 & 3)))]);
  return f;
}
const said_ = b => new TextDecoder().decode(b);
function run() {
  shutBook_();
  if (!check()) { $('state').click(); return; }
  keep(true);
  const r = { psiren: 'run', path: `${APPS}/${appName()}`, files: [{ folder: APPS, name: appName(), data: app() }] };
  $('none').hidden = true; machine.hidden = false; $('how').textContent = ''; view('psion');
  if (up) machine.contentWindow.postMessage(r, location.origin);
  else { waiting = r; if (!machine.src) machine.src = 'run.html'; }
}
machine.hidden = true;
$('run').onclick = run;
addEventListener('message', e => {
  if (e.origin !== location.origin || e.source !== machine.contentWindow || !e.data) return;
  const m = e.data;
  if (m.psiren === 'ready') {
    up = true; const d = machine.contentDocument, fit = () => { const on = $('keys').getAttribute('aria-pressed') === 'true'; machine.style.aspectRatio = on ? 'auto' : ''; machine.style.height = on ? `${d.getElementById('psion').offsetHeight}px` : ''; };
    new ResizeObserver(fit).observe(d.getElementById('psion')); d.addEventListener('keydown', k => { if (k.key === 'F9') { k.preventDefault(); run(); } });
    if (matchMedia('(pointer: coarse)').matches) $('keys').click();
    if (waiting) { machine.contentWindow.postMessage(waiting, location.origin); waiting = null; }
  } else if (m.psiren === 'failed') $('how').textContent = "It wouldn't start: the Psion's card may be full.";
  else if (m.psiren === 'ended') {
    let [what, file, line, ...why] = m.told.split('\t');
    if (what === 'finished') { $('how').textContent = 'It finished.'; return; }
    if (inBasic()) {
      const where = / in "([^"]+)"$/.exec(why.join(' ')), f = !where ? mainFile() : codes().find(n => same(base(n), where[1].replace(/\.bas$/i, '')));
      why = [why.join(' ').replace(/ in "[^"]+"$/, '')];
      if (!f || +line < 1) { $('how').textContent = `It stopped: ${why[0]}`; state(`Stopped: ${why[0]}`, true); return; }
      file = f; line = lineOf(f, +line);
    }
    $('how').textContent = `It stopped: ${why.join(' ')}`;
    mistake = { file: Object.keys(project.files).find(n => same(n, file)) || mainFile(), line: +line || 1, column: 1, why: why.join(' ') };
    state(`Stopped at ${mistake.file}, line ${mistake.line}: ${mistake.why}`, true); colour();
    if (wide.matches) { openFile(mistake.file); goLine(mistake.line); }
  }
});
$('keys').onclick = () => { const on = $('keys').getAttribute('aria-pressed') !== 'true'; $('keys').setAttribute('aria-pressed', on); if (up) machine.contentWindow.postMessage({ psiren: 'keys', on }, location.origin); };
$('sound').onclick = () => { if (!up) return; machine.contentDocument.getElementById('sound').click(); $('sound').setAttribute('aria-pressed', String($('sound').getAttribute('aria-pressed') !== 'true')); };

// ---- asking
function box(title, ...kids) { const d = $('ask'); d.replaceChildren(make('h2', { text: title }), make('div', { class: 'in' }, ...kids)); d.returnValue = ''; d.showModal(); return new Promise(ok => { d.onclose = () => ok(d.returnValue); }); }
const shut = v => $('ask').close(v);
$('ask').addEventListener('click', e => { if (e.target === $('ask')) shut(''); });
const ask = async (title, about, does) => await box(title, make('p', { text: about }), make('div', { class: 'yes' }, make('button', { text: does, onclick: () => shut('y') }), make('button', { text: 'Not now', autofocus: true, onclick: () => shut('') }))) === 'y';
const tell = (title, about) => box(title, make('p', { text: about }), make('div', { class: 'yes' }, make('button', { text: 'OK', autofocus: true, onclick: () => shut('') })));
async function askName(title, about, was) {
  const i = make('input', { value: was, 'aria-label': 'Name', maxlength: 24, autofocus: true, spellcheck: 'false', autocapitalize: 'off' }), w = make('p', { role: 'status' });
  const go = () => { const v = i.value.trim().replace(/\s+/g, ''); if (isName(v)) shut(v); else { w.textContent = 'Letters, numbers and _, beginning with a letter.'; i.focus(); } };
  i.onkeydown = e => { if (e.key === 'Enter') { e.preventDefault(); go(); } }; setTimeout(() => i.select());
  return box(title, make('p', { text: about }), i, w, make('div', { class: 'yes' }, make('button', { text: 'OK', onclick: go }), make('button', { text: 'Cancel', onclick: () => shut('') })));
}

// ---- projects
const STARTB = n => ({ [`${n}.bas`]: `REM > ${n}\nLIBRARY "FORMS"\nPROCform("${n}.frm")\nPROCrun(Main%)\nEND\n`, [`${n}.frm`]: `Form Main\n  Text=${n}\n` });
const START = n => ({ [`${n}.pas`]: `program ${n};\nuses Forms;\n{$R ${n}.frm}\n\nbegin\n  Main.Run\nend.\n`, [`${n}.frm`]: `Form Main\n  Text=${n}\n` });
const free = n => { const p = all(); let k = n, i = 2; while (Object.keys(p).some(x => same(x, k))) k = n + i++; return k; };
const inExample = n => { const l = EXAMPLES.filter(([f]) => same(base(f), n)); return Object.fromEntries(l); };
async function menu() {
  keep(true);
  let then = null;                                       // once this has gone
  const p = all(), item = (t, small, f) => make('button', { onclick: () => { then = f; shut(''); } }, t, small ? make('small', { text: small }) : null);
  const mine = Object.entries(p).sort((a, b) => b[1].when - a[1].when);
  await box('Projects',
    make('h3', { text: 'This one' }), make('div', { class: 'list' }, item('Send it to the Psion', link ? 'By its cable or WiFi' : 'With Psiren Link', send), item('Change its name', '', renameProject), make('button', { class: 'pic', onclick: () => { then = drawIcon; shut(''); } }, make('span', {}, iconOf() ? 'Change its icon' : 'Draw an icon for it', make('small', { text: 'It\'s shown beside the app in Programs on the Psion' })), picture(dotsOf(iconOf()))), item(`Save it to this ${here()}`, 'A zip of ordinary files, to keep or to give to someone', save), item('Get the finished app', `All in one file, ${appName()}, to put on a Psion or give to someone`, finished)),
    make('h3', { text: 'Start' }), make('div', { class: 'list' }, item('New app in Pascal', 'With a form to put things on', () => begin(true)), item('New app in BASIC', 'The same, with its code in BBC BASIC', () => begin(true, true)), item('New program without a form', 'In Pascal, for text or your own drawing', () => begin(false)), item('New BASIC program without a form', 'The same in BBC BASIC', () => begin(false, true)), item(`Open from this ${here()}\u2026`, 'An app, a .zip, or .pas or .bas and .frm files together', () => $('pick').click()), link ? item('Open from the Psion\u2026', psion.connected ? 'Any app or program on its card' : 'When it\'s connected', bring) : null),
    make('h3', { text: 'Examples' }), make('div', { class: 'list' }, ...[...new Set(EXAMPLES.map(([f]) => base(f)))].map(n => item(n, { Shopping: 'A list that\'s kept on the card', Bill: 'Buttons, choices and drawing', Taps: 'Follows the pen', Curves: 'Drawing on the whole screen', Tea: 'In BASIC: a timer, and a bar that fills', Dice: 'In BASIC: its own graphics, in a PaintBox' }[n], () => { const f = p[n]; load(n, f ? f.files : inExample(n), f); keep(true); }))),
    mine.length > 1 ? make('h3', { text: 'Yours' }) : null, mine.length > 1 ? make('div', { class: 'list' }, ...mine.filter(([n]) => n !== project.name).map(([n, v]) => make('div', { class: 'two' }, item(n, new Date(v.when).toLocaleDateString('en-GB', { day: 'numeric', month: 'long' }), () => { load(n, v.files, v); keep(true); }), make('button', { text: 'Remove', 'aria-label': `Remove ${n}`, onclick: () => { then = async () => { if (await ask(`Remove ${n}?`, `It goes from ${link ? 'Psiren Link' : 'this browser'}, and can't be brought back.`, 'Remove it')) dropProject(n); menu(); }; shut(''); } })))) : null,
    make('div', { class: 'yes' }, make('button', { text: 'Close', onclick: () => shut('') })));
  if (then) await then();
}
$('project').onclick = menu;
async function begin(app, bas) {
  const n = await askName(app ? 'New app' : 'New program', 'What should it be called?', free('MyApp')); if (!n) return;
  const k = free(n); load(k, bas ? app ? STARTB(k) : { [`${k}.bas`]: `REM > ${k}\nPRINT "Hello"\nEND\n` } : app ? START(k) : { [`${k}.pas`]: `program ${k};\n\nbegin\n  Writeln('Hello')\nend.\n` }); keep(true); view(app ? 'form' : 'code');
}
async function renameProject() {
  const was = project.name, n = await askName('Change its name', 'What should it be called?', was); if (!n || n === was) return;
  if (!same(n, was) && free(n) !== n) { tell("That name's taken", `You already have a project called ${n}.`); return; }
  keep(true);
  const f = {}; for (const [k, t] of Object.entries(project.files)) f[same(base(k), was) ? n + k.slice(was.length) : k] = isForm(k) ? t : isBas(k) ? t.replace(new RegExp(`(PROCform\\(")${was}((?:\\.frm)?")`, 'gi'), `$1${n}$2`).replace(new RegExp(`^(\\s*REM\\s*>\\s*)${was}\\b`, 'i'), `$1${n}`) : t.replace(new RegExp(`(\\{\\$R\\s+)${was}(\\.frm)`, 'gi'), `$1${n}$2`).replace(new RegExp(`^(\\s*program\\s+)${was}\\b`, 'i'), `$1${n}`);
  dropProject(was);
  load(n, f); keep(true);
}

// ---- the app's icon: 24 by 24 dots in the Psion's four shades, kept in the project as text
const SHADES = ['#99aa88', '#6e7b61', '#333a2e', '#101410'], SHADE_NAMES = ['Paper', 'Light grey', 'Dark grey', 'Black'];
function iconOf() { const n = Object.keys(project.files).find(isIcon); return n ? project.files[n] : ''; }
function dotsOf(t) {
  const d = Array(ICON * ICON).fill(0); let any = false;
  t.split('\n').filter(l => l.trim()).slice(0, ICON).forEach((l, y) => [...l.trim()].slice(0, ICON).forEach((c, x) => { const v = Math.max(0, '.-+#'.indexOf(c)); d[y * ICON + x] = v; any = any || v > 0; }));
  return any ? d : null;
}
function textOf(d) { let s = ''; for (let y = 0; y < ICON; y++) s += `${d.slice(y * ICON, y * ICON + ICON).map(v => '.-+#'[v]).join('')}\n`; return s; }
function paint(c, d, k = 1, dark) { const g = c.getContext('2d'); d.forEach((v, i) => { g.fillStyle = SHADES[dark ? 3 - v : v]; g.fillRect(i % ICON * k, Math.floor(i / ICON) * k, k, k); }); }
function picture(d, dark) { if (!d) return null; const c = make('canvas', { width: ICON, height: ICON, class: 'icon', 'aria-hidden': 'true' }); paint(c, d, 1, dark); return c; }
function badge() { const c = picture(dotsOf(iconOf())); $('badge').replaceChildren(...c ? [c] : []); }
async function drawIcon() {
  let d = dotsOf(iconOf()) || Array(ICON * ICON).fill(0), shade = 3, tool = 'pen', at = -1, X = 11, Y = 11, seen = false; const was = [], K = 12;
  const c = make('canvas', { width: ICON * K, height: ICON * K, class: 'dots', tabindex: '0', role: 'application', 'aria-label': 'The icon, 24 dots each way. The arrow keys move, and Space fills in a dot.' }), g = c.getContext('2d');
  const small = make('canvas', { width: ICON, height: ICON, class: 'icon' }), picked = make('canvas', { width: ICON, height: ICON, class: 'icon' }), where = make('p', { role: 'status', class: 'unseen' });
  const undo = make('button', { text: 'Undo', onclick: () => { d = was.pop() || d; show(); } });
  const show = () => {
    paint(c, d, K); g.fillStyle = '#6e7b6155';
    for (let i = 1; i < ICON; i++) { g.fillRect(i * K, 0, 1, ICON * K); g.fillRect(0, i * K, ICON * K, 1); }
    g.fillStyle = '#101410aa'; g.fillRect(ICON / 2 * K, 0, 1, ICON * K); g.fillRect(0, ICON / 2 * K, ICON * K, 1);
    if (seen) { g.strokeStyle = '#e86a2c'; g.lineWidth = 2; g.strokeRect(X * K + 1, Y * K + 1, K - 2, K - 2); }
    paint(small, d); paint(picked, d, 1, true); undo.disabled = !was.length;
  };
  const change = f => { was.push([...d]); if (was.length > 100) was.shift(); f(); show(); };
  const put = (x, y) => { if (x >= 0 && y >= 0 && x < ICON && y < ICON) d[y * ICON + x] = shade; };
  const line = (a, b) => { const x = a % ICON, y = Math.floor(a / ICON), u = b % ICON, v = Math.floor(b / ICON), n = Math.max(Math.abs(u - x), Math.abs(v - y), 1); for (let i = 0; i <= n; i++) put(Math.round(x + (u - x) * i / n), Math.round(y + (v - y) * i / n)); };
  const flood = i => { const old = d[i], l = [i]; if (old === shade) return; while (l.length) { const j = l.pop(), x = j % ICON; if (d[j] !== old) continue; d[j] = shade; if (x) l.push(j - 1); if (x < ICON - 1) l.push(j + 1); if (j >= ICON) l.push(j - ICON); if (j < ICON * (ICON - 1)) l.push(j + ICON); } };
  const dot = e => { const r = c.getBoundingClientRect(), n = v => Math.max(0, Math.min(ICON - 1, Math.floor(v * ICON))); return n((e.clientY - r.top) / r.height) * ICON + n((e.clientX - r.left) / r.width); };
  c.onpointerdown = e => { if (e.button) return; e.preventDefault(); c.focus({ preventScroll: true }); seen = false; at = dot(e); if (tool === 'fill') { change(() => flood(at)); at = -1; return; } c.setPointerCapture(e.pointerId); change(() => line(at, at)); };
  c.onpointermove = e => { if (at < 0) return; const to = dot(e); if (to !== at) { line(at, to); at = to; show(); } };
  c.onpointerup = c.onpointercancel = () => { at = -1; };
  c.onkeydown = e => {
    const m = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[e.key];
    if (m) { X = Math.max(0, Math.min(ICON - 1, X + m[0])); Y = Math.max(0, Math.min(ICON - 1, Y + m[1])); }
    else if (e.key === ' ') change(() => tool === 'fill' ? flood(Y * ICON + X) : put(X, Y));
    else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'z') undo.click(); else return;
    e.preventDefault(); seen = true; where.textContent = `${X + 1} across, ${Y + 1} down: ${SHADE_NAMES[d[Y * ICON + X]].toLowerCase()}`; show();
  };
  const choice = (list, now, pick) => { const l = list.map(([v, t, colour]) => make('button', { text: colour ? '' : t, title: t, 'aria-label': t, 'aria-pressed': String(v === now), onclick: () => { l.forEach(b => b.setAttribute('aria-pressed', String(b === l[list.findIndex(([x]) => x === v)]))); pick(v); } })); list.forEach(([, , colour], i) => { if (colour) l[i].style.background = colour; }); return l; };
  const move = (x, y) => change(() => { const o = [...d]; d = o.map((_, i) => o[(Math.floor(i / ICON) - y + ICON) % ICON * ICON + (i % ICON - x + ICON) % ICON]); });
  // From a picture: made small, and its darks and lights spread over the four shades.
  const from = make('input', { type: 'file', accept: 'image/*', hidden: true, onchange: async () => {
    const f = from.files[0]; from.value = ''; if (!f) return;
    try {
      const b = await createImageBitmap(f), k = document.createElement('canvas'); let n = ICON * 8; k.width = k.height = n; const q = k.getContext('2d', { willReadFrequently: true });
      const z = Math.min(n / b.width, n / b.height), w = b.width * z, h = b.height * z; q.imageSmoothingQuality = 'high'; q.drawImage(b, (n - w) / 2, (n - h) / 2, w, h);
      // Round it there's what's in its corner, or paper if that's clear.
      const [R, G, B, A] = q.getImageData(Math.ceil((n - w) / 2) + 1, Math.ceil((n - h) / 2) + 1, 1, 1).data; q.globalCompositeOperation = 'destination-over'; q.fillStyle = A > 200 ? `rgb(${R},${G},${B})` : '#fff'; q.fillRect(0, 0, n, n);
      const p = q.getImageData(0, 0, n, n).data, l = Array(ICON * ICON).fill(0); for (let i = 0; i < n * n; i++) l[Math.floor(i / n / 8) * ICON + Math.floor(i % n / 8)] += (p[i * 4] * .3 + p[i * 4 + 1] * .59 + p[i * 4 + 2] * .11) / 64;
      const lo = Math.min(...l), hi = Math.max(...l), wide_ = Math.max(hi - lo, 1); change(() => { d = l.map(v => 3 - Math.min(3, Math.floor((v - lo) / wide_ * 4))); });
    } catch { where.className = ''; where.textContent = "That picture can't be read."; }
  } });
  show();
  const kept = await box('The app\'s icon', make('div', { class: 'drawing' }, c, make('div', { class: 'with' },
    make('div', { class: 'shades', role: 'group', 'aria-label': 'Shade' }, ...choice(SHADE_NAMES.map((t, i) => [i, t, SHADES[i]]), 3, v => { shade = v; })),
    make('div', { class: 'tools', role: 'group', 'aria-label': 'Tool' }, ...choice([['pen', 'Pen'], ['fill', 'Fill']], 'pen', v => { tool = v; })),
    make('div', { class: 'tools' }, undo, make('button', { text: 'Clear', onclick: () => change(() => d.fill(0)) })),
    make('div', { class: 'tools', role: 'group', 'aria-label': 'Move it all' }, ...[['\u2190', 'left', -1, 0], ['\u2191', 'up', 0, -1], ['\u2193', 'down', 0, 1], ['\u2192', 'right', 1, 0]].map(([t, n, x, y]) => make('button', { text: t, 'aria-label': `Move it ${n}`, title: `Move it ${n}`, onclick: () => move(x, y) }))),
    make('button', { text: 'Use a picture\u2026', onclick: () => from.click() }),
    make('div', { class: 'seen' }, small, picked, make('small', { text: 'As it is on the Psion, and when it\'s chosen' })))), where, from,
    make('div', { class: 'yes' }, make('button', { text: 'Keep it', onclick: () => shut('y') }), make('button', { text: 'Cancel', onclick: () => shut('') })));
  if (kept !== 'y') return;
  const t = d.some(v => v) ? textOf(d) : ''; if (t === iconOf()) return;
  before(); const f = Object.keys(project.files).find(isIcon); if (f) delete project.files[f]; if (t) project.files[`${project.name}.icn`] = t;
  badge(); changed();
}

// ---- files. They're saved as they go on the Psion's card, in a zip with nothing squashed
const here = () => psion.phone ? 'phone' : !link && touch.matches && !matchMedia('(any-pointer: fine)').matches ? 'device' : 'computer';
const down = async (data, name) => {
  if (link) { try { const n = await api(`keepfile?name=${encodeURIComponent(name)}`, new Blob([data]), 'PUT'); tell('Saved', `It's in ${psion.saves || 'Downloads'}, as ${n}.`); } catch (e) { tell("It couldn't be saved", e.message); } return; }
  const u = URL.createObjectURL(new Blob([data], { type: 'application/octet-stream' })); make('a', { href: u, download: name }).click(); setTimeout(() => URL.revokeObjectURL(u), 60000); };
const CRC = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ n >>> 1 : n >>> 1; return n; });
const crc = b => { let c = ~0; for (const x of b) c = CRC[(c ^ x) & 255] ^ c >>> 8; return ~c >>> 0; };
const onCard = (t, name) => { if (isBas(name || '')) return lend([t], p => bytes_(core._basicPlain(p))); const p = lend([t], q => core._narrow(q)), n = core._madeSize(); return core.HEAPU8.slice(p, p + n); };
function zip(files) {
  const out = [], list = []; let at = 0; const d = new Date(), time = d.getHours() << 11 | d.getMinutes() << 5 | d.getSeconds() >> 1, date = (d.getFullYear() - 1980) << 9 | (d.getMonth() + 1) << 5 | d.getDate();
  const bytes = l => { const b = new Uint8Array(l.reduce((a, [n]) => a + n, 0)), v = new DataView(b.buffer); let i = 0; for (const [n, x] of l) { n === 2 ? v.setUint16(i, x, true) : v.setUint32(i, x, true); i += n; } return b; };
  for (const [name, b] of files) {
    const n = new TextEncoder().encode(name), same_ = [[2, 20], [2, 0x800], [2, 0], [2, time], [2, date], [4, crc(b)], [4, b.length], [4, b.length], [2, n.length], [2, 0]], h = bytes([[4, 0x04034B50], ...same_]);
    list.push(bytes([[4, 0x02014B50], [2, 20], ...same_, [2, 0], [2, 0], [2, 0], [4, 0], [4, at]]), n); out.push(h, n, b); at += h.length + n.length + b.length;
  }
  const long = list.reduce((a, b) => a + b.length, 0);
  return new Blob([...out, ...list, bytes([[4, 0x06054B50], [2, 0], [2, 0], [2, files.length], [2, files.length], [4, long], [4, at], [2, 0]])]);
}
async function unzip(b) {
  const v = new DataView(b.buffer, b.byteOffset, b.length), l = []; let e = b.length - 22; while (e >= 0 && v.getUint32(e, true) !== 0x06054B50) e--;
  if (e < 0) throw new Error("This zip can't be read");
  for (let i = v.getUint32(e + 16, true), n = v.getUint16(e + 10, true); n--;) {
    const how = v.getUint16(i + 10, true), big = v.getUint32(i + 20, true), nl = v.getUint16(i + 28, true), at = v.getUint32(i + 42, true), name = new TextDecoder().decode(b.subarray(i + 46, i + 46 + nl)), from = at + 30 + v.getUint16(at + 26, true) + v.getUint16(at + 28, true), d = b.slice(from, from + big);
    if (!name.endsWith('/') && v.getUint32(i + 24, true) < 4 << 20) l.push([name.split('/').pop(), how ? new Uint8Array(await new Response(new Blob([d]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer()) : d]);
    i += 46 + nl + v.getUint16(i + 30, true) + v.getUint16(i + 32, true);
  }
  return l;
}
const save = () => down(zip(Object.entries(project.files).map(([n, t]) => [n, onCard(t, n)])), `${project.name}.zip`);
function finished() { if (!check()) { tell("There's a mistake in it", $('state').textContent); return; } down(app(), appName()); }
function unbasic(b) { const p = core._room(b.length || 1); core.HEAPU8.set(b, p); try { return said(core._basicText(p, b.length)).replace(/\n+$/, '\n'); } finally { core._done(p); } }
function widened(b, name) { if (isBas(name || '')) return unbasic(b); b = b.filter(x => x); const p = core._room(b.length + 1); core.HEAPU8.set(b, p); core.HEAPU8[p + b.length] = 0; try { return said(core._widen(p)); } finally { core._done(p); } }
const inside = async (name, b) => /\.zip$/i.test(name) ? (await Promise.all((await unzip(b)).map(([n, d]) => /\.app$/i.test(n) ? unapp(d, n) : [[n, d]]))).flat() : /\.app$/i.test(name) ? unapp(b, name) : [[name, b]];
async function open(list) {
  const f = {};
  try { for (const x of list) { const b = new Uint8Array(await x.arrayBuffer()); for (const [n, d] of await inside(x.name, b)) if (/\.(pas|frm|inc|bas|icn)$/i.test(n)) f[n] = widened(d, n); } } catch (e) { tell("It can't be opened", `${e.message || e}.`); return; }
  await took(f);
}
// What a BASIC program asks for: its forms, and its libraries.
const asks = s => [...[...s.matchAll(/PROCform\(\s*"([^"]+)"/g)].map(m => `${m[1].replace(/\.frm$/i, '')}.frm`), ...[...s.matchAll(/\bLIBRARY\s*"([^"]+)"/g)].filter(m => !/^forms(\.bas)?$/i.test(m[1])).map(m => `${m[1].replace(/\.bas$/i, '')}.bas`)];
// Files that have come from somewhere, as a project. sent: what they're like on the Psion, if that's where.
const sameFiles = (a, b) => Object.keys(a).length === Object.keys(b).length && Object.keys(a).every(n => a[n] === b[n]);
async function took(f, main, sent) {
  const c = Object.keys(f).filter(n => !isForm(n) && !isIcon(n)); main = main || c.find(n => isBas(n) && /\bPROCform\(/.test(f[n])) || c.find(n => !isBas(n) && /\bprogram\b/i.test(quiet(f[n]).slice(0, 2000))) || c[0];
  if (!main) { tell('There\'s no program there', 'Choose an app or a .zip from here, or a .pas or .bas file with any .frm files that go with it.'); return; }
  const lacks = isBas(main) ? asks(f[main]).filter(n => isForm(n) && !Object.keys(f).some(k => same(k, n))).map(base) : [...f[main].matchAll(/\{\$R\s+([\w*]+)\.frm\s*\}/gi)].map(m => m[1] === '*' ? base(main) : m[1]).filter(n => !Object.keys(f).some(k => same(k, `${n}.frm`)));
  const old = all(), n = base(main).replace(/\W/g, ''), k = Object.keys(old).find(x => same(x, n));
  const name = k && !sameFiles(old[k].files, f) ? (await ask(`You already have ${k}`, 'Put this in place of it? If not, it opens beside it.', 'In place of it') ? k : free(n)) : k || n || 'Opened';
  load(name, f, { sent }); keep(true); view(formName ? 'form' : 'code');
  if (lacks.length) tell('Its form is missing', `Open it again, and choose ${lacks.map(x => `${x}.frm`).join(' and ')} as well as the program.`);
}
$('pick').onchange = async () => { const l = [...$('pick').files]; $('pick').value = ''; if (l.length) await open(l); };
addEventListener('dragover', e => { if ([...e.dataTransfer.types].includes('Files')) e.preventDefault(); });
addEventListener('drop', e => { if (e.dataTransfer.files.length) { e.preventDefault(); open([...e.dataTransfer.files]); } });

// ---- to the Psion and back, by way of Psiren Link
let psion = { connected: false };
async function watchLink() {
  for (let seen = -1; ;) {
    try {
      const s = await api(`state?seen=${seen}`, null, 'GET'); seen = s.seen;
      psion = { connected: s.connected, name: ((s.psions || []).find(p => p.ID === s.here) || {}).Name || 'the Psion', phone: s.phone, saves: s.saves, job: s.job };
    } catch { psion = { ...psion, connected: false }; await new Promise(ok => setTimeout(ok, 2000)); }
    $('send').title = psion.connected ? `Send it to ${psion.name}` : 'Send it to the Psion';
    dispatchEvent(new Event('psion'));
  }
}
async function onPsion(ON = HOME()) {                                 // what's in its folder, which is made if it isn't there
  if (!(await api('list?path=', null, 'GET')).some(e => e.folder && same(e.name, ON))) { await api('folder', { path: ON }); return []; }
  return (await api(`list?path=${ON}`, null, 'GET')).filter(e => !e.folder);
}
const mark = e => `${e.size} ${e.when}`, named = l => l.length > 1 ? `${l.slice(0, -1).join(', ')} and ${l[l.length - 1]}` : l[0];
let withFiles = false;
async function send() {
  if (!check()) { await tell("There's a mistake in it", $('state').textContent); return; }
  if (!link) {
    await box('Send it to the Psion', make('p', { text: 'Psiren Link has Studio in it too. From there, an app goes straight to the Psion by its cable or WiFi, and starts.' }),
      make('p', { text: 'To take this one there, choose Get the finished app in Projects, and open it from Projects in Link. Or copy it to APPS on the Psion\'s card, and add it to Programs with the Menu key there.' }),
      make('div', { class: 'yes' }, make('button', { text: 'About Psiren Link', onclick: () => { keep(true); location.href = 'link.html'; } }), make('button', { text: 'Close', onclick: () => shut('') })));
    return;
  }
  keep(true);
  const how = make('p', { role: 'status' }), files = make('input', { type: 'checkbox', checked: withFiles, onchange: () => { withFiles = files.checked; } });
  const start = make('button', { text: 'Send and start it' }), only = make('button', { text: 'Just send it' });
  let going = false, sure = false, wrong = '';
  const show = () => {
    start.disabled = only.disabled = going || !psion.connected;
    how.textContent = going ? psion.job && psion.job.size ? `Sending ${psion.job.name}: ${Math.round(psion.job.done / psion.job.size * 100)}%` : 'Sending it\u2026' : wrong || (psion.connected ? `Ready to go to ${psion.name}.` : 'No Psion\'s connected. Tap Link on its home screen. If it\'s new to this, go back to Link\'s own window to join them first.');
  };
  const go = async starts => {
    going = true; wrong = ''; show();
    try { const end = await sending(starts, sure); shut(''); setTimeout(() => hint(end)); return; }
    catch (e) { wrong = e.message; if (e.sure) { sure = true; start.textContent = 'Replace and start'; only.textContent = 'Just replace'; } }
    going = false; show();
  };
  start.onclick = () => go(true); only.onclick = () => go(false);
  addEventListener('psion', show); show();
  await box('Send it to the Psion', how, make('label', { class: 'tick' }, files, `Its separate files too, in ${HOME()}, to change on the Psion itself`), make('div', { class: 'yes' }, start, only, make('button', { text: 'Close', onclick: () => shut('') })));
  removeEventListener('psion', show);
}
async function sending(starts, sure) {
  const own = `${APPS}/${appName()}`, l = [[own, app()], ...withFiles ? Object.entries(project.files).map(([n, t]) => [`${HOME()}/${n}`, isBas(n) ? lend([t], p => bytes_(core._basicMade(p))) : onCard(t, n)]) : []];
  const look = async () => [...(await onPsion(APPS)).map(e => ({ ...e, path: `${APPS}/${e.name}` })), ...withFiles ? (await onPsion()).map(e => ({ ...e, path: `${HOME()}/${e.name}` })) : []];
  // Something of that name that isn't as it was left: it may have been changed on the Psion, or be something else altogether.
  const there = await look(), strange = l.map(([n]) => there.find(e => same(e.path, n))).filter(e => e && project.sent[e.path.toLowerCase()] !== mark(e)).map(e => e.name);
  if (strange.length && !sure) throw Object.assign(new Error(`${named(strange)} ${strange.length > 1 ? 'are' : 'is'} on the Psion already, and may have been changed there. Put ${strange.length > 1 ? 'these in their' : 'this in its'} place?`), { sure: true });
  const when = Date.now();
  for (const [n, b] of l) await api(`put?path=${encodeURIComponent(n)}&when=${when}${n === l[l.length - 1][0] ? '&last=1' : ''}`, new Blob([b]), 'PUT');
  for (const e of await look()) if (l.some(([n]) => same(n, e.path))) project.sent[e.path.toLowerCase()] = mark(e);
  keep(true);
  const x = { kind: 'APP', name: project.name, path: own };
  try { await api('shortcut', x); } catch (e) { if (!/too old|isn't there/i.test(e.message)) throw e; return `It's in ${APPS} on the Psion, but needs the newest Psiren there to run`; }
  if (starts) await api('start', x);
  return starts ? `It's started on ${psion.name}, and it's in Programs there` : `It's in Programs on ${psion.name}`;
}
async function bring() {
  if (!psion.connected) { await tell("No Psion's connected", 'Tap Link on its home screen, and try again.'); return; }
  const all_ = {}; try { for (const w of [APPS, 'PASCAL', 'BASIC']) all_[w] = await onPsion(w); } catch (e) { await tell("Its card can't be read", e.message); return; }
  const l = Object.entries(all_).flatMap(([on, f]) => f.filter(e => (on === APPS ? /\.app$/i : on === 'BASIC' ? /\.bas$/i : /\.pas$/i).test(e.name)).map(e => ({ ...e, on }))).sort((a, b) => a.name.localeCompare(b.name));
  if (!l.length) { await tell("There's nothing there", 'There are no programs in APPS, PASCAL or BASIC on the Psion.'); return; }
  let pick = null;
  await box('Open from the Psion', make('div', { class: 'list' }, ...l.map(e => make('button', { onclick: () => { pick = e; shut(''); } }, base(e.name), make('small', { text: e.on === APPS ? 'An app' : `${e.on === 'BASIC' ? 'BASIC' : 'Pascal'}${all_[e.on].some(x => same(x.name, `${base(e.name)}.frm`)) ? ', with a form' : ''}` })))), make('div', { class: 'yes' }, make('button', { text: 'Close', onclick: () => shut('') })));
  if (!pick) return;
  const ON = pick.on, there = all_[ON];
  try {                                                  // it, and whatever it asks for
    const f = {}, sent = {}, want = [pick.name], fetch_ = async e => { const r = await fetch(`/api/get?path=${encodeURIComponent(`${ON}/${e.name}`)}`); if (!r.ok) throw new Error((await r.json()).error); const b = new Uint8Array(await r.arrayBuffer()); if (b.length !== e.size) throw new Error(`${e.name} didn't all come`); return b; };
    if (ON === APPS) { for (const [n, d] of unapp(await fetch_(pick), pick.name)) f[n] = widened(d, n); await took(f, Object.keys(f)[0], { [`${APPS}/${pick.name}`.toLowerCase()]: mark(pick) }); return; }
    while (want.length) {
      const n = want.shift(), e = there.find(x => same(x.name, n)); if (!e || e.name in f) continue;
      const b = await fetch_(e);
      const s = f[e.name] = widened(b, e.name); sent[`${ON}/${e.name}`.toLowerCase()] = mark(e);
      if (isForm(e.name)) continue;
      if (isBas(e.name)) { want.push(...asks(s)); continue; }
      for (const m of s.matchAll(/\{\$R\s+([\w*]+)\.frm\s*\}/gi)) want.push(`${m[1] === '*' ? base(e.name) : m[1]}.frm`);
      for (const m of s.matchAll(/\{\$I\s+([\w.]+)\s*\}/gi)) want.push(m[1].includes('.') ? m[1] : `${m[1]}.pas`);
      for (const m of quiet(s).matchAll(/\buses\b([^;]*);/gi)) want.push(...m[1].split(',').map(u => `${u.trim()}.pas`));
    }
    const i = there.find(e => same(e.name, `${base(pick.name)}.icn`)); if (i) f[i.name] = widened(await fetch_(i), i.name);
    await took(f, pick.name, sent);
  } catch (e) { await tell("It didn't come", e.message); }
}
$('send').onclick = send;

// ---- the handbook: handbook.js has what's in it, and how it's written
const BOOK = (() => {
  const pages = [], all_ = HANDBOOK.split('\n').filter(l => l); let chapter = '', page = null, lang = '', whole = '';
  for (const [i, l] of all_.entries()) {
    // Just before a page it's for that one and those after it. Inside one it's only for some of it.
    if (/^\[(pascal|basic|all)\]$/.test(l)) { lang = l === '[all]' ? '' : l.slice(1, -1); if (/^[#=] /.test(all_[i + 1] || '')) whole = lang; if (page) page.fresh = true; continue; }
    if (l.startsWith('# ')) { chapter = l.slice(2); page = null; lang = whole = ''; continue; }
    if (l.startsWith('= ')) { lang = whole; const [title, keys = ''] = l.slice(2).split(' | '); pages.push(page = { chapter, title, keys, lang, l: [] }); continue; }
    if (!page) continue;
    const t = l.startsWith('    ') ? 'code' : l.startsWith(':: ') ? 'cmd' : l.startsWith('- ') ? 'li' : 'p', last = page.l[page.l.length - 1];
    const x = t === 'code' ? l.slice(4) : t === 'cmd' ? l.slice(3).split(' | ') : t === 'li' ? l.slice(2) : l;
    if (t !== 'p' && last && last.t === t && last.lang === lang && !page.fresh) last.x.push(x); else page.l.push({ t, lang, x: [x] });
    page.fresh = false;
  }
  return pages;
})();
const bookIn = l => BOOK.filter(p => !p.lang || p.lang === l), fits = (x, l) => !x.lang || x.lang === l;
const wordsOf = c => c.split(/[^\w$%#]+/).filter(Boolean);
let tongue = 'pascal', trail = [];                       // the places that Back goes to
const pagesEl = $('pages');
const rich = s => { const out = []; s.split(/\*([^*\s][^*]*)\*/).forEach((t, i) => { if (!(i & 1)) { out.push(t); return; } const p = bookIn(tongue).find(p => same(p.title, t)); out.push(p ? make('a', { role: 'link', tabindex: 0, text: t, onclick: () => turnTo({ page: p }), onkeydown: e => { if (e.key === 'Enter') turnTo({ page: p }); } }) : make('b', { text: t })); }); return out; };
async function copyText(t, b) {
  try { await navigator.clipboard.writeText(t); } catch { const x = body.appendChild(make('textarea', {})); x.value = t; x.select(); document.execCommand('copy'); x.remove(); }
  b.textContent = 'Copied'; setTimeout(() => { b.textContent = 'Copy'; }, 1500);
}
function drawBook() {
  const at = trail[trail.length - 1] || {}, l = [];
  $('book').querySelectorAll('.tongue button').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.in === tongue)));
  $('bookBack').disabled = trail.length < 2;
  if (at.page) {
    const p = at.page; let first = null;
    l.push(make('h2', { text: p.title }));
    for (const x of p.l) {
      if (!fits(x, tongue)) continue;
      if (x.t === 'p') l.push(make('p', {}, ...rich(x.x[0])));
      else if (x.t === 'li') l.push(make('ul', {}, ...x.x.map(s => make('li', {}, ...rich(s)))));
      else if (x.t === 'cmd') l.push(make('dl', {}, ...x.x.map(([c, d]) => { const e = make('div', { class: at.cmd === c ? 'here' : '' }, make('dt', { text: c }), make('dd', {}, ...rich(d || ''))); if (at.cmd === c) first = e; return e; })));
      else { const s = x.x.join('\n'), pre = make('pre', {}); pre.innerHTML = tinted(s, x.lang === 'basic' ? 'x.bas' : 'x.pas'); const b = make('button', { text: 'Copy', onclick: () => copyText(s + '\n', b) }); l.push(make('figure', {}, pre, b)); }
    }
    const all_ = bookIn(tongue), n = all_[all_.indexOf(p) + 1]; if (n) l.push(make('h3', { text: 'Next' }), make('div', { class: 'list' }, make('button', { text: n.title, onclick: () => turnTo({ page: n }) })));
    pagesEl.replaceChildren(...l); if (first) first.scrollIntoView({ block: 'center' }); else pagesEl.scrollTop = 0;
    return;
  }
  if (at.find) {
    const found = lookUp(at.find);
    l.push(...found.length ? [make('div', { class: 'list' }, ...found.map(f => make('button', { onclick: () => turnTo(f) }, make('b', { text: f.cmd || f.page.title }), make('small', { text: f.cmd ? `${f.about.replace(/\*/g, '')} (${f.page.title})` : f.page.chapter }))))] : [make('p', { text: `There's nothing about \u201c${at.find}\u201d${bookFinds(at.find) ? ` in ${tongue === 'pascal' ? 'Pascal' : 'BASIC'}. The other language has it` : ''}.` })]);
  } else for (const c of new Set(bookIn(tongue).map(p => p.chapter))) l.push(make('h3', { text: c }), make('div', { class: 'list' }, ...bookIn(tongue).filter(p => p.chapter === c).map(p => make('button', { text: p.title, onclick: () => turnTo({ page: p }) }))));
  pagesEl.replaceChildren(...l); pagesEl.scrollTop = 0;
}
// The likeliest first: a command by its own name, then what begins with it, then pages, then anywhere.
function lookUp(what, l = tongue) {
  const w = what.trim().toLowerCase().replace(/^\*|%$/g, ''), out = []; if (!w) return out;
  const parts = w.split(/\s+/);
  for (const p of bookIn(l)) {
    const t = p.title.toLowerCase(), k = ` ${p.keys} `;
    let n = t === w ? 1 : k.includes(` ${w} `) ? 3 : t.includes(w) ? 4 : k.includes(` ${w}`) ? 5 : parts.length > 1 && parts.every(x => t.includes(x) || k.includes(` ${x}`)) ? 6 : 0;
    if (!n && p.l.some(x => fits(x, l) && x.t !== 'code' && x.x.flat().join(' ').toLowerCase().includes(w))) n = 9;
    if (n) out.push({ page: p, n });
    for (const x of p.l) if (x.t === 'cmd' && fits(x, l)) for (const [c, d = ''] of x.x) {
      const names = wordsOf(c.toLowerCase()), bare__ = names.map(x => x.replace(/^(proc|fn)|[$%]$/g, ''));
      const m = names.includes(w) || bare__.includes(w) ? names[0] === w || bare__[0] === w ? 0 : 2 : names.some(x => x.startsWith(w)) || bare__.some(x => x.startsWith(w)) ? 5.5 : c.toLowerCase().includes(w) || d.toLowerCase().includes(w) ? 8 : 0;
      if (m || names[0] === w || bare__[0] === w) out.push({ page: p, cmd: c, about: d, n: m });
    }
  }
  return out.sort((a, b) => a.n - b.n).slice(0, 40);
}
const bookFinds = w => lookUp(w, tongue === 'pascal' ? 'basic' : 'pascal').length > 0;
function turnTo(x) { trail.push(x); if (!x.find) $('lookFor').value = ''; drawBook(); if (!x.find) pagesEl.focus({ preventScroll: true }); }
function openBook(title) {
  if ($('book').hidden) { tongue = inBasic() ? 'basic' : 'pascal'; $('book').style.setProperty('--under', `${document.querySelector('header').offsetHeight}px`); $('book').hidden = false; $('help').setAttribute('aria-expanded', 'true'); if (!trail.length) trail = [{}]; }
  const p = title && bookIn(tongue).find(p => same(p.title, title));
  $('hint').textContent = '';
  if (p) turnTo({ page: p }); else drawBook();
}
function shutBook_() { if (!wide.matches && !$('book').hidden) shutBook(); }
function shutBook() { $('book').hidden = true; $('help').setAttribute('aria-expanded', 'false'); }
// About whatever's being looked at: the word in the code, or the thing on the form.
function askBook() {
  if ($('book').contains(document.activeElement)) { shutBook(); return; }
  if (document.activeElement !== text) { openBook(form && !$('board').hidden && body.dataset.view === 'form' ? form.parts[chosen[0] || 0].kind : ''); return; }
  tongue = inBasic() ? 'basic' : 'pascal';
  const s = text.value, a = text.selectionStart; let i = a, j = a; while (i > 0 && /[\w$%]/.test(s[i - 1])) i--; while (j < s.length && /[\w$%]/.test(s[j])) j++;
  const w = s.slice(i, j).replace(/%$/, '');
  openBook(); if (!w) return;
  const part = forms().flatMap(f => read(project.files[f]).parts).find(p => same(p.name, w)), hit = part ? null : lookUp(w)[0];
  if (part) openBook(part.kind); else if (hit && hit.n <= 3) turnTo(hit); else { $('lookFor').value = w; turnTo({ find: w }); }
}
$('help').onclick = () => { if ($('book').hidden) { openBook(); if (!touch.matches) $('lookFor').focus(); } else shutBook(); };
$('bookShut').onclick = shutBook;
$('bookBack').onclick = () => { if (trail.length > 1) trail.pop(); const x = trail[trail.length - 1]; $('lookFor').value = x.find || ''; drawBook(); };
$('lookFor').oninput = () => { const w = $('lookFor').value.trim(), at = trail[trail.length - 1]; if (at && at.find) trail.pop(); if (w) trail.push({ find: w }); else if (!trail.length || trail[trail.length - 1].page) trail.push({}); drawBook(); };
$('lookFor').onkeydown = e => { if (e.key === 'Enter') { const f = lookUp($('lookFor').value)[0]; if (f) turnTo(f); } };
$('book').addEventListener('keydown', e => { if (e.key === 'Escape') { e.stopPropagation(); e.preventDefault(); shutBook(); $('help').focus(); } });
$('book').querySelectorAll('.tongue button').forEach(b => { b.onclick = () => { tongue = b.dataset.in; const at = trail[trail.length - 1]; if (at && at.page && !bookIn(tongue).includes(at.page)) { const p = bookIn(tongue).find(p => p.title === at.page.title); trail.pop(); trail.push(p ? { page: p } : {}); } drawBook(); }; });

// ---- keys for all of it
$('undo').onclick = () => back(past, ahead); $('redo').onclick = () => back(ahead, past);
addEventListener('keydown', e => {
  if ($('ask').open) return;
  const c = e.ctrlKey || e.metaKey;
  if (e.key === 'F1') askBook(); else if (e.key === 'F9') run(); else if (c && /^z$/i.test(e.key)) e.shiftKey ? back(ahead, past) : back(past, ahead); else if (c && /^y$/i.test(e.key)) back(ahead, past);
  else if (c && /^s$/i.test(e.key)) { keep(true); hint('It\'s kept as you go. Projects, at the top, can save a copy'); } else return;
  e.preventDefault();
});

// ---- and off it goes
view('form');
if (link) {
  // (Link's own page needs the key that was in its address, so it's gone back to.)
  const home = document.querySelector('.home'); home.href = '#'; home.setAttribute('aria-label', 'Back to Psiren Link'); home.onclick = e => { e.preventDefault(); keep(true); history.back(); };
  try { shelf = await api('projects', null, 'GET'); } catch (e) { hint(e.message); }
  watchLink();
}
{ const l = lastOne(), p = all()[l]; if (p) load(l, p.files, p); else { load('Shopping', inExample('Shopping')); hint('This is an example. Projects, at the top, starts your own'); } }
if (location.hash === '#handbook') openBook();
})();
