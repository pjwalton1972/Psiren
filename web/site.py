#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
"""site.py OUT: the website, from pages/. Each begins with what it's called and a sentence about it, and gets what they all have."""
import html, os, re, shutil, sys
here, out = os.path.dirname(os.path.abspath(__file__)), sys.argv[1]
AT = 'https://psiren-os.com/'
# On a square of 24: the strip's
I = {'home': 'M7 20 5 7M11 17 10.500 3M14.500 17 16.500 4M17.500 19 21.500 7M9.500 19.500a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0', 'try': 'M3 4h18v12H3zM10 7.500v5l4.500-2.500zM8 20h8', 'tour': 'M4 4h6v6H4zM14 4h6v6h-6zM4 14h6v6H4zM14 14h6v6h-6z',
     'download': 'M12 3v11M7.500 10 12 14.500 16.500 10M4 15v5h16v-5', 'link': 'M2 5h9v7H2zM13 12h9v7h-9zM6.500 12v4.500H13', 'real': 'M4 4h16v8H4zM2.500 13h19L23 20H1zM6 16.500h12', 'help': 'M5 3h14v18H5zM9.500 9a2.500 2.500 0 1 1 3.500 2.300c-.700.400-1 .800-1 1.700M12 16v1.500'}
STRIP = [('index', 'home', 'Home'), ('try', 'try', 'Try it'), ('tour', 'tour', 'Tour'), ('download', 'download', 'Get it'), ('link', 'link', 'Link'), ('real', 'real', '5mx'), ('help', 'help', 'Help')]
def page(name):
    s = open(os.path.join(here, 'pages', name + '.html'), encoding='utf-8').read()
    m = re.match(r'<!-- (.+?) \| (.+?) -->\n', s); title, about = m[1], m[2]; s = s[m.end():]
    head, _, s = s.rpartition('<!-- body -->\n')
    strip = ''.join(f'<a href="{n}.html"{" aria-current=page" if n == name else ""}><svg viewBox="0 0 24 24" aria-hidden="true"><path d="{I[i]}"/></svg>{t}</a>' for n, i, t in STRIP)
    bar = '' if name == 'index' else f'<header class="bar"><h1>{html.escape(title)}</h1><time data-now aria-hidden="true"></time></header>\n'
    whole = 'Psiren - a new system for the Psion Series 5mx' if name == 'index' else f'{title} - Psiren'
    body, scripts = (s.split('<!-- scripts -->\n') + [''])[:2]
    return f'''<!DOCTYPE html>
<html lang="en-GB">
<head>
<meta charset="utf-8">
<title>{html.escape(whole)}</title>
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="description" content="{html.escape(about)}">
<meta property="og:title" content="{html.escape(whole)}"><meta property="og:description" content="{html.escape(about)}"><meta property="og:image" content="{AT}shots/home.png"><meta property="og:type" content="website">
<link rel="canonical" href="{AT}{'' if name == 'index' else name + '.html'}">
<link rel="icon" href="icon.svg" type="image/svg+xml"><meta name="theme-color" content="#101410">
<link rel="stylesheet" href="site.css">
{head}</head>
<body>
<a class="skip" href="#main">Skip to the page</a>
{bar}<main id="main">
{body.strip()}
</main>
<nav class="strip" aria-label="Pages">{strip}</nav>
<script src="site.js"></script>
{scripts}</body>
</html>
'''
for n in sorted(os.listdir(os.path.join(here, 'pages'))):
    open(os.path.join(out, n), 'w', encoding='utf-8').write(page(n[:-5]))
for f in ('site.css', 'site.js', 'psiren.css', 'page.js', 'icon.svg'): shutil.copy(os.path.join(here, f), out)
for d in ('fonts', 'shots'): shutil.copytree(os.path.join(here, d), os.path.join(out, d), dirs_exist_ok=True)
