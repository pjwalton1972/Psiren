// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Psiren in a web page: the screen, the keys, the sound and the card, around psion.js (see psiren.cpp).
'use strict';
(async () => {
const $ = id => document.getElementById(id), stage = $('stage'), lcd = $('lcd').getContext('2d');
const say = t => { $('said').textContent = t; };
const studio = document.documentElement.hasAttribute('data-studio');       // it's inside Psiren Studio, which says what to run
const passing = document.documentElement.hasAttribute('data-link');       // in Psiren Link, which is somewhere new each time, so the browser can't keep the card
const PIECE = 65536, one = window.PSIREN_ONE;           // everything, if this is the page that's all in one file

// ---- what it's made of
let all = 0, come = 0;
async function piece(name) {
  let s;
  if (one) s = new Blob([Uint8Array.from(atob(one[name]), c => c.charCodeAt(0))]).stream();
  else {
    const r = await fetch(name); if (!r.ok) throw new Error(`${name} isn't there (${r.status})`);
    all += +r.headers.get('content-length') || 0;
    s = r.body.pipeThrough(new TransformStream({ transform(b, c) { come += b.length; $('waiting').textContent = all ? `Fetching it: ${Math.min(99, Math.round(come / all * 100))}%` : 'Fetching it…'; c.enqueue(b); } }));
  }
  return new Uint8Array(await new Response(s.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
}
const kept = (() => {                                    // the card, in this browser. Without that it's only for now
  const open = new Promise((ok, no) => { const r = indexedDB.open(studio ? 'psiren-studio' : 'psiren', 1); r.onupgradeneeded = () => r.result.createObjectStore('card'); r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); });
  open.catch(() => {});
  const ask = async (how, f) => { const d = await open; return new Promise((ok, no) => { const t = d.transaction('card', how), r = f(t.objectStore('card')); t.oncomplete = () => ok(r && r.result); t.onerror = t.onabort = () => no(t.error); }); };
  return {
    async load() {
      const n = await ask('readonly', s => s.get('size'));
      if (!n) return null;
      const [k, v] = await Promise.all([ask('readonly', s => s.getAllKeys()), ask('readonly', s => s.getAll())]), c = new Uint8Array(n);
      k.forEach((i, j) => { if (typeof i === 'number') c.set(v[j], i * PIECE); });
      return c;
    },
    save: (size, l) => ask('readwrite', s => { s.put(size, 'size'); for (const [i, b] of l) s.put(b, i); }),
    forget: () => ask('readwrite', s => { s.clear(); }),
  };
})();

let M, whole = false, dead = false, paused = false;
const wall = () => Math.floor(Date.now() / 1000 - new Date().getTimezoneOffset() * 60);
const lend = (b, f) => { const p = M._room(b.length); M.HEAPU8.set(b, p); try { return f(p); } finally { M._done(p); } };
const words = s => new TextEncoder().encode(s + '\0');

// ---- keeping the card: a second after it was last written to
let writtenAt = 0, saving = Promise.resolve();
function keep() {
  writtenAt = 0;
  if (passing) return;
  const l = [];
  if (!whole) { const n = M._cardSize(), c = M._card(); for (let a = 0; a < n; a += PIECE) l.push([a / PIECE, M.HEAPU8.slice(c + a, c + Math.min(n, a + PIECE))]); while (M._changed() >= 0) { /* it has it all */ } }
  else for (let i; (i = M._changed()) >= 0;) { const c = M._card() + i * PIECE; l.push([i, M.HEAPU8.slice(c, c + PIECE)]); }
  whole = true;
  if (l.length) saving = saving.then(() => kept.save(M._cardSize(), l)).catch(() => { whole = false; say("This browser won't keep the card, so download it if there's something on it that you want."); });
}

// ---- running
let audio = null, soundAt = 0, last = 0, owed = 0, hiddenAt = 0;
const picture = lcd.createImageData(640, 240);
function hear(n) {
  if (!audio || audio.state !== 'running' || !n) return;
  const p = M._heard() >> 1, s = M.HEAP16.subarray(p, p + n);
  if (s.every(v => v === s[0])) return;
  const b = audio.createBuffer(1, n, 44100), d = b.getChannelData(0);
  for (let i = 0; i < n; i++) d[i] = s[i] / 40000;
  const o = audio.createBufferSource(); o.buffer = b; o.connect(audio.destination);
  soundAt = Math.max(soundAt, audio.currentTime + 0.03); o.start(soundAt); soundAt += b.duration;
}
function turn(t) {
  if (dead) return;
  requestAnimationFrame(turn);
  if (document.hidden || paused) return;
  owed = Math.min(owed + (t - last) * 0.06, 6); last = t;
  const n = Math.floor(owed);
  if (n < 1) return;
  owed -= n;
  for (let i = 0; i < n; i++) { press(); frames++; hear(M._run(1)); }
  const p = M._screen();
  picture.data.set(M.HEAPU8.subarray(p, p + picture.data.length));
  lcd.putImageData(picture, 0, 0);
  if (M._written()) { writtenAt = t; if (studio) ended(); }
  if (writtenAt && t - writtenAt > 400) keep();
}
document.addEventListener('visibilitychange', () => {
  if (!M) return;
  if (document.hidden) { hiddenAt = Date.now(); lift(); if (writtenAt || M._written()) keep(); }
  else { M._passed(Math.floor((Date.now() - hiddenAt) / 1000)); last = performance.now(); }
});
window.addEventListener('pagehide', () => { if (M && !dead && (writtenAt || M._written())) keep(); });

// ---- the pen, on the screen and on the icons that are printed round it
const ICONS = [['System', -15], ['Word', 54], ['Sheet', 130], ['Contacts', 207], ['Agenda', 284], ['Email', 361], ['Calc', 438], ['Jotter', 515], ['Extras', 595]].map(([n, x]) => [n, x, 262]);
const SIDE = [['Menu', 25], ['Cut', 72], ['Infrared', 122], ['+', 172], ['-', 215]].map(([n, y]) => [n, -25, y]);
const DRAWN = {
  System: 'M-4.5 8-6.3-3.6M-1 4.5-1.4-8M2.2 4.5 4-7.2M5 7.2 9-2.7M-1.8 6.8a2.3 2.3 0 1 0 4.6 0a2.3 2.3 0 1 0-4.6 0', Word: 'M-6-9H6V9H-6zM-3.6-4.5H3.6M-3.6 0H3.6M-3.6 4.5H3.6', Sheet: 'M-9-8H9V8H-9zM-9-2.7H9M-9 2.7H9M-3-8V8M3-8V8',
  Contacts: 'M-10-7H10V8H-10zM-7-1a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0-5 0M1-3H7M1 2H7', Agenda: 'M-11-7H11V7H-11zM0-8V8M-8-2H-3M3-2H8M-8 3H-3M3 3H8', Email: 'M-10-6H10V7H-10zM-10-6 0 2 10-6', Calc: 'M-6-9H6V9H-6zM-3.6-6.3H3.6V-2.7H-3.6zM-3.6 1.4H-1.8M1.8 1.4H3.6M-3.6 5H-1.8M1.8 5H3.6',
  Jotter: 'M-7-6H7V9H-7zM-4.5-9V-4.5M0-9V-4.5M4.5-9V-4.5M-3.6 1H3.6M-3.6 5H2', Extras: 'M-9-5.4H-3.6V9H-9zM-2.7-8H2.7V9H-2.7zM4.5-5.4 9-6.3 10.8 8.5 6.3 9z', Menu: 'M-9-12H9V-7H-9zM-7-7H7V12H-7zM-3.3-1.6H3.3M-3.3 3.3H3.3M-3.3 8H3.3', Cut: 'M-7.7-11 4 5.5M7.7-11-4 5.5M-9 8.2a3.3 3.3 0 1 0 6.6 0a3.3 3.3 0 1 0-6.6 0M2.4 8.2a3.3 3.3 0 1 0 6.6 0a3.3 3.3 0 1 0-6.6 0',
  Infrared: 'M-9 2H9V11H-9zM-3-3Q0-6 3-3M-6-6Q0-11.500 6-6M-9-9Q0-17 9-9', '+': 'M-9.300-1.600a7.700 7.700 0 1 0 15.400 0a7.700 7.700 0 1 0-15.400 0M4 4 11 11M-5.500-1.600H2.200M-1.600-5.500V2.200', '-': 'M-9.300-1.600a7.700 7.700 0 1 0 15.400 0a7.700 7.700 0 1 0-15.400 0M4 4 11 11M-5.500-1.600H2.200',
};
$('silk').innerHTML = '<rect x="-46" y="242" width="66" height="38" fill="#e86a2c"/>' + [...ICONS, ...SIDE].map(([n, x, y]) => `<g transform="translate(${x} ${y === 262 ? 254 : y})"><path d="${DRAWN[n]}"/></g>`).join('') + ICONS.map(([n, x]) => `<text x="${x}" y="276">${n}</text>`).join('');
let held = null;
const near = (l, k, v) => l.reduce((a, b) => Math.abs(b[k] - v) < Math.abs(a[k] - v) ? b : a);
function pen(e, down) {
  const r = stage.getBoundingClientRect(); let x = (e.clientX - r.left) / r.width * 688 - 46, y = (e.clientY - r.top) / r.height * 282 - 2;
  if (e.type === 'pointerdown') held = y >= 240 ? near(ICONS, 1, x) : x < 0 ? near(SIDE, 2, y) : null;
  if (held) [, x, y] = held;
  M._pen(Math.round(x), Math.round(y), down);
}
stage.addEventListener('pointerdown', e => { if (!M || e.button) return; e.preventDefault(); stage.focus({ preventScroll: true }); stage.setPointerCapture(e.pointerId); pen(e, true); });
stage.addEventListener('pointermove', e => { if (M && stage.hasPointerCapture(e.pointerId)) pen(e, true); });
for (const w of ['pointerup', 'pointercancel']) stage.addEventListener(w, e => { if (M && stage.hasPointerCapture(e.pointerId)) { stage.releasePointerCapture(e.pointerId); pen(e, false); held = null; } });

// ---- the keys. Each is its column and its row in the machine
const SHIFT = 0x76, RSHIFT = 0x66, CTRL = 0x46, FN = 0x56;
const row = (s, c, w = 1) => [...s].map((l, i) => [l, c[i], w]);
const ROWS = [
  [['Esc', 0x26, 1, '', 'Off'], ...row('1234567890', [5, 4, 3, 2, 1, 0, 0x15, 0x14, 0x13, 0x12]).map((k, i) => [...k, '!"£$%^&*()'[i], '_#\\@<>[]{}'[i]]), ['Del', 0x11, 1]],
  [...row('QWERTYUIOP', [0x25, 0x24, 0x23, 0x22, 0x21, 0x20, 0x35, 0x34, 0x33, 0x32]).map((k, i) => [...k, '', { 2: '€', 7: '+', 8: '−', 9: '=' }[i]]), ['Enter', 0x30, 1.6]],
  [['Tab', 0x45, 0.85, '', 'Caps'], ...row('ASDFGHJKL', [0x44, 0x43, 0x42, 0x41, 0x40, 0x55, 0x54, 0x53, 0x31]).map((k, i) => i === 8 ? [...k, '', ';'] : k), ["'", 0x10, 1, '~', ':']],
  [['⇧', SHIFT, 1.2], ...row('ZXCVBNM', [0x65, 0x64, 0x63, 0x62, 0x61, 0x60, 0x52]), ['.', 0x51, 1, '?'], ['▲', 0x73, 1, '', 'PgUp'], ['⇧', RSHIFT, 1.2]],
  [['Ctrl', CTRL, 1.1], ['Fn', FN, 1.1], ['Menu', 0x36, 1.2], ['', 0x74, 3.8], [',', 0x72, 1, '/'], ['◀', 0x71, 1, '', 'Home'], ['▼', 0x50, 1, '', 'PgDn'], ['▶', 0x70, 1, '', 'End']],
];
// A key has to be down, and up, for long enough to be seen, so they wait their turn.
const queue = [], since = {}; let frames = 0;
const key = (k, d) => queue.push([k, d]);
function press() {
  const wait = new Set(); let held = false;              // the keys that aren't ready. Letting go of one can wait while others go on, but what's pressed stays in order
  for (let i = 0; i < queue.length;) {
    const [k, d] = queue[i], mod = [SHIFT, RSHIFT, CTRL, FN].includes(k);
    if (wait.has(k) || (mod && wait.size) || (d && held) || frames - (since[k] ?? -9) < (d ? 3 : 5)) { wait.add(k); held ||= d; if (mod) return; i++; continue; }
    queue.splice(i, 1); M._key(k, d); since[k] = frames;
  }
}
const MADE = {};                                         // how a character's typed
for (const r of ROWS) for (const [l, c, , up, fn] of r) { if (/^\d$|^[.,']$/.test(l)) MADE[l] = [c]; if (/^[A-Z]$/.test(l)) { MADE[l.toLowerCase()] = [c]; MADE[l] = [SHIFT, c]; } if (up) MADE[up] = [SHIFT, c]; if (fn && fn.length < 2) MADE[fn === '−' ? '-' : fn] = [FN, c]; }
MADE['|'] = [SHIFT, FN, 0x03]; MADE['`'] = [SHIFT, FN, 0x10];
const mods = new Map();                                  // those that were tapped, and wait for the next key
for (const r of ROWS) {
  const line = $('keys').appendChild(document.createElement('div'));
  for (const [label, code, wide, up, fn] of r) {
    const b = line.appendChild(document.createElement('button'));
    b.tabIndex = -1; b.style.flex = `${wide} 1 0`; b.textContent = label;
    if (up) b.appendChild(document.createElement('small')).textContent = up;
    if (fn && fn.length < 3) { const s = b.appendChild(document.createElement('small')); s.className = 'fn'; s.textContent = fn; }
    const mod = [SHIFT, RSHIFT, CTRL, FN].includes(code);
    b.addEventListener('pointerdown', e => {
      e.preventDefault(); if (!M) return; stage.focus({ preventScroll: true });
      if (mod && mods.has(code)) { key(code, false); mods.delete(code); b.classList.remove('down'); return; }
      b.classList.add('down'); key(code, true);
      if (mod) mods.set(code, b); else b.setPointerCapture(e.pointerId);
    });
    if (!mod) for (const w of ['pointerup', 'pointercancel']) b.addEventListener(w, () => {
      if (!M || !b.classList.contains('down')) return;
      b.classList.remove('down');
      key(code, false); for (const [c, m] of mods) { key(c, false); m.classList.remove('down'); } mods.clear();
    });
  }
}
const CODES = { Enter: 0x30, NumpadEnter: 0x30, Escape: 0x26, Backspace: 0x11, Tab: 0x45, Space: 0x74, ArrowUp: 0x73, ArrowDown: 0x50, ArrowLeft: 0x71, ArrowRight: 0x70, F10: 0x36, ContextMenu: 0x36, ShiftLeft: SHIFT, ShiftRight: RSHIFT, ControlLeft: CTRL, ControlRight: CTRL };
for (const r of ROWS) for (const [l, c] of r) if (/^[A-Z]$/.test(l)) CODES['Key' + l] = c; else if (/^\d$/.test(l)) CODES['Digit' + l] = c;
const WITH_FN = { PageUp: 0x73, PageDown: 0x50, Home: 0x71, End: 0x70 }, down = new Map();
function lift() { for (const [, c] of down) for (const k of c) key(k, false); down.clear(); }
stage.addEventListener('keydown', e => {
  if (!M || e.metaKey || e.isComposing) return;
  if (e.repeat && down.has(e.code)) { e.preventDefault(); return; }              // the Psion does its own
  const c = e.key, plain = c.length === 1 && !e.ctrlKey;
  let k = null;
  if (WITH_FN[e.code]) k = [FN, WITH_FN[e.code]];
  else if (plain && MADE[c] && (MADE[c].length > 1 && !(/[A-Z]/.test(c) && e.shiftKey) || e.shiftKey && /[a-z0-9.,']/.test(c))) {
    // Where symbols are isn't the same on the two keyboards, so it's put together out of the Psion's.
    e.preventDefault();
    const held = ['ShiftLeft', 'ShiftRight'].filter(s => down.has(s)).map(s => down.get(s)[0]);
    held.forEach(s => key(s, false)); MADE[c].forEach(x => key(x, true)); MADE[c].slice().reverse().forEach(x => key(x, false)); held.forEach(s => key(s, true));
    return;
  } else if (plain && /^[a-z]$/i.test(c)) k = [CODES['Key' + c.toUpperCase()]];
  else if (plain && MADE[c]) k = MADE[c];
  else if (CODES[e.code] !== undefined) k = [CODES[e.code]];
  if (!k) return;
  e.preventDefault();
  down.set(e.code, k); k.forEach(x => key(x, true));
});
stage.addEventListener('keyup', e => {
  if (!M) return;
  const k = down.get(e.code);
  if (k) { e.preventDefault(); down.delete(e.code); k.slice().reverse().forEach(x => key(x, false)); }
});
stage.addEventListener('blur', () => { if (M) lift(); });

// ---- the buttons under it
const WHERE = [[/\.(ssd|dsd)$/i, 'BEEB'], [/\.(z[1-8]|dat|mag|gfx|hnt|zblorb|blb|pic)$/i, 'STORIES'], [/\.(docx|odt|txt|rtf)$/i, 'WORDS'], [/\.(xlsx|ods|csv)$/i, 'SHEETS'], [/\.bas$/i, 'BASIC'], [/\.(pas|kpp)$/i, 'PASCAL'], [/\.(exe|com|zip|bat)$/i, 'DOS']];
$('put').onclick = () => $('file').click();
$('file').onchange = async () => {
  for (const f of $('file').files) {
    if (f.size > 4 << 20) { say(`${f.name} is too big: the most is 4 MB.`); continue; }
    const to = (WHERE.find(([w]) => w.test(f.name)) || [0, 'DOWNLOAD'])[1], b = new Uint8Array(await f.arrayBuffer()), d = new Date();
    const when = (d.getFullYear() - 1980) << 25 | (d.getMonth() + 1) << 21 | d.getDate() << 16 | d.getHours() << 11 | d.getMinutes() << 5;
    const good = lend(words(to), p => lend(words(f.name), q => lend(b, r => M._give(p, q, r, b.length, when >>> 0))));
    say(good ? `${f.name} is in ${to} on the card.` : `${f.name} didn't go on the card: it may be full.`);
    if (good) keep();
  }
  $('file').value = ''; stage.focus();
};
$('save').onclick = () => {
  const c = M._card(), u = URL.createObjectURL(new Blob([M.HEAPU8.slice(c, c + M._cardSize())], { type: 'application/octet-stream' }));
  Object.assign(document.createElement('a'), { href: u, download: 'Psiren card.img' }).click(); setTimeout(() => URL.revokeObjectURL(u), 60000);
};
$('sound').onclick = async () => {
  if (!audio) audio = new (window.AudioContext || window.webkitAudioContext)();
  else if (audio.state === 'running') await audio.suspend(); else await audio.resume();
  if (audio.state === 'suspended' && $('sound').getAttribute('aria-pressed') === 'false') await audio.resume();
  const on = audio.state === 'running'; $('sound').textContent = on ? 'Sound is on' : 'Sound is off'; $('sound').setAttribute('aria-pressed', on); stage.focus();
};
if (matchMedia('(pointer: coarse)').matches) $('psion').classList.add('touch');
if (!$('psion').requestFullscreen) $('full').hidden = true;
$('full').onclick = () => { $('psion').requestFullscreen().catch(() => {}); stage.focus(); };
let sure = 0;
$('fresh').onclick = async () => {
  if (Date.now() - sure > 5000) { sure = Date.now(); say('This clears everything that you\'ve saved here. Press it again if you\'re sure.'); return; }
  dead = true; await saving; await kept.forget().catch(() => {}); location.reload();
};

// ---- in Psiren Studio, it's started again each time with the program on its card, and says how that went
let told = true;
const tell = m => parent.postMessage({ psiren: m.what, ...m }, location.origin);
function ended() { if (told) return; const s = lend(words(''), f => lend(words('STUDIO.OUT'), n => M.UTF8ToString(M._get(f, n)))); if (s) { told = true; tell({ what: 'ended', told: s }); } }
function studioRun(m, image, r) {
  lift(); queue.length = 0; for (const k in since) delete since[k];
  if (M) m._lay(0, 0);
  const d = new Date(), when = ((d.getFullYear() - 1980) << 25 | (d.getMonth() + 1) << 21 | d.getDate() << 16 | d.getHours() << 11 | d.getMinutes() << 5) >>> 0;
  M = m;
  const put = (folder, name, b) => lend(words(folder), p => lend(words(name), q => lend(b, x => m._put(p, q, x, b.length, when))));
  let good = true;
  for (const f of r.files) good = put(f.folder, f.name, f.data) && good;
  good = good && put('', 'STUDIO.OUT', new Uint8Array(0)) && put('', 'STUDIO.RUN', new TextEncoder().encode(r.path));
  if (!good || !lend(image, p => m._begin(p, image.length, wall()))) { tell({ what: 'failed' }); return; }
  for (let i = 0; i < 40; i++) m._run(1);                // (it's only Psiren starting)
  told = false; $('wait').hidden = true; last = performance.now(); owed = 0;
  stage.focus({ preventScroll: true });
}

// ---- and off it goes
try {
  if (!window.DecompressionStream || !window.WebAssembly) throw new Error('It needs a newer browser');
  const had = passing ? null : await kept.load().catch(() => null);
  const [image, card, m] = await Promise.all([piece('psiren.bin'), had || piece('card.bin'), makePsion(one ? { wasmBinary: Uint8Array.from(atob(one['psion.wasm']), c => c.charCodeAt(0)) } : {})]);
  whole = !!had;
  if (studio) {
    M = m; lend(card, p => m._lay(p, card.length)); M = undefined;        // (nothing's running yet)
    let going = false;
    addEventListener('message', e => { if (e.origin !== location.origin || !e.data) return; if (e.data.psiren === 'run') { studioRun(m, image, e.data); if (!going) { going = true; requestAnimationFrame(turn); } } else if (e.data.psiren === 'keys') $('keys').classList.toggle('on', e.data.on); else if (e.data.psiren === 'pause') { paused = e.data.on; if (M) { lift(); if (paused && (writtenAt || M._written())) keep(); last = performance.now(); } } });
    $('waiting').textContent = ''; tell({ what: 'ready' });
    return;
  }
  const good = (() => { const p = m._room(image.length), q = m._room(card.length); m.HEAPU8.set(image, p); m.HEAPU8.set(card, q); try { return m._start(p, image.length, q, card.length, wall()); } finally { m._done(p); m._done(q); } })();
  if (!good) throw new Error("It wouldn't start");
  M = m; last = performance.now(); $('wait').hidden = true; stage.focus({ preventScroll: true });
  requestAnimationFrame(turn);
} catch (e) { $('waiting').textContent = `It can't run here. ${e.message || e}.`; }
})();
