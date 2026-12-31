// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
'use strict';
const $ = id => document.getElementById(id);
let state = {}, folder = '', files = [], stopping = null, busy = false, saidFor = 0;

async function api(what, body, method = 'POST') {
  const r = await fetch('/api/' + what, method === 'GET' ? {} : { method, body: JSON.stringify(body || {}) });
  const v = await r.json().catch(() => ({ error: 'Psiren Link has stopped. Start it again.' }));
  if (!r.ok) throw new Error(v.error);
  return v;
}
function say(s) {
  $('said').textContent = s; $('said').hidden = false;
  clearTimeout(saidFor); saidFor = setTimeout(() => $('said').hidden = true, 6000);
}
const trying = f => async (...a) => { try { return await f(...a); } catch (e) { say(e.message); } };

// A question in a box. What was typed, or true, or null for no.
function box(title, text, yes, typed) {
  $('boxTitle').textContent = title; $('boxText').textContent = text; $('boxText').hidden = !text; $('boxYes').textContent = yes;
  $('boxIn').hidden = typed === undefined; $('boxIn').value = typed || '';
  const d = $('box');
  d.returnValue = '';
  d.showModal();
  if (typed !== undefined) { $('boxIn').focus(); const dot = typed.lastIndexOf('.'); $('boxIn').setSelectionRange(0, dot > 0 ? dot : typed.length); } else $('boxYes').focus();
  return new Promise(done => d.addEventListener('close', () => done(d.returnValue ? typed === undefined ? true : $('boxIn').value.trim() || null : null), { once: true }));
}
// One of several: [what it gives, what it says]. Null for none of them.
function choose(title, text, all) {
  $('choiceTitle').textContent = title; $('choiceText').textContent = text;
  $('choices').replaceChildren(...[['', 'Cancel'], ...all].map(([v, w]) => { const b = document.createElement('button'); b.value = v; b.textContent = w; if (!v) b.className = 'plain'; return b; }));
  const d = $('choice');
  d.returnValue = '';
  d.showModal();
  return new Promise(done => d.addEventListener('close', () => done(d.returnValue || null), { once: true }));
}
$('boxIn').addEventListener('keydown', e => { if (e.key === 'Enter') { e.preventDefault(); $('box').close('yes'); } });

const clock = t => new Date(t).toLocaleTimeString([], { timeStyle: 'short' });
// When something was, as anyone would say it
function ago(t) {
  const d = new Date(t), days = Math.round((new Date().setHours(0, 0, 0, 0) - new Date(d).setHours(0, 0, 0, 0)) / 864e5);
  return days === 0 ? 'today at ' + clock(d) : days === 1 ? 'yesterday at ' + clock(d) : days < 7 && days > 0 ? 'on ' + d.toLocaleDateString([], { weekday: 'long' }) : 'on ' + d.toLocaleDateString([], { dateStyle: 'medium' });
}
const upper = s => s[0].toUpperCase() + s.slice(1);
const day = s => new Date(s.replace(' ', 'T') + 'Z').toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' });
const howBig = n => n < 1000 ? n + ' bytes' : n < 1e6 ? (n / 1024).toFixed(n < 10240 ? 1 : 0) + ' KB' : n < 1e9 ? (n / 1048576).toFixed(1) + ' MB' : (n / 1073741824).toFixed(1) + ' GB';
function howLong(s) { return s < 60 ? Math.max(1, Math.round(s)) + ' s' : s < 3600 ? Math.round(s / 60) + ' min' : (s / 3600).toFixed(1) + ' hours'; }

// ---- how things are

