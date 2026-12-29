#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Makes codes.inc, OPL's operation codes and words, from OpoLua's tables (https://github.com/inseven/opolua, MIT licence): makecodes.py OPOLUA > codes.inc
import re, sys
R = sys.argv[1] + '/core/src/'
def tab(f, names):
    s = open(R + f).read(); d = {}
    for n in names:
        b = s[s.index(f'\n{n} = {{'):]; b = b[:b.index('\n}')]
        for c, v in re.findall(r'\[0[xX]([0-9A-Fa-f]+)\]\s*=\s*"(\w+)"', b): d[int(c, 16)] = v
    return {k: v for k, v in d.items() if not v.startswith('Illegal')}
ops, fns = (tab(f, ['codes_s3', 'codes_s3a', 'codes_s5']) for f in ('ops.lua', 'fns.lua'))
print('// Made by makecodes.py from the tables in OpoLua, copyright (c) 2021-2026 Jason Morley and Tom Sutcliffe, MIT licence.')
print('enum Op : uint16_t {', ', '.join(f'O_{v} = 0x{k:X}' for k, v in sorted(ops.items())), '};')
print('enum Fn : uint8_t {', ', '.join(f'F_{v} = 0x{k:X}' for k, v in sorted(fns.items())), '};')
T = dict(Int='%', Long='&', Float='f', String='$', IntPtr='&', IntVariable='i', LongVariable='l', FloatVariable='d', StringVariable='s', AddressOfAny='A', AddressOfInt='I', AddressOfLong='L',
         AddressOfFloat='D', AddressOfString='S', AddressOfIntArray='J', AddressOfLongArray='K', AddressOfFloatArray='E', AddressOfStringArray='T')
c = open(R + 'compiler.lua').read(); c = c[c.index('\nCallables = {'):]; c = c[:c.index('\n}')]
byname = {v: k for k, v in ops.items()}, {v: k for k, v in fns.items()}
rows = []
for name, kind, rest in re.findall(r'^    \[?"?([A-Z0-9$]+)"?\]? = (Fn|Op|SpecialFn|SpecialOp)\((.*)\),(?: *--.*)?$', c, re.M):
    fn, special = 'Fn' in kind, 'Special' in kind
    code = 0
    if not special:
        op = re.match(r'"(\w+)", *', rest); rest = rest[op.end():]
        code = byname[fn].get(op[1])
        if code is None: continue
    args, mask, qual, has = '', 0, 0, False
    m = re.match(r'\{([^{}]*(?:\{[^{}]*\})?[^{}]*)\}', rest)
    if m:
        has = True; a = m[1]; rest = rest[m.end():]
        n = re.search(r'numParams *= *\{([^}]*)\}', a)
        if n:
            for x in n[1].split(','): mask |= 1 << int(x)
        q = re.search(r'qualifierRule *= *(\w+)(?:\((\d)\))?', a)
        if q: qual = {'qN': 1, 'fixed': 1 + int(q[2] or 0), 'q_20_41': 10, 'q_30_51': 11}[q[1]]
        args = ''.join(T[x.strip()] for x in re.split(r'numParams|qualifierRule', a)[0].split(',') if x.strip())
    r = re.search(r'(\w+)\s*$', rest)
    if fn: ret = T[r[1]]
    else: ret = ' '
    rows.append((name, code, 'S' if special else 'N', ret, args if has else '-', mask, qual))
rows.append(('GBUTTON', byname[0]['gButton'], 'N', ' ', '$%%%%&&%', 0b111100000, 6))
rows = [r for r in rows if not (r[0] == 'GBUTTON' and r[2] == 'S')]
print('struct Word { const char* name; const char* args; uint16_t code, counts; char special, result; uint8_t rule; };')
print('const Word WORDS[] = {'); 
for n, code, sp, ret, args, mask, qual in sorted(rows): print(f'    {{"{n}", "{args}", 0x{code:X}, 0x{mask:X}, \'{sp}\', \'{ret}\', {qual}}},')
print('};')
