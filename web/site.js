// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The clock, and Psiren's own keys: the arrows go round the home screen, and Esc goes back to it. The site's all there without this.
'use strict';
{
  const clocks = document.querySelectorAll('time[data-now]'), day = document.getElementById('day'), date = document.getElementById('date');
  const tick = () => {
    const n = new Date(), t = `${String(n.getHours()).padStart(2, '0')}:${String(n.getMinutes()).padStart(2, '0')}`;
    clocks.forEach(c => { c.textContent = t; });
    if (day) { day.textContent = n.toLocaleDateString('en-GB', { weekday: 'long' }); date.textContent = n.toLocaleDateString('en-GB', { day: 'numeric', month: 'long', year: 'numeric' }); }
    setTimeout(tick, 60100 - n.getSeconds() * 1000 - n.getMilliseconds());
  };
  tick();
  const tiles = [...document.querySelectorAll('.tiles a')], stage = document.getElementById('stage');
  addEventListener('keydown', e => {
    if (e.ctrlKey || e.metaKey || e.altKey || e.defaultPrevented || stage && stage.contains(e.target)) return;
    if (e.key === 'Escape' && !tiles.length && !document.fullscreenElement) location.href = 'index.html';
    const at = tiles.indexOf(document.activeElement), wide = tiles.length ? getComputedStyle(tiles[0].parentElement).gridTemplateColumns.split(' ').length : 0;
    const by = { ArrowRight: 1, ArrowLeft: -1, ArrowDown: wide, ArrowUp: -wide }[e.key];
    if (!by || !tiles.length || at < 0 && scrollY > innerHeight / 2) return;
    const to = at < 0 ? 0 : at + by;
    if (tiles[to]) { e.preventDefault(); tiles[to].focus(); }
  });
  // Which of them you're reading about, in the list beside them.
  const list = [...document.querySelectorAll('.list a')];
  if (list.length) {
    const mark = () => {
      const top = 140, all = list.map(a => document.querySelector(a.getAttribute('href')));
      let i = all.findLastIndex(s => s.getBoundingClientRect().top < top); if (i < 0) i = 0;
      if (innerHeight + scrollY >= document.documentElement.scrollHeight - 4) i = all.length - 1;
      if (list[i].hasAttribute('aria-current')) return;
      list.forEach((a, j) => j === i ? a.setAttribute('aria-current', 'true') : a.removeAttribute('aria-current'));
      const n = list[i].parentElement; n.scrollTo({ left: list[i].offsetLeft - n.clientWidth / 3, top: list[i].offsetTop - n.clientHeight / 2 });
    };
    addEventListener('scroll', mark, { passive: true }); mark();
  }
}