const phone = () => state.phone ? 'phone' : 'computer';
const HEARD = { '': 'Nothing\u2019s come from the Psion yet.', garbled: 'Something\u2019s coming from the Psion, but it can\u2019t be read yet. It\u2019s trying other speeds: give it a minute.', clear: 'The Psion\u2019s there.' };
const cableIs = s => s.phone ? !s.usb ? 'No adapter is plugged in.' : s.cable === 'ready' ? `Ready, with the ${s.usb}. ${HEARD[s.heard]}${s.like ? ` (It looked like ${s.like})` : ''}` : s.cable || `Opening the ${s.usb}\u2026` : !s.port ? '' : s.cable === 'ready' ? `Ready. ${HEARD[s.heard]}${s.like ? ` (It looked like ${s.like})` : ''}` : s.cable || 'Opening it\u2026';
const cableReady = s => s.cable === 'ready' && (s.phone ? !!s.usb : !!s.port);
function fillPorts(e, s) {
  if (document.activeElement === e) return;
  const names = s.ports.includes(s.port) || !s.port ? s.ports : [s.port, ...s.ports];
  e.replaceChildren(new Option(names.length ? 'Choose one' : 'There are no ports. Is it plugged in?', ''), ...names.map(n => new Option(n, n, false, n === s.port)));
}
let phoneIs = false;
function show() {
  const s = state, me = s.psions.find(p => p.ID === s.here) || {}, many = (n, one, more) => `${n} ${n === 1 ? one : more}`;
  document.title = s.connected ? `${me.Name || 'Psion'} - Psiren Link` : 'Psiren Link';
  if (s.phone && !phoneIs) {
    phoneIs = true;
    $('plug').hidden = $('port').hidden = $('portName').hidden = $('staying').hidden = $('gStaying').hidden = $('hint').hidden = true; $('plugPhone').hidden = false;
    for (const e of document.querySelectorAll('.here')) e.textContent = 'phone';
  }
  // home
  $('status').textContent = s.connected ? `Connected to ${me.Name || 'the Psion'}` : s.online ? 'The Psion is using this as a modem' : 'No Psion is connected';
  $('chip').textContent = s.connected ? me.Name || 'Connected' : 'Not connected';
  $('more').textContent = s.connected ? `By ${s.way === 'cable' ? 'cable' : s.way}, ${s.info.mains ? 'on the mains' : 'on batteries'}, ${howBig(s.info.free * 1024)} free on the card` : s.online ? `It\u2019s connected to ${s.online}` : s.psions.length ? 'Tap Link on the Psion to connect' : '';
  $('join').hidden = s.connected; $('clock').hidden = !s.connected || Math.abs(s.info.behind) < 60;
  $('clockGo').hidden = $('join').hidden && $('clock').hidden;
  $('welcome').hidden = !!s.psions.length || s.connected;
  $('newer').hidden = !s.newer;
  if (s.newer) $('newerHow').textContent = `It\u2019s from ${day(s.newer)}, and the one that\u2019s there is from ${day(s.info.pocket)}.`;
  $('studio').hidden = !s.studio;
  $('tFiles').textContent = s.connected ? 'What\u2019s on its card' : 'When a Psion\u2019s connected';
  $('tWeb').textContent = s.browser ? 'Ready' : 'Needs Chrome, Edge or Chromium';
  $('tMail').textContent = s.accounts.length ? many(s.accounts.length, 'account', 'accounts') : 'Not set up';
  const last = Object.values(s.dates.psions || {}).map(p => p.last).filter(t => t && !t.startsWith('0001')).sort().pop(), stuck = Object.values(s.dates.psions || {}).some(p => p.trouble || p.ask);
  $('tDates').textContent = !s.dates.accounts.length ? 'Not set up' : s.tidying ? 'Working\u2026' : stuck ? 'Needs a look' : last ? `Matched ${ago(last)}` : 'Not matched yet';
  $('tBack').textContent = s.copying ? 'Copying\u2026' : s.backedUp ? upper(ago(s.backedUp)) : s.connected ? 'Not done yet' : 'When a Psion\u2019s connected';
  $('tSet').textContent = s.psions.length ? many(s.psions.length, 'Psion', 'Psions') : 'And setting up';
  // files, and keeping a copy
  $('files').hidden = !s.connected; $('noFiles').hidden = s.connected;
  $('backedWhen').textContent = s.copying ? 'Copying\u2026' : s.backedUp ? `This card was last backed up ${ago(s.backedUp)}.` : s.connected ? 'This card hasn\u2019t been backed up here yet.' : 'Connect a Psion to back up its card.';
  $('backUp').hidden = !s.connected; $('backJoin').hidden = s.connected;
  $('putBack').hidden = $('showBackup').hidden = !s.backedUp;
  $('backUp').disabled = $('putBack').disabled = $('update').disabled = !!s.copying;
  // connecting
  $('turned').hidden = !s.turned;
  if (s.turned) $('turned').textContent = `Something at ${s.turned.From} tried to connect at ${clock(s.turned.When)}, ` + (s.turned.Out ? 'and is being kept out for a while, for trying too often without being paired. Pair by WiFi lets it try again, with a new code.' : 'but isn\u2019t paired with this, or had an old code. Pair by WiFi gives you a new one.');
  fillPorts($('port'), s);
  $('cable').textContent = cableIs(s);
  $('air').hidden = !s.wifi || !!s.air; $('airNote').textContent = !s.wifi ? 'It\u2019s turned off in Settings.' : s.air;
  $('address').textContent = s.address || (s.phone ? 'This phone isn\u2019t on WiFi, and its hotspot is off' : 'This computer isn\u2019t on a network');
  $('code').textContent = s.code; $('code').hidden = !s.code; $('pair').textContent = s.code ? 'Another code' : 'Pair by WiFi';
  $('known').hidden = !s.psions.length;
  // settings
  $('wifi').checked = s.wifi; $('stay').checked = $('gStay').checked = s.stay; for (const e of document.querySelectorAll('.savesTo')) e.textContent = s.saves; $('version').textContent = s.version;
  $('backAuto').checked = s.backAuto;
  $('modem').checked = s.modem; $('internet').checked = s.internet; $('outside').hidden = !s.internet;
  $('noBrowser').hidden = s.browser; $('webReady').hidden = !s.browser;
  plugged(s); people(s); dates(s); guiding(s);
  const j = s.job;
  $('job').hidden = !j;
  if (j) {
    $('jobName').textContent = j.name;
    $('jobHow').textContent = (j.out ? 'going to the Psion' : 'coming from the Psion') + (j.size ? `, ${howBig(j.done)} of ${howBig(j.size)}` : '') + (j.rate && j.done < j.size ? `, ${howLong((j.size - j.done) / j.rate)} left` : '');
    $('jobBar').value = j.size ? j.done / j.size : 0;
  }
}
const tick = () => { $('now').textContent = new Date().toLocaleTimeString('en-GB', { hour: '2-digit', minute: '2-digit' }); };
tick(); setInterval(tick, 1000);

// ---- a cable that's just been plugged in: is it for this?

let portsWere = null, newPort = '', notThat = new Set();
function plugged(s) {
  if (portsWere && !s.phone) for (const n of s.ports) if (!portsWere.includes(n) && !notThat.has(n)) newPort = n;
  portsWere = s.ports;
  if (!s.ports.includes(newPort)) newPort = '';
  const ask = newPort && newPort !== s.port && !s.connected && !(s.port && s.ports.includes(s.port)) && at !== 'guide';
  $('spotted').hidden = !ask; $('spottedName').textContent = newPort;
}
$('spottedYes').onclick = trying(async () => { await api('serial', { port: newPort }); newPort = ''; go('connect'); $('byCable').open = true; });
$('spottedNo').onclick = () => { notThat.add(newPort); newPort = ''; $('spotted').hidden = true; };

