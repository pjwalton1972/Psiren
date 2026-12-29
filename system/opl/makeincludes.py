#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Makes includes.inc: the names and numbers that OPL programs INCLUDE, and what each OPX takes and gives back, from OpoLua's copies:
#   makeincludes.py OPOLUA > includes.inc
import os, re, sys, zlib
R = sys.argv[1] + '/core/src/includes/'
parts, sigs = {}, []
for f, n in (('const_oph', 'const.oph'), ('system_oxh', 'system.oxh'), ('date_oxh', 'date.oxh'), ('bmp_oxh', 'bmp.oxh'), ('systinfo_oxh', 'systinfo.oxh'), ('buffer_oxh', 'buffer.oxh'), ('dbase_oxh', 'dbase.oxh'),
             ('sysram1_oxh', 'sysram1.oxh'), ('printer_oxh', 'printer.oxh'), ('toolbar_oph', 'toolbar.oph')):
    t = open(R + f + '.lua').read(); t = t[t.index('[[') + 2:t.rindex(']]')]
    o = []
    for l in t.replace('\r', '').split('\n'):
        l = re.sub(r'(?i)(^|[\s:])rem(\s.*)?$', '', l).strip()          # only what's in it, and none of what's said about it
        if l: o.append(re.sub(r'\s*([=,])\s*', r'\1', re.sub(r'\s+', ' ', l)))
    parts[n] = '\n'.join(o) + '\n'
    m = re.search(r'(?i)declare opx (\w+),', parts[n])
    if m:
        d = {}
        for q in re.finditer(r'(?m)^(\w+)([%&$]?):\s*(?:\(([^)]*)\))?\s*:\s*(\d+)', parts[n]):
            a = ''
            for x in (q[3] or '').split(','):
                x = x.strip()
                if x: a += ('&' if x.upper().startswith('BYREF') else x[-1] if x[-1] in '%&$' else 'f')
            d[int(q[4])] = (q[2] or 'f') + a
        sigs.append((m[1].upper(), d))
# And what was a module on the Psion, which is this one's own, for making when it's asked for.
for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'toolbar.opl')):
    l = l.strip()
    if not l.upper().startswith('REM '): parts['toolbar.opl'] = parts.get('toolbar.opl', '') + l + '\n'
b = ''.join(f'\f{n}\n{t}' for n, t in parts.items()).encode()
c = zlib.compressobj(9, zlib.DEFLATED, -15); z = c.compress(b) + c.flush()
print('// Made by makeincludes.py. The numbers are from OpoLua, copyright (c) 2021-2026 Jason Morley and Tom Sutcliffe, MIT licence, which has them from the Psion.')
print(f'constexpr uint32_t INCLUDES_WHOLE = {len(b)};\nconst uint8_t INCLUDES[] = {{{",".join(map(str, z))}}};')
print('// What each procedure of an OPX gives back, and then what it takes, for each of its numbers from 1.')
print('struct Takes { const char* name; const char* procedures; };\nconst Takes OPXS[] = {')
for n, d in sigs: print(f'    {{"{n}", "{" ".join(d.get(i, "?") for i in range(1, max(d) + 1))}"}},')
print('};')
