#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
"""Makes games.inc, the games that come with Psiren, from the files beside this: their programs and their icons."""
import os
here = os.path.dirname(os.path.abspath(__file__))
def text(f): return open(os.path.join(here, f)).read().rstrip('\n') + '\n'
print('// Made by makegames.py: change the files beside it instead.')
for name, files in {'cards': ['cards.pas'], 'patience': ['patience.pas', 'patience.icn'], 'freecell': ['freecell.pas', 'freecell.icn'], 'mines': ['mines.opl', 'mines.icn']}.items():
    for f in files:
        t = text(f)
        assert ')~"' not in t and t.isascii()
        print('const char %s[] = R"~(%s)~";' % (f.replace('.', '_').upper(), t))