$('studio').onclick = () => { location.href = 'studio/studio.html'; };

// ---- the guide, for anyone who'd like it

const STEPS = { cable: ['how', 'plug', 'tapCable', 'name', 'extras'], air: ['how', 'tapAir', 'name', 'extras'] };
let way = 'cable', step = 'how', tried = '', named = '';
function guide(to) {
  step = to;
  const l = STEPS[way], n = l.indexOf(to);
  $('gStep').textContent = to === 'how' ? 'Setting up, step by step' : `Step ${n + 1} of ${l.length}`;
  for (const e of $('guide').querySelectorAll('[data-step]')) e.hidden = e.dataset.step !== to;
  $('gBack').hidden = to === 'how' || to === 'name' || to === 'extras'; $('gNext').hidden = !['plug', 'name'].includes(to); $('gLeave').hidden = to === 'extras';
  if (to === 'tapAir' && !state.code) trying(() => api('code'))();
  if (to === 'plug') tried = '';
  guiding(state); $('main').scrollTop = 0;
}
function guiding(s) {
  if (at !== 'guide' || !s.psions) return;
  if (s.connected && !['name', 'extras'].includes(step)) { guide('name'); return; }
  if (step === 'plug') {
    const one = newPort || (s.ports.length === 1 ? s.ports[0] : '');
    if (!s.phone && one && one !== s.port && one !== tried) { tried = one; trying(() => api('serial', { port: one }))(); }
    $('gPlug').textContent = s.phone ? 'It needs a USB serial adapter, plugged into the phone. If it asks whether Link can use it, say yes.' : 'Plug the Psion\u2019s cable into this computer. If the computer has no serial port, a USB serial adapter goes between them.';
    const there = s.phone ? s.usb : s.port && s.ports.includes(s.port) && s.port;
    $('gFound').textContent = there ? cableReady(s) ? `Found it: ${there}` : cableIs(s) : s.ports.length > 1 ? 'There\u2019s more than one thing plugged in.' : 'Looking for it\u2026';
    $('gPick').hidden = s.phone || s.ports.length < 2; fillPorts($('gPort'), s);
    $('gNext').disabled = !there || !cableReady(s);
  } else $('gNext').disabled = false;
  $('gAddress').textContent = s.address || `This ${phone()} isn\u2019t on a network`; $('gCode').textContent = s.code || '\u2026';
  const me = s.psions.find(p => p.ID === s.here);
  if (step === 'name' && me && named !== me.ID) { named = me.ID; $('gName').value = me.Name; }
}
const startGuide = () => { way = 'cable'; named = ''; go('guide'); guide(state.connected ? 'name' : 'how'); };
$('guideMe').onclick = $('guideToo').onclick = $('guideAgain').onclick = startGuide;
$('gCable').onclick = () => { way = 'cable'; guide('plug'); };
$('gAir').onclick = trying(async () => { way = 'air'; if (!state.wifi) await api('wifi', { on: true }); guide('tapAir'); });
$('gPort').onchange = trying(() => api('serial', { port: $('gPort').value }));
$('gBack').onclick = () => guide(STEPS[way][Math.max(0, STEPS[way].indexOf(step) - 1)]);
$('gLeave').onclick = $('gEnd').onclick = () => go('homeTab');
$('gNext').onclick = trying(async () => {
  if (step === 'name') { const n = $('gName').value.trim(), me = state.psions.find(p => p.ID === state.here); if (n && me && n !== me.Name) await api('name', { ID: me.ID, Name: n }); }
  guide(STEPS[way][STEPS[way].indexOf(step) + 1]);
});
$('gName').onkeydown = e => { if (e.key === 'Enter') $('gNext').click(); };
$('gStay').onchange = trying(() => api('stay', { on: $('gStay').checked }));
$('gAccount').onclick = () => { go('mailTab'); adding(true); };

// ---- when it won't connect: what to look at, for what's been set up

function hints() {
  const s = state, l = [], cable = s.phone ? s.usb : s.port;
  l.push('Is Psiren running on the Psion, with <b>Link</b> open? It only listens while that\u2019s on its screen.');
  if (cable) l.push(cableReady(s) ? 'By cable: is <b>Cable</b> chosen on the Psion, and is the plug right in at both ends?' : 'By cable: ' + (s.cable ? s.cable.replace(/[<&]/g, '') : 'it isn\u2019t open yet') + '. Close anything else that uses it, or choose another port.');
  else l.push(s.phone ? 'By cable: no adapter\u2019s been found. Unplug it and plug it in again.' : 'By cable: no port has been chosen. Unplug the cable and plug it in again, and Link will ask whether to use it.');
  if (s.wifi) { l.push(`By WiFi: are this ${phone()} and the Psion\u2019s modem on the same network? The address on the Psion has to be <b>${s.address || 'one, and there isn\u2019t one just now'}</b>. It can change when the router\u2019s restarted.`);
    if (!s.phone) l.push('By WiFi: this computer\u2019s firewall may be asking whether to let Psiren Link in. Say yes, for private networks.'); }
  else l.push('By WiFi: it\u2019s turned off in Settings.');
  l.push('If it has been paired before and won\u2019t have it now, press <b>Pair by WiFi</b> for a new code, or connect once by cable.');
  const u = document.createElement('ul'); u.innerHTML = l.map(x => `<li>${x}</li>`).join(''); $('hints').replaceChildren(u);
}
let waited = 0;
$('stuck').ontoggle = () => { if ($('stuck').open) hints(); };
setInterval(() => { if (at !== 'connect' || state.connected) waited = 0; else if (++waited === 45) $('stuck').open = true; else if ($('stuck').open && waited % 5 === 0) hints(); }, 1000);

