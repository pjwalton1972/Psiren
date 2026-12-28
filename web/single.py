#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
"""single.py FOLDER: makes one.html there, which has everything else that's there inside it."""
import base64, json, os, sys
at = lambda n: os.path.join(sys.argv[1], n)
read = lambda n: open(at(n), encoding='utf-8').read()
h = read('index.html').replace('<link rel="stylesheet" href="psiren.css">', '<style>' + read('psiren.css') + '</style>')
every = json.dumps({n: base64.b64encode(open(at(n), 'rb').read()).decode() for n in ('psiren.bin', 'card.bin', 'psion.wasm')})
for n in ('psion.js', 'page.js'):
    tag = f'<script src="{n}"></script>'
    assert tag in h
    h = h.replace(tag, ('<script>window.PSIREN_ONE = ' + every + '</script>\n' if n == 'psion.js' else '') + '<script>' + read(n).replace('</script', '<\\/script') + '</script>')
open(at('one.html'), 'w', encoding='utf-8').write(h)