async function watch() {
  for (;;) {
    try {
      const was = state.connected;
      state = await api('state?seen=' + (state.seen ?? -1), null, 'GET');
      show();
      if (state.connected && !was) { folder = ''; list(); if (at === 'connect') go('homeTab'); }
    } catch (e) {
      if (e instanceof TypeError || /stopped/.test(e.message)) $('status').textContent = $('chip').textContent = 'Psiren Link has stopped. Start it again.'; else console.error(e);
      await new Promise(r => setTimeout(r, 2000));
    }
  }
}

// ---- Psions, the web and email

let shown = '';                                      // these are only drawn again when they've changed
function people(s) {
  if (!webLoaded) loadWeb();
  const now = JSON.stringify([s.psions, s.accounts, s.here, s.dates.accounts.map(a => a.name)]);
  if (now === shown) return;
  shown = now;
  const name = id => (s.psions.find(p => p.ID === id) || { Name: 'A Psion that\u2019s gone' }).Name;
  $('nobody').hidden = !!s.psions.length;
  $('psions').replaceChildren(...s.psions.map(p => {
    const how = p.ID === s.here ? 'Connected' : p.Busy ? 'Here now' : 'Last here ' + ago(p.Seen);
    return el('div', 'thing', el('div', 'about', el('b', '', p.Name), el('span', 'note', how)), button('Rename', async () => { const n = await box('Rename ' + p.Name, '', 'Rename', p.Name); if (n) await api('name', { ID: p.ID, Name: n }); }, p.Name),
      button('Remove', async () => { if (await box(`Remove ${p.Name}?`, 'Its email accounts and what websites know it by go from here too. Nothing on the Psion does. It\u2019ll need the cable or a code to come back.', 'Remove')) await api('remove', { ID: p.ID }); }, p.Name));
  }));
  $('accounts').replaceChildren(...s.accounts.map(a => el('div', 'thing', el('div', 'about', el('b', '', a.Address), el('span', 'note', (a.Name ? a.Name + ', ' : '') + 'on ' + name(a.Psion))),
    ...(s.dates.accounts.some(d => d.psion === a.Psion && d.name.toLowerCase() === a.Address.toLowerCase()) ? [] : [button('Add its calendar', async () => { say('Looking\u2026'); await api('datesadd', { ID: a.ID, Psion: a.Psion }); shownDates = ''; say('Its calendars and contacts are under Diary and contacts'); }, a.Address)]),
    button('Change', () => change(a), a.Address),
    button('Remove', async () => { if (await box(`Remove ${a.Address}?`, 'The mailbox itself isn\u2019t touched.', 'Remove')) await api('maildel', { ID: a.ID }); }, a.Address))));
  $('noMail').hidden = !!s.accounts.length;
  $('noPsion').hidden = !!s.psions.length; $('addRow').hidden = !s.psions.length || !$('account').hidden;
  const f = $('account').elements.Psion, was = f.value;
  f.replaceChildren(...s.psions.map(p => new Option(p.Name, p.ID)));
  f.value = s.psions.some(p => p.ID === was) ? was : (s.here || (s.psions[0] || {}).ID || '');
  f.parentElement.hidden = s.psions.length < 2;
}

// Some want a password that's made for the purpose: which, and where from
const special = a => /@(gmail|googlemail)\.com$/i.test(a) ? ['Google needs an app password here, not your usual one. Make one at ', 'https://myaccount.google.com/apppasswords'] : /@(yahoo|ymail|rocketmail)\.[a-z.]+$|@(aol|aim)\.com$/i.test(a) ? ['Yahoo needs an app password here, not your usual one. Make one under Account security at ', 'https://login.yahoo.com/account/security'] :
  /@(icloud|me|mac)\.com$/i.test(a) ? ['Apple needs an app-specific password here, not your usual one. Make one at ', 'https://account.apple.com'] : /@(outlook|hotmail|live|msn)\.[a-z.]+$/i.test(a) ? ['Microsoft doesn\u2019t let programs like this one sign in with a password, so this may not work for email, and it has no calendars that this can use.'] : null;
const F = $('account').elements;
F.Address.oninput = () => {
  const l = special(F.Address.value.trim());
  $('hintMail').hidden = !l;
  if (l) { $('hintMail').replaceChildren(l[0]); if (l[1]) { const a = el('a', '', l[1].slice(8)); a.href = l[1]; a.target = '_blank'; a.rel = 'noopener'; $('hintMail').append(a, '.'); } }
};
function adding(on) {
  $('account').hidden = !on || !state.psions.length; $('addRow').hidden = on || !state.psions.length;
  if (on && state.psions.length) { $('account').scrollIntoView({ block: 'start' }); F.Address.focus(); }
}
$('addAccount').onclick = () => adding(true); $('notNow').onclick = () => adding(false);
F.Mail.onchange = () => { $('nameToo').hidden = !F.Mail.checked; };
$('account').onsubmit = trying(async e => {
  e.preventDefault();
  const v = {}, b = $('addIt'), done = [], wrong = [];
  for (const x of F) if (x.name) v[x.name] = x.type === 'checkbox' ? x.checked : x.type === 'password' ? x.value : x.value.trim();
  const { Mail, Calendars, Contacts, ...who } = v;
  if (!Mail && !Calendars && !Contacts) throw new Error('Tick what it\u2019s for: email, calendars or contacts');
  b.disabled = true; $('adding').textContent = 'Signing in\u2026';
  try {
    if (Mail) try { await api('mailadd', who); done.push('email'); } catch (x) { wrong.push(x.message); }
    if (Calendars || Contacts) {
      $('adding').textContent = 'Looking for calendars and contacts\u2026';
      try {
        const had = new Set(state.dates.accounts.map(a => a.id));
        await api('datesadd', who);
        state = await api('state?seen=-1', null, 'GET');
        const mine = state.dates.accounts.filter(a => !had.has(a.id)).flatMap(a => a.collections.map(c => ({ ...c, account: a.id })));
        for (const c of mine) if (c.on && !(c.card ? Contacts : Calendars)) await api('dateson', { ID: c.account, URL: c.url, On: false });
        if (Calendars && mine.some(c => !c.card)) done.push('calendars');
        if (Contacts && mine.some(c => c.card)) done.push('contacts');
        shownDates = '';
      } catch (x) { wrong.push(x.message); }
    }
    if (!done.length) throw new Error(wrong[0]);
    const s = upper(done.length > 1 ? done.slice(0, -1).join(', ') + ' and ' + done.at(-1) : done[0]) + (done.length > 1 || done[0] !== 'email' ? ' are ready' : ' is ready');
    const p = F.Psion.value; $('account').reset(); F.Psion.value = p; $('hintMail').hidden = true; $('nameToo').hidden = false; adding(false);
    if (wrong.length) await box(s, 'The rest didn\u2019t work. ' + wrong.join('. ') + '.', 'OK'); else say(s + (Mail ? '. Send and receive on the Psion collects your email' : ''));
  } finally { b.disabled = false; $('adding').textContent = ''; }
});

function change(a) {
  const d = $('accountBox'), f = d.querySelector('form');
  $('accountName').textContent = a.Address; f.elements.Name.value = a.Name; f.elements.Sign.value = a.Sign; f.elements.Password.value = '';
  d.returnValue = '';
  d.addEventListener('close', trying(async () => { if (d.returnValue) await api('mailset', { ID: a.ID, Name: f.elements.Name.value, Sign: f.elements.Sign.value, Password: f.elements.Password.value }); f.elements.Password.value = ''; }), { once: true });
  d.showModal(); f.elements.Name.focus();
}

// The places to look for words, how each is doing, and whether it's to be used.
let off = [], engines = [];
const looks = async (asking = false) => {
  let r;
  try { r = await api('looks', { On: asking }); } catch { return; }
  const row = (name, ticked, usable, how, bad, change) => {
    const l = document.createElement('li'), a = document.createElement('label'), c = document.createElement('input'), h = document.createElement('span');
    c.type = 'checkbox'; c.checked = ticked && usable; c.disabled = !usable; c.onchange = () => change(c.checked);
    a.append(c, ' ' + name); h.textContent = how; h.className = bad ? 'how bad' : 'how'; l.append(a, h);
    return l;
  };
  const when = (t) => new Date(t).toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
  $('places').replaceChildren(...r.places.map((p) => row(p.Name, p.On, p.Can, !p.Can ? (p.ID === 'searxng' ? 'Needs its address' : 'Needs a key') : !p.On ? '' : p.When.startsWith('0001') ? p.ID === 'frog' ? 'Only if there\u2019s nowhere else' : 'Not asked yet' :
    p.Wrong ? `At ${when(p.When)}: it ${p.Wrong}` : `Answered at ${when(p.When)}, in ${(p.Took / 1000).toFixed(1)} seconds`, p.Wrong && p.On, async (on) => { off = off.filter((x) => x !== p.ID); if (!on) off.push(p.ID); await saveWeb(); looks(); })));
  const usual = !$('searchWith').value, on = r.places.filter(p => p.On && p.Can), last = on.find(p => p.ID === 'frog');
  $('ownWay').hidden = !usual; $('otherWay').hidden = usual; $('otherName').textContent = $('searchWith').value === 'own' ? 'your own choice' : (r.places.find(p => p.ID === $('searchWith').value) || {}).Name || '';
  const listed = l => l.length > 1 ? l.slice(0, -1).join(', ') + ' and ' + l.at(-1) : l[0] || '', first = usual && on.some(p => p.ID === 'duck') ? ['duck', 'marginalia', 'wikipedia', 'wiby'] : on.map(p => p.ID);
  const firstly = on.filter(p => first.includes(p.ID)).map(p => p.Name), then = on.filter(p => !first.includes(p.ID)).map(p => p.Name);
  $('askedOf').textContent = !on.length ? 'nowhere, as they\u2019re all turned off' : `${listed(firstly)}, from this ${phone()}` + (then.length ? `, and to ${then.join(' or ')} if DuckDuckGo doesn\u2019t answer` : '');
  if (asking) { const did = on.filter(p => p !== last || !p.When.startsWith('0001')), good = did.filter(p => !p.Wrong && p.N), wide = good.some(p => ['duck', 'searxng', 'brave', 'open', 'frog', 'own'].includes(p.ID)); $('tried').textContent = !good.length ? 'Nothing\u2019s answering just now.' : wide ? `It\u2019s working: ${good.length} of ${did.length} answered.` : 'Only the small ones are answering just now, so it won\u2019t find everything.'; }
  const all = r.inside || [];
  $('insideBox').hidden = !all.length;
  $('inside').replaceChildren(...all.map((p) => row(p.Name, p.On, true, p.On && p.Wrong ? p.Wrong : '', true, async (on) => { p.On = on; engines = all.filter((x) => x.On).map((x) => x.Name); await saveWeb(); looks(); })));
};
$('tryAll').onclick = async () => { const b = $('tryAll'); b.disabled = true; b.textContent = 'Asking them\u2026'; await looks(true); b.disabled = false; b.textContent = 'Check that it\u2019s working'; };

const region = ((/-([A-Z]{2})\b/.exec(navigator.language) || [])[1]) || '';        // whose websites come first
let webLoaded = false;                               // what's being typed isn't changed under anyone
function loadWeb() {
  const w = state.web;
  webLoaded = true;
  $('pictures').checked = w.pictures; $('downloads').checked = w.files; $('heavy').checked = w.heavy; $('homePages').checked = w.home; const own = (w.search || '').includes('%s') && !w.search.includes('frogfind.com'); $('search').value = own ? w.search : ''; $('searchWith').value = own ? 'own' : (w.search || '').includes('%s') ? '' : w.search || ''; $('ownSearch').hidden = !own; $('brave').value = w.brave || ''; $('marginalia').value = w.marginalia || ''; $('searxng').value = w.searxng || ''; $('blocked').value = w.blocked; $('keepFound').checked = !w.afresh; off = w.off || []; engines = w.engines || []; if (region && w.country !== region) saveWeb().then(() => looks()); else looks();
}
const saveWeb = trying(async () => { await api('web', { Web: { country: region, search: $('searchWith').value === 'own' ? $('search').value : $('searchWith').value, brave: $('brave').value, marginalia: $('marginalia').value, searxng: $('searxng').value, off, engines, afresh: !$('keepFound').checked, pictures: $('pictures').checked, files: $('downloads').checked, heavy: $('heavy').checked, home: $('homePages').checked, blocked: $('blocked').value } }); return true; });
$('searchWith').onchange = () => { const v = $('searchWith').value; $('ownSearch').hidden = v !== 'own'; if ((v === 'searxng' || v === 'brave' || v === 'marginalia') && !$(v).value) { $(v).focus(); say('That one needs what goes in this box first'); } else if (v !== 'own') saveWeb().then(ok => ok && looks()); };
$('useOwn').onclick = async () => { $('searchWith').value = ''; $('ownSearch').hidden = true; if (await saveWeb()) { say('Psiren\u2019s search is back'); looks(); } };
$('webSave').onclick = $('searchSave').onclick = async () => { if (await saveWeb()) { say('Saved'); looks(); } };
for (const n of ['pictures', 'downloads', 'heavy', 'homePages', 'keepFound']) $(n).onchange = saveWeb;

// ---- going round. Each page has its place after the #, so that Back works

const TITLES = { filesTab: 'Files', webTab: 'Web', mailTab: 'Accounts', backTab: 'Back up', options: 'Settings', connect: 'Connect a Psion', guide: 'Setting up' };
let at = 'homeTab', opened = false;
function shows(n) {
  if (n !== 'homeTab' && !TITLES[n]) n = 'homeTab';
  if (n === 'webTab' && webLoaded) looks();
  at = n;
  for (const m of ['homeTab', ...Object.keys(TITLES)]) $(m).hidden = m !== n;
  $('bar').hidden = n === 'homeTab'; $('title').textContent = TITLES[n] || '';
  for (const b of $('tabs').children) if (b.dataset.tab === n) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current');
  $('main').scrollTop = 0;
  if (n === 'connect') { const none = !(state.psions || []).length; $('byCable').open = $('byAir').open = none; $('stuck').open = false; }
  if (state.psions) { guiding(state); plugged(state); }
}
function go(n, part) {
  if (at !== n) { shows(n); history.pushState(null, '', '#' + n); }
  if (part) $(part).scrollIntoView();
}
addEventListener('popstate', () => { const n = location.hash.slice(1) || 'homeTab'; shows(n === 'guide' ? 'homeTab' : n); });
for (const b of $('tabs').children) b.onclick = () => go(b.dataset.tab);
for (const b of document.querySelectorAll('[data-go]')) b.onclick = () => go(b.dataset.go, b.dataset.at);
$('join').onclick = () => go('connect');
$('myself').onclick = () => go('connect');

// ---- the diary and contacts

let shownDates = '';
function dates(s) {
  const d = s.dates;
  $('datesAuto').checked = d.auto;
  $('datesOld').hidden = !s.connected || s.speaks >= 2;
  const now = JSON.stringify([d, s.psions, s.accounts, s.here, s.tidying]);
  if (now === shownDates) return;
  shownDates = now;
  const mine = s.psions.filter(p => d.accounts.some(a => a.psion === p.ID));
  $('datesAutoLabel').hidden = $('noDates').hidden = false; if (mine.length) $('noDates').hidden = true; else $('datesAutoLabel').hidden = true;
  $('dates').replaceChildren(...mine.map(p => {
    const l = d.accounts.filter(a => a.psion === p.ID), how = d.psions[p.ID] || {}, here = p.ID === s.here;
    const b = el('div', 'group', el('h3', '', p.Name));
    const go = button(s.tidying && here ? 'Working\u2026' : 'Sync now', sync, p.Name);
    go.disabled = !here || s.tidying;
    const last = !how.last || how.last.startsWith('0001') ? 'Not done yet' : 'Last done ' + ago(how.last);
    b.append(el('div', 'thing', el('div', 'about', el('span', 'note', last + (here ? '' : '. Choose Link on the Psion to start'))), go));
    if (how.trouble) b.append(el('p', 'warn', how.trouble + '.'));
    if (how.ask) b.append(el('p', 'warn', how.ask, ' ', button('Yes, delete them', () => sync(true), p.Name)));
    for (const n of how.said || []) b.append(el('p', 'note', n + '.'));
    for (const a of l) {
      b.append(el('div', 'thing', el('div', 'about', el('b', '', a.name)), button('Remove', async () => { if (await box(`Remove ${a.name}?`, 'Nothing\u2019s deleted, online or on the Psion: they just won\u2019t be kept the same.', 'Remove')) await api('datesdel', { ID: a.id }); }, a.name)));
      for (const c of a.collections) {
        const i = el('input'); i.type = 'checkbox'; i.checked = c.on;
        i.onchange = trying(() => api('dateson', { ID: a.id, URL: c.url, On: i.checked }));
        b.append(el('label', 'in', i, ` ${c.name} `, el('span', 'note', (c.card ? 'contacts' : 'calendar') + (c.readOnly ? ', can\u2019t be changed from here' : ''))));
      }
    }
    for (const card of [false, true]) {
      const can = l.flatMap(a => a.collections).filter(c => !!c.card === card && c.on && !c.readOnly);
      if (can.length < 2) continue;
      const pick = el('select');
      pick.replaceChildren(...can.map(c => new Option(c.name, c.url)));
      pick.value = card ? how.contacts : how.entries;
      pick.onchange = trying(() => api('datesinto', { Psion: p.ID, URL: pick.value, Card: card }));
      b.append(el('label', '', card ? 'New contacts from the Psion go in' : 'New entries from the Psion go in', pick));
    }
    return b;
  }));
}
const sync = trying(async sure => {
  const r = await api('datesnow', { Sure: sure === true });
  const n = (k, w) => `${k} ${k === 1 ? 'change' : 'changes'} ${w}`;
  if (!r.Ask) say(r.Here + r.There ? `Done: ${n(r.Here, 'on the Psion')} and ${n(r.There, 'online')}` : 'Done: they were the same already');
});
$('datesAuto').onchange = trying(() => api('datesauto', { on: $('datesAuto').checked }));
trying(() => api('zone', { Zone: Intl.DateTimeFormat().resolvedOptions().timeZone }))();       // for the times in calendars

// ---- files

const PICTURES = { folder: 'M2 5h8l2 2h10v13H2z', file: 'M5 2h9l5 5v15H5zM14 3v5h4z' };
function picture(kind) {
  const s = document.createElementNS('http://www.w3.org/2000/svg', 'svg'), p = document.createElementNS('http://www.w3.org/2000/svg', 'path');
  s.setAttribute('viewBox', '0 0 24 24'); s.setAttribute('aria-hidden', 'true'); p.setAttribute('d', PICTURES[kind]); s.append(p);
  return s;
}
function el(name, className, ...inside) { const e = document.createElement(name); if (className) e.className = className; e.append(...inside); return e; }
function button(label, f, about) { const b = el('button', 'plain', label); if (about) b.setAttribute('aria-label', label + ' ' + about); b.onclick = trying(f); return b; }
const inside = n => folder ? folder + '/' + n : n;

const list = trying(async () => {
  const here = folder;
  const got = await api('list?path=' + encodeURIComponent(here), null, 'GET').catch(e => { if (here) { folder = ''; list(); } throw e; });
  if (here !== folder) return;
  files = got;
  const steps = folder ? folder.split('/') : [];
  $('where').replaceChildren(...['The card', ...steps].map((n, i) => { const b = el('button', '', n); b.onclick = () => { folder = steps.slice(0, i).join('/'); list(); }; return el('li', '', b); }));
  $('list').replaceChildren(...files.map(f => {
    let name = f.name;
    if (f.folder) { name = el('button', '', f.name); name.onclick = () => { folder = inside(f.name); list(); }; }
    const row = el('div', f.folder ? 'file' : 'file plainFile', picture(f.folder ? 'folder' : 'file'), el('span', 'name', name),
      el('span', 'num', f.folder ? '' : howBig(f.size)), el('span', 'when', f.when.startsWith('0001') ? '' : new Date(f.when).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' })),
      el('span', 'does', button('Save', () => save(f), f.name), button('Rename', () => rename(f), f.name), button('Delete', () => gone(f), f.name)));
    row.children[1].title = f.name;
    return row;
  }));
  if (!files.length) $('list').append(el('p', 'empty', 'There\u2019s nothing in here.'));
});

async function working(f) {
  if (busy) { say('Something\u2019s still being copied'); return; }
  busy = true;
  stopping = new AbortController();
  try { return await f(stopping.signal); }
  catch (e) { if (e.name === 'AbortError') say('Stopped'); else throw e; }
  finally { busy = false; stopping = null; }
}
$('stop').onclick = () => stopping && stopping.abort();

// The whole card, and Psiren itself.
const long = async (what, body, signal) => {
  const r = await fetch('/api/' + what, { method: 'POST', signal, body: JSON.stringify(body) }), v = await r.json();
  if (!r.ok) throw new Error(v.error);
  return v;
};
const several = n => n === 1 ? '1 file' : `${n} files`;
$('backUp').onclick = trying(() => working(async signal => {
  const r = await long('backup', {}, signal);
  say(!r.Copied && !r.Gone ? 'Nothing had changed since the last backup' : `Backed up: ${several(r.Copied)} copied${r.Same ? `, and ${several(r.Same)} hadn\u2019t changed` : ''}`);
}));
$('putBack').onclick = trying(async () => {
  const how = await choose('Put the backup back on the card?', 'Nothing on the card is deleted either way.', [['missing', 'Only what\u2019s missing'], ['all', 'Everything, over what\u2019s there']]);
  if (how) await working(async signal => {
    try {
      const r = await long('putback', { Sure: how === 'all' }, signal), kept = (r.Kept || []).length;
      say((r.Copied ? `${several(r.Copied)} put back` : 'Nothing needed putting back') + (kept ? `. ${several(kept)} on the card ${kept === 1 ? 'is' : 'are'} different, and ${kept === 1 ? 'was' : 'were'} left alone` : ''));
    } finally { list(); }
  });
});
$('showBackup').onclick = trying(() => api('saves', { On: true }));
$('update').onclick = trying(async () => {
  if (!await box('Update Psiren on this Psion?', (state.info.mains ? '' : 'It\u2019s on batteries, so be sure that they aren\u2019t nearly flat. ') + 'It takes a few minutes. Your files aren\u2019t touched, and the Psiren that\u2019s there goes on working until the new one has all arrived and been checked.', 'Update it')) return;
  await working(async signal => { await long('update', {}, signal); await box('The new Psiren is on the card', 'To change to it: press the Psion\u2019s reset button, and start Psiren again as usual.', 'OK'); });
});

const save = f => working(async signal => {
  const r = await fetch('/api/save', { method: 'POST', signal, body: JSON.stringify({ path: inside(f.name), folder: f.folder }) }), v = await r.json();
  if (!r.ok) throw new Error(v.error);
  say(`${v} is in ${state.saves}`);
});
async function rename(f) {
  const n = await box('Rename ' + f.name, '', 'Rename', f.name);
  if (n && n !== f.name) { await api('rename', { path: inside(f.name), to: n }); list(); }
}
async function gone(f) {
  if (await box(`Delete ${f.name}?`, f.folder ? 'Everything in it goes too. It can\u2019t be undone.' : 'It can\u2019t be undone.', 'Delete')) { await api('delete', { path: inside(f.name), folder: f.folder }).finally(list); }
}
$('fresh').onclick = trying(async () => { const n = await box('New folder', '', 'Make it', ''); if (n) { await api('folder', { path: inside(n) }); list(); } });

// all: [where it goes, below this folder, and the file]
const send = all => working(async signal => {
  if (!all.length) return;
  const base = folder, have = new Map(files.map(f => [f.name.toLowerCase(), f]));
  const there = all.filter(([p]) => !p.includes('/') && have.has(p.toLowerCase()));
  if (there.length && !await box(there.length === 1 ? `Replace ${there[0][0]}?` : `Replace ${there.length} files?`, 'There\u2019s one with that name on the card already.', 'Replace')) all = all.filter(x => !there.includes(x));
  const made = new Set([...have.values()].filter(f => f.folder).map(f => f.name.toLowerCase()));
  let sent = 0;
  try {
    for (const [i, [p, file]] of all.entries()) {
      const steps = p.split('/');
      for (let k = 1; k < steps.length; k++) {
        const d = steps.slice(0, k).join('/');
        if (made.has(d.toLowerCase())) continue;
        made.add(d.toLowerCase());
        await api('folder', { path: (base ? base + '/' : '') + d }).catch(() => {});       // it may be there already
      }
      const q = new URLSearchParams({ path: (base ? base + '/' : '') + p, when: file.lastModified, last: i === all.length - 1 ? 'yes' : '' });
      const r = await fetch('/api/put?' + q, { method: 'PUT', body: file, signal }), v = await r.json();
      if (!r.ok) throw new Error(`${file.name}: ${v.error}`);
      sent++;
    }
    if (sent) say(sent === 1 ? `${all[0][1].name} is on the Psion` : `${sent} files are on the Psion`);
  } finally { list(); }
});
$('up').onclick = () => $('pick').click();
$('pick').onchange = trying(async () => { const l = [...$('pick').files].map(f => [f.name, f]); $('pick').value = ''; await send(l); });

async function walk(e, at, out) {
  if (e.isFile) { out.push([at + e.name, await new Promise((y, n) => e.file(y, n))]); return; }
  const r = e.createReader();
  for (let l; (l = await new Promise((y, n) => r.readEntries(y, n))).length;) for (const x of l) if (!x.name.startsWith('.')) await walk(x, at + e.name + '/', out);
}
addEventListener('dragover', e => { e.preventDefault(); if (state.connected) $('list').classList.add('over'); });
addEventListener('dragleave', e => { if (!e.relatedTarget) $('list').classList.remove('over'); });
addEventListener('drop', trying(async e => {
  e.preventDefault(); $('list').classList.remove('over');
  if (!state.connected) return;
  go('filesTab');
  const l = [...e.dataTransfer.items].map(i => i.webkitGetAsEntry()).filter(Boolean), out = [];
  for (const x of l) await walk(x, '', out);
  await send(out);
}));

// ---- the rest

$('port').onchange = trying(() => api('serial', { port: $('port').value }));
$('pair').onclick = trying(() => api('code'));
$('clock').onclick = trying(async () => { await api('clock'); say('The Psion\u2019s clock is right now'); });
$('backAuto').onchange = trying(() => api('backauto', { on: $('backAuto').checked }));
$('modem').onchange = trying(() => api('modem', { on: $('modem').checked }));
$('internet').onchange = trying(() => api('internet', { on: $('internet').checked }));
$('wifi').onchange = trying(() => api('wifi', { on: $('wifi').checked }));
$('stay').onchange = trying(() => api('stay', { on: $('stay').checked }));
$('reveal').onclick = trying(() => api('saves'));
$('quit').onclick = trying(async () => { await api('quit'); window.close(); });
shows('homeTab');
if (location.hash) history.replaceState(null, '', location.pathname);
watch();
