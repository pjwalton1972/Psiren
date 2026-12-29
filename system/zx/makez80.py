#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
"""Writes the Spectrum's Z80 for the ARM710T: makez80.py > z80.S

Each instruction has 64 bytes to itself, and any more of it is elsewhere, so going to the next is only a sum. There's a table for those
with nothing in front, and one each for CB, ED, and DD and FD, which are the same but for which of IX and IY they mean. While it runs:

  r4  where the next one is, as an address of our own       r9  BC    r10 DE    r11 HL    lr  SP
  r5  how many cycles are left                              r12 the first table, with those that flags come from just below it
  r6  A          r7  F                                      sp  the Cpu, whose order is in z80.h
  r8  the memory: 64 KB, and a little of its beginning again, for what goes off the end

r5 is only looked at when it goes somewhere else: with nothing left, that makes what comes next look like FF, which is where that's
seen to. What's seldom used is left to Cpu::step()."""
LEFT, PC, MEM, IX, IY, WHICH, A2, F2, BC2, DE2, HL2, IFF, IM, I, STACK = 0, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 84
# Tables of flags, below the first table: S and Z and 5 and 3; those and parity; after adding, after taking away (from its middle), and after adding or taking one.
SZP, UP, DOWN, ADD, SUB = 0x1000, 0xF00, 0xE00, 0x800, 0x400
REGS = 'r5, r6, r7, r9, r10, r11, lr'
MAIN, CB, ED, XY = 0, 1, 2, 3
slots, count, rest = {}, 0, []

class Op:
    def __init__(self, table, code, cycles):
        global count
        self.l, self.out, self.table, self.code, self.cycles = [], [], table, code, cycles
        count += 1; self.n = count
        slots[table, code] = self
        if cycles: self.o(f'sub r5, r5, #{cycles}')
    def o(self, *s): self.l += s
    def later(self, *s): self.out += s
    def next(self, look=False):
        self.o('ldrb r0, [r4], #1')
        if look: self.o('orr r0, r0, r5, lsr #24')
        self.o('add pc, r12, r0, lsl #6')
    def lab(self, s): return f'{s}{self.n}'
    # ---- registers, by their number in the instruction. 6 is the memory at HL.
    def get(self, r, t):
        if r == 7: return 'r6'
        self.o([f'mov {t}, r9, lsr #8', f'and {t}, r9, #255', f'mov {t}, r10, lsr #8', f'and {t}, r10, #255', f'mov {t}, r11, lsr #8', f'and {t}, r11, #255', f'ldrb {t}, [r8, r11]'][r])
        return t
    def put(self, r, v):             # v is a byte
        if r == 7:
            if v != 'r6': self.o(f'mov r6, {v}')
        elif r == 6: self.store('r11', v)
        else:
            p = ('r9', 'r10', 'r11')[r >> 1]
            self.o(*((f'bic {p}, {p}, #255', f'orr {p}, {p}, {v}') if r & 1 else (f'and {p}, {p}, #255', f'orr {p}, {p}, {v}, lsl #8')))
    def store(self, a, v): self.o(f'cmp {a}, #0x4000', f'strcsb {v}, [r8, {a}]')        # not in the ROM
    def imm(self, t): self.o(f'ldrb {t}, [r4], #1')
    def imm16(self, t='r1', u='r2'): self.o(f'ldrb {t}, [r4], #1', f'ldrb {u}, [r4], #1', f'orr {t}, {t}, {u}, lsl #8')
    def load16(self, d, a, u='r2'): self.o(f'add {u}, r8, {a}', f'ldrb {d}, [{u}]', f'ldrb {u}, [{u}, #1]', f'orr {d}, {d}, {u}, lsl #8')
    def store16(self, a, v, u='r2', w='r0'):
        self.o(f'add {u}, r8, {a}', f'cmp {a}, #0x4000', f'strcsb {v}, [{u}]', f'add {w}, {a}, #1', f'cmp {w}, #0x4000', f'mov {w}, {v}, lsr #8', f'strcsb {w}, [{u}, #1]')
    def push(self, v, u='r2'): self.o('subs lr, lr, #2', 'addmi lr, lr, #0x10000', f'add {u}, r8, lr', 'cmp lr, #0x4000', f'strcsb {v}, [{u}]', f'movcs r0, {v}, lsr #8', f'strcsb r0, [{u}, #1]')
    def pop(self, d, u='r2'): self.load16(d, 'lr', u); self.o('add lr, lr, #2', 'bic lr, lr, #0x10000')
    def index(self, d='r1'):         # IX or IY, and where that is in r2
        self.o(f'ldr r2, [sp, #{WHICH}]', f'ldr {d}, [r2]')
    def near(self, d='r1'):          # what's so far from it
        self.index(d); self.o('ldrsb r2, [r4], #1', f'add {d}, {d}, r2', f'mov {d}, {d}, lsl #16', f'mov {d}, {d}, lsr #16')

PAIR = ('r9', 'r10', 'r11', 'lr')
TESTS = [(0x40, 'eq'), (0x40, 'ne'), (1, 'eq'), (1, 'ne'), (4, 'eq'), (4, 'ne'), (0x80, 'eq'), (0x80, 'ne')]         # NZ Z NC C PO PE P M
NOT = {'eq': 'ne', 'ne': 'eq'}

def alu(p, how, v):                  # spoils r0 to r3
    if how in (4, 5, 6):
        p.o(f'{("and", "eor", "orr")[how - 4]} r6, r6, {v}', f'sub r0, r12, #{SZP}', 'ldrb r7, [r0, r6]')
        if how == 4: p.o('orr r7, r7, #0x10')
        return
    if how in (0, 1):
        if how: p.o('and r0, r7, #1')
        p.o(f'add r1, r6, {v}')
        if how: p.o('add r1, r1, r0')
        p.o(f'sub r0, r12, #{ADD}')
    else:
        if how == 3: p.o('and r0, r7, #1')
        p.o(f'sub r1, r6, {v}')
        if how == 3: p.o('sub r1, r1, r0')
        p.o(f'sub r0, r12, #{SUB}')
    p.o(f'eor r2, r6, {v}', 'eor r2, r2, r1', 'ldrb r7, [r0, r1]')
    if how == 7: p.o('bic r7, r7, #0x28', f'and r0, {v}, #0x28', 'orr r7, r7, r0')
    else: p.o('and r6, r1, #255')
    p.o('and r3, r2, #0x10', 'orr r7, r7, r3', 'add r2, r2, #0x80', 'tst r2, #0x100', 'orrne r7, r7, #4')
def one(p, v, down):                 # v and one more, or one fewer
    p.o(f'{"sub" if down else "add"} {v}, {v}, #1', f'and {v}, {v}, #255', f'sub r0, r12, #{DOWN if down else UP}', f'ldrb r0, [r0, {v}]', 'and r7, r7, #1', 'orr r7, r7, r0')
def add16(p, d, v):
    p.o(f'add r1, {d}, {v}', f'eor r2, {d}, {v}', 'eor r2, r2, r1', 'and r2, r2, #0x1000', 'and r7, r7, #0xC4', 'orr r7, r7, r2, lsr #8', 'orr r7, r7, r1, lsr #16', 'and r2, r1, #0x2800', 'orr r7, r7, r2, lsr #8', f'bic {d}, r1, #0x10000')
def rotated(p, how, v):              # v, by CB's eight ways, with its flags
    p.o(*{0: [f'mov r2, {v}, lsr #7', f'orr {v}, r2, {v}, lsl #1'], 1: [f'and r2, {v}, #1', f'orr {v}, {v}, r2, lsl #8', f'mov {v}, {v}, lsr #1'], 2: ['and r0, r7, #1', f'mov r2, {v}, lsr #7', f'orr {v}, r0, {v}, lsl #1'],
        3: ['and r0, r7, #1', f'and r2, {v}, #1', f'orr {v}, {v}, r0, lsl #8', f'mov {v}, {v}, lsr #1'], 4: [f'mov r2, {v}, lsr #7', f'mov {v}, {v}, lsl #1'],
        5: [f'and r2, {v}, #1', f'and r0, {v}, #0x80', f'orr {v}, r0, {v}, lsr #1'], 6: [f'mov r2, {v}, lsr #7', f'mov {v}, {v}, lsl #1', f'orr {v}, {v}, #1'], 7: [f'and r2, {v}, #1', f'mov {v}, {v}, lsr #1']}[how])
    if how in (0, 2, 4, 6): p.o(f'and {v}, {v}, #255')
    p.o(f'sub r0, r12, #{SZP}', f'ldrb r7, [r0, {v}]', 'orr r7, r7, r2')
def bit(p, n, v, xy):
    p.o('and r7, r7, #1', 'orr r7, r7, #0x10', f'and r0, {xy}, #0x28', 'orr r7, r7, r0', f'tst {v}, #{1 << n}', 'orreq r7, r7, #0x44')
    if n == 7: p.o('orrne r7, r7, #0x80')
def swap(p, r, at): p.o(f'ldr r0, [sp, #{at}]', f'str {r}, [sp, #{at}]', f'mov {r}, r0')
def go(p): p.o('add r4, r8, r1')

# ---------------------------------------------------------------- with nothing in front
Op(MAIN, 0x00, 4).next()
p = Op(MAIN, 0x08, 4); swap(p, 'r6', A2); swap(p, 'r7', F2); p.next()
p = Op(MAIN, 0x10, 8); p.o('ldrsb r1, [r4], #1', 'subs r9, r9, #0x100', 'addmi r9, r9, #0x10000', 'tst r9, #0xFF00', f'beq {p.lab("no")}', 'add r4, r4, r1', 'sub r5, r5, #5'); p.next(True); p.o(p.lab('no') + ':'); p.next()
p = Op(MAIN, 0x18, 12); p.o('ldrsb r1, [r4], #1', 'add r4, r4, r1'); p.next(True)
for k in range(4):
    b, yes = TESTS[k]
    p = Op(MAIN, 0x20 + k * 8, 7); p.o('ldrsb r1, [r4], #1', f'tst r7, #{b}', f'b{NOT[yes]} {p.lab("no")}', 'add r4, r4, r1', 'sub r5, r5, #5'); p.next(True); p.o(p.lab('no') + ':'); p.next()
for k, r in enumerate(PAIR):
    p = Op(MAIN, 0x01 + k * 16, 10); p.imm16(r); p.next()
    p = Op(MAIN, 0x09 + k * 16, 11); add16(p, 'r11', r); p.next()
    p = Op(MAIN, 0x03 + k * 16, 6); p.o(f'add {r}, {r}, #1', f'bic {r}, {r}, #0x10000'); p.next()
    p = Op(MAIN, 0x0B + k * 16, 6); p.o(f'subs {r}, {r}, #1', f'addmi {r}, {r}, #0x10000'); p.next()
for k, r in enumerate(('r9', 'r10')):
    p = Op(MAIN, 0x02 + k * 16, 7); p.store(r, 'r6'); p.next()
    p = Op(MAIN, 0x0A + k * 16, 7); p.o(f'ldrb r6, [r8, {r}]'); p.next()
p = Op(MAIN, 0x22, 16); p.imm16(); p.store16('r1', 'r11'); p.next()
p = Op(MAIN, 0x2A, 16); p.imm16(); p.load16('r11', 'r1'); p.next()
p = Op(MAIN, 0x32, 13); p.imm16(); p.store('r1', 'r6'); p.next()
p = Op(MAIN, 0x3A, 13); p.imm16(); p.o('ldrb r6, [r8, r1]'); p.next()
for r in range(8):
    for down in (0, 1):
        p = Op(MAIN, r << 3 | 4 | down, 11 if r == 6 else 4); v = p.get(r, 'r3'); one(p, v, down); p.put(r, v); p.next()
    p = Op(MAIN, r << 3 | 6, 10 if r == 6 else 7); p.imm('r6' if r == 7 else 'r3'); p.put(r, 'r6' if r == 7 else 'r3'); p.next()
    for s in range(8):
        if r == s == 6: continue
        p = Op(MAIN, 0x40 | r << 3 | s, 7 if 6 in (r, s) else 4)
        if r != s: p.put(r, p.get(s, 'r3'))
        p.next()
    p = Op(MAIN, 0xC6 | r << 3, 7); p.imm('r3'); alu(p, r, 'r3'); p.next()
    for s in range(8):
        p = Op(MAIN, 0x80 | r << 3 | s, 7 if s == 6 else 4)
        if r == 5 and s == 7: p.o('mov r6, #0', 'mov r7, #0x44')
        else: alu(p, r, p.get(s, 'r3'))
        p.next()
p = Op(MAIN, 0x07, 4); p.o('orr r6, r6, r6, lsl #8', 'mov r6, r6, lsr #7', 'and r6, r6, #255', 'and r7, r7, #0xC4', 'and r0, r6, #0x29', 'orr r7, r7, r0'); p.next()
p = Op(MAIN, 0x0F, 4); p.o('and r1, r6, #1', 'orr r6, r6, r1, lsl #8', 'mov r6, r6, lsr #1', 'and r7, r7, #0xC4', 'and r0, r6, #0x28', 'orr r7, r7, r0', 'orr r7, r7, r1'); p.next()
p = Op(MAIN, 0x17, 4); p.o('and r1, r7, #1', 'orr r1, r1, r6, lsl #1', 'and r6, r1, #255', 'and r7, r7, #0xC4', 'orr r7, r7, r1, lsr #8', 'and r0, r6, #0x28', 'orr r7, r7, r0'); p.next()
p = Op(MAIN, 0x1F, 4); p.o('and r1, r7, #1', 'and r2, r6, #1', 'orr r6, r6, r1, lsl #8', 'mov r6, r6, lsr #1', 'and r7, r7, #0xC4', 'orr r7, r7, r2', 'and r0, r6, #0x28', 'orr r7, r7, r0'); p.next()
p = Op(MAIN, 0x2F, 4); p.o('eor r6, r6, #255', 'and r7, r7, #0xC5', 'orr r7, r7, #0x12', 'and r0, r6, #0x28', 'orr r7, r7, r0'); p.next()
p = Op(MAIN, 0x37, 4); p.o('and r7, r7, #0xC4', 'orr r7, r7, #1', 'and r0, r6, #0x28', 'orr r7, r7, r0'); p.next()
p = Op(MAIN, 0x3F, 4); p.o('and r1, r7, #1', 'and r7, r7, #0xC4', 'orr r7, r7, r1, lsl #4', 'eor r1, r1, #1', 'orr r7, r7, r1', 'and r0, r6, #0x28', 'orr r7, r7, r0'); p.next()
p = Op(MAIN, 0x76, 0); p.o('sub r4, r4, #1', 'mov r0, #2', 'b leave')
for k, (b, yes) in enumerate(TESTS):
    no = NOT[yes]
    p = Op(MAIN, 0xC0 | k << 3, 5); p.o(f'tst r7, #{b}', f'b{no} {p.lab("no")}', 'sub r5, r5, #6'); p.pop('r1'); go(p); p.next(True); p.o(p.lab('no') + ':'); p.next()
    p = Op(MAIN, 0xC2 | k << 3, 10); p.imm16(); p.o(f'tst r7, #{b}', f'add{yes} r4, r8, r1'); p.next(True)
    p = Op(MAIN, 0xC4 | k << 3, 10); p.imm16(); p.o(f'tst r7, #{b}', f'b{no} {p.lab("no")}', 'sub r5, r5, #7', 'sub r3, r4, r8', 'b call'); p.o(p.lab('no') + ':'); p.next()
    if k < 7: p = Op(MAIN, 0xC7 | k << 3, 11); p.o(f'mov r1, #{k * 8}', 'sub r3, r4, r8', 'b call')
p = Op(MAIN, 0xC3, 10); p.imm16(); go(p); p.next(True)
p = Op(MAIN, 0xC9, 10); p.pop('r1'); go(p); p.next(True)
p = Op(MAIN, 0xCD, 17); p.imm16(); p.o('sub r3, r4, r8', 'b call')
for k, r in enumerate(('r9', 'r10', 'r11')):
    p = Op(MAIN, 0xC1 + k * 16, 10); p.pop(r); p.next()
    p = Op(MAIN, 0xC5 + k * 16, 11); p.push(r); p.next()
p = Op(MAIN, 0xF1, 10); p.o('add r2, r8, lr', 'ldrb r7, [r2]', 'ldrb r6, [r2, #1]', 'add lr, lr, #2', 'bic lr, lr, #0x10000'); p.next()
p = Op(MAIN, 0xF5, 11); p.o('orr r3, r7, r6, lsl #8'); p.push('r3'); p.next()
p = Op(MAIN, 0xD9, 4); p.o(f'add r0, sp, #{BC2}', 'ldmia r0, {r1, r2, r3}', 'stmia r0, {r9, r10, r11}', 'mov r9, r1', 'mov r10, r2', 'mov r11, r3'); p.next()
p = Op(MAIN, 0xEB, 4); p.o('mov r0, r10', 'mov r10, r11', 'mov r11, r0'); p.next()
p = Op(MAIN, 0xE9, 4); p.o('add r4, r8, r11'); p.next(True)
p = Op(MAIN, 0xF9, 6); p.o('mov lr, r11'); p.next()
p = Op(MAIN, 0xE3, 19); p.load16('r3', 'lr'); p.store16('lr', 'r11'); p.o('mov r11, r3'); p.next()
p = Op(MAIN, 0xF3, 4); p.o('mov r0, #0', f'str r0, [sp, #{IFF}]'); p.next()
p = Op(MAIN, 0xFB, 4); p.o('mov r0, #1', f'str r0, [sp, #{IFF}]'); p.next()
p = Op(MAIN, 0xD3, 11); p.imm('r1'); p.o('orr r1, r1, r6, lsl #8', 'mov r2, r6', 'mov r0, pc', 'b outside'); p.next()
p = Op(MAIN, 0xDB, 11); p.imm('r1'); p.o('orr r1, r1, r6, lsl #8', 'mov r0, pc', 'b inside', 'mov r6, r3'); p.next()
p = Op(MAIN, 0xCB, 0); p.o('ldrb r0, [r4], #1', 'add r1, r12, #0x4000', 'add pc, r1, r0, lsl #6')
p = Op(MAIN, 0xED, 0); p.o('ldrb r0, [r4], #1', 'add r1, r12, #0x8000', 'add pc, r1, r0, lsl #6')
for c, at in ((0xDD, IX), (0xFD, IY)):
    p = Op(MAIN, c, 0); p.o(f'add r0, sp, #{at}', f'str r0, [sp, #{WHICH}]', 'ldrb r0, [r4], #1', 'add r1, r12, #0xC000', 'add pc, r1, r0, lsl #6')

# ---------------------------------------------------------------- CB
for c in range(256):
    x, y, z = c >> 6, c >> 3 & 7, c & 7
    p = Op(CB, c, (12 if x == 1 else 15) if z == 6 else 8)
    v = p.get(z, 'r3')
    if x == 0: rotated(p, y, v); p.put(z, v)
    elif x == 1: bit(p, y, v, v)
    elif z == 7 or z == 6: p.o(f'{"bic" if x == 2 else "orr"} {v}, {v}, #{1 << y}'); p.put(z, v)
    else:
        p.l.pop(); r = PAIR[z >> 1]; p.o(f'{"bic" if x == 2 else "orr"} {r}, {r}, #{1 << (y + (0 if z & 1 else 8))}')
    p.next()

# ---------------------------------------------------------------- ED
for k, r in enumerate(PAIR):
    p = Op(ED, 0x43 + k * 16, 20); p.imm16(); p.store16('r1', r); p.next()
    p = Op(ED, 0x4B + k * 16, 20); p.imm16(); p.load16(r, 'r1'); p.next()
    for more in (0, 1):
        p = Op(ED, (0x4A if more else 0x42) + k * 16, 15)
        o = 'add' if more else 'sub'
        p.o('and r0, r7, #1', f'{o} r1, r11, {r}', f'{o} r1, r1, r0', f'eor r2, r11, {r}', 'eor r2, r2, r1', 'and r7, r2, #0x1000', 'mov r7, r7, lsr #8')
        if not more: p.o('orr r7, r7, #2')
        p.o('add r2, r2, #0x8000', 'tst r2, #0x10000', 'orrne r7, r7, #4', 'tst r1, #0x10000', 'orrne r7, r7, #1', 'mov r11, r1, lsl #16', 'movs r11, r11, lsr #16', 'orreq r7, r7, #0x40', 'and r0, r11, #0xA800', 'orr r7, r7, r0, lsr #8'); p.next()
p = Op(ED, 0x44, 8); p.o('mov r3, r6', 'mov r6, #0'); alu(p, 2, 'r3'); p.next()
p = Op(ED, 0x47, 9); p.o(f'str r6, [sp, #{I}]'); p.next()
for c, m in ((0x46, 0), (0x56, 1), (0x5E, 2)): p = Op(ED, c, 8); p.o(f'mov r0, #{m}', f'str r0, [sp, #{IM}]'); p.next()
for c in (0x45, 0x4D): p = Op(ED, c, 14); p.pop('r1'); go(p); p.next(True)
for r in (0, 1, 2, 3, 4, 5, 7):
    p = Op(ED, 0x40 | r << 3, 12); p.o('mov r1, r9', 'mov r0, pc', 'b inside', f'sub r0, r12, #{SZP}', 'ldrb r0, [r0, r3]', 'and r7, r7, #1', 'orr r7, r7, r0'); p.put(r, 'r3'); p.next()
    p = Op(ED, 0x41 | r << 3, 12); v = p.get(r, 'r2'); p.o('mov r1, r9')
    if v != 'r2': p.o(f'mov r2, {v}')
    p.o('mov r0, pc', 'b outside'); p.next()
def step(r, down): return [f'subs {r}, {r}, #1', f'addmi {r}, {r}, #0x10000'] if down else [f'add {r}, {r}, #1', f'bic {r}, {r}, #0x10000']
for down in (0, 1):
    for again in (0, 1):
        p = Op(ED, 0xA0 | down << 3 | again << 4, 16); l = p.lab('loop'); d = p.lab('done')
        if again: p.o('cmp r9, #0', 'moveq r9, #0x10000', l + ':')
        p.o('ldrb r3, [r8, r11]', 'cmp r10, #0x4000', 'strcsb r3, [r8, r10]', *step('r11', down), *step('r10', down))
        if again: p.o('subs r9, r9, #1', f'beq {d}', 'subs r5, r5, #21', f'bpl {l}', 'add r5, r5, #16', 'sub r4, r4, #2')
        else: p.o('subs r9, r9, #1', 'addmi r9, r9, #0x10000')
        # Taking 21 at the end of each time round, and 16 to begin with: so the last is 16.
        p.o(d + ':', 'add r3, r3, r6', 'and r7, r7, #0xC1', 'cmp r9, #0', 'orrne r7, r7, #4', 'and r0, r3, #8', 'orr r7, r7, r0', 'tst r3, #2', 'orrne r7, r7, #0x20')
        if again: p.o('cmp r9, #0')
        p.next(bool(again))
        p = Op(ED, 0xA1 | down << 3 | again << 4, 16); l = p.lab('loop'); d = p.lab('done')
        if again: p.o('cmp r9, #0', 'moveq r9, #0x10000', l + ':')
        p.o('ldrb r3, [r8, r11]', *step('r11', down))
        if again: p.o('subs r9, r9, #1', f'beq {d}', 'cmp r3, r6', f'beq {d}', 'subs r5, r5, #21', f'bpl {l}', 'add r5, r5, #16', 'sub r4, r4, #2')
        else: p.o('subs r9, r9, #1', 'addmi r9, r9, #0x10000')
        p.o(d + ':', 'sub r1, r6, r3', 'eor r2, r6, r3', 'eor r2, r2, r1', 'and r2, r2, #0x10', 'and r7, r7, #1', 'orr r7, r7, #2', 'orr r7, r7, r2', 'cmp r9, #0', 'orrne r7, r7, #4', 'ands r0, r1, #255', 'orreq r7, r7, #0x40', 'and r0, r0, #0x80', 'orr r7, r7, r0',
            'sub r1, r1, r2, lsr #4', 'and r0, r1, #8', 'orr r7, r7, r0', 'tst r1, #2', 'orrne r7, r7, #0x20')
        p.next(bool(again))

# ---------------------------------------------------------------- DD and FD
p = Op(XY, 0x21, 14); p.imm16('r1', 'r2'); p.o(f'ldr r2, [sp, #{WHICH}]', 'str r1, [r2]'); p.next()
p = Op(XY, 0x22, 20); p.index('r3'); p.imm16(); p.store16('r1', 'r3'); p.next()
p = Op(XY, 0x2A, 20); p.imm16(); p.load16('r3', 'r1'); p.o(f'ldr r2, [sp, #{WHICH}]', 'str r3, [r2]'); p.next()
p = Op(XY, 0x23, 10); p.index(); p.o('add r1, r1, #1', 'bic r1, r1, #0x10000', 'str r1, [r2]'); p.next()
p = Op(XY, 0x2B, 10); p.index(); p.o('subs r1, r1, #1', 'addmi r1, r1, #0x10000', 'str r1, [r2]'); p.next()
for k, r in enumerate(PAIR): p = Op(XY, 0x09 + k * 16, 15); p.index('r3'); add16(p, 'r3', 'r3' if k == 2 else r); p.o(f'ldr r2, [sp, #{WHICH}]', 'str r3, [r2]'); p.next()
for down in (0, 1): p = Op(XY, 0x34 | down, 23); p.near(); p.o('ldrb r3, [r8, r1]'); one(p, 'r3', down); p.store('r1', 'r3'); p.next()
p = Op(XY, 0x36, 19); p.near(); p.imm('r3'); p.store('r1', 'r3'); p.next()
for r in (0, 1, 2, 3, 4, 5, 7):
    p = Op(XY, 0x46 | r << 3, 19); p.near(); p.o(f'ldrb {"r6" if r == 7 else "r3"}, [r8, r1]'); p.put(r, 'r6' if r == 7 else 'r3'); p.next()
    p = Op(XY, 0x70 | r, 19); p.near(); p.store('r1', p.get(r, 'r3')); p.next()
for how in range(8): p = Op(XY, 0x86 | how << 3, 19); p.near(); p.o('ldrb r3, [r8, r1]'); alu(p, how, 'r3'); p.next()
p = Op(XY, 0xE1, 14); p.pop('r3'); p.o(f'ldr r2, [sp, #{WHICH}]', 'str r3, [r2]'); p.next()
p = Op(XY, 0xE5, 15); p.index('r3'); p.push('r3'); p.next()
p = Op(XY, 0xE3, 23); p.index('r1'); p.load16('r3', 'lr'); p.store16('lr', 'r1'); p.o(f'ldr r2, [sp, #{WHICH}]', 'str r3, [r2]'); p.next()
p = Op(XY, 0xE9, 8); p.index(); go(p); p.next(True)
p = Op(XY, 0xF9, 10); p.index('lr'); p.next()
# The bits of what's near one. Those that turn it round, or keep a copy, are for step().
p = Op(XY, 0xCB, 0); no, there = p.lab('no'), p.lab('there')
p.near(); p.o('ldrb r0, [r4], #1', 'and r2, r0, #7', 'cmp r2, #6', f'bne {no}', 'movs r2, r0, lsr #6', f'beq {no}', 'ldrb r3, [r8, r1]', 'and r0, r0, #0x38', 'cmp r2, #1', f'beq {there}', 'sub r5, r5, #23')
p.o('cmp r2, #2', 'mov r2, #1', 'mov r0, r0, lsr #3', 'mov r2, r2, lsl r0', 'biceq r3, r3, r2', 'orrne r3, r3, r2'); p.store('r1', 'r3'); p.next()
p.o(there + ':', 'sub r5, r5, #20', 'mov r2, #1', 'mov r0, r0, lsr #3', 'mov r2, r2, lsl r0', 'and r7, r7, #1', 'orr r7, r7, #0x10', 'mov r0, r1, lsr #8', 'and r0, r0, #0x28', 'orr r7, r7, r0', 'ands r3, r3, r2', 'orreq r7, r7, #0x44', 'and r3, r3, #0x80', 'orr r7, r7, r3'); p.next()
p.o(no + ':', 'sub r4, r4, #4', 'mov r0, #1', 'b leave')
HALVES = set()                       # what means half of one: those are for step() too
for c in range(256):
    y, z = c >> 3 & 7, c & 7
    if (c < 0x40 and z in (4, 5, 6) and y in (4, 5)) or (0x40 <= c < 0x80 and (y in (4, 5) or z in (4, 5))) or (0x80 <= c < 0xC0 and z in (4, 5)): HALVES.add(c)

# ---------------------------------------------------------------- all of it
O = []
def emit(s): O.append(s if s.endswith(':') or s.startswith('.') else '        ' + s)
print("""@ SPDX-License-Identifier: GPL-3.0-or-later
@ Copyright (C) 2026 Pete Walton
@ Made by makez80.py, which says how it works.
        .text
        .arm
        .global zxRun, zxTable
        .type   zxRun, %function""")
sz = lambda v: v & 0xA8 | (0 if v & 255 else 0x40)
def bytes_(l): emit('.byte ' + ', '.join(map(str, l)))
emit('.balign 64'); emit('flags:')
bytes_([sz(i) | (0 if bin(i).count('1') & 1 else 4) for i in range(256)])                 # SZP
bytes_([sz(i) | (0 if i & 15 else 0x10) | (4 if i == 0x80 else 0) for i in range(256)])   # UP
bytes_([2 | sz(i) | (0x10 if i & 15 == 15 else 0) | (4 if i == 0x7F else 0) for i in range(256)])       # DOWN
emit('.org flags + 0x800'); bytes_([sz(i & 255) | i >> 8 for i in range(512)])
emit('.org flags + 0xB00'); bytes_([2 | sz(i & 255) | (i < 0) for i in range(-256, 256)])
emit('.org flags + 0x1000'); emit('zxTable:')
NAMES = ('main', 'bits', 'more', 'near')
for t in range(4):
    emit(f'{NAMES[t]}:')
    for c in range(256):
        emit(f'.org {NAMES[t]} + {c * 64}')
        p = slots.get((t, c))
        if (t, c) == (MAIN, 0xFF): emit('b nothingLeft'); continue
        if not p:
            if t == XY and c not in HALVES and c not in (0xDD, 0xFD, 0xED) and (MAIN, c) in slots: emit('sub r5, r5, #4'); emit(f'b op0_{c:02X}')
            else: emit('b other' if t == MAIN else 'b other2')
            continue
        emit(f'op{t}_{c:02X}:')
        k = sum(not x.endswith(':') for x in p.l)
        if k <= 16: [emit(x) for x in p.l]
        else:
            n = i = 0
            while n < 15 or p.l[i - 1].startswith('mov r0, pc'): n += not p.l[i].endswith(':'); i += 1
            if n > 15:               # (what follows a call has to be with it)
                i -= 2; n -= 2
            [emit(x) for x in p.l[:i]]; emit(f'b more{p.n}')
            rest.extend([f'more{p.n}:'] + p.l[i:])
        rest.extend(p.out)
    emit(f'.org {NAMES[t]} + {256 * 64}')
for x in rest: emit(x)
for x in f"""call:
subs lr, lr, #2
addmi lr, lr, #0x10000
add r2, r8, lr
cmp lr, #0x4000
strcsb r3, [r2]
movcs r0, r3, lsr #8
strcsb r0, [r2, #1]
add r4, r8, r1
ldrb r0, [r4], #1
orr r0, r0, r5, lsr #24
add pc, r12, r0, lsl #6
nothingLeft:
cmp r5, #0
movge r1, #0x38
subge r5, r5, #11
subge r3, r4, r8
bge call
sub r4, r4, #1
mov r0, #0
b leave
inside:
stmia sp, {{{REGS}}}
str r4, [sp, #{PC}]
mov r5, sp
mov r6, r0
ldr sp, [sp, #{STACK}]
mov r0, r5
bl zxIn
mov r3, r0
b back
outside:
stmia sp, {{{REGS}}}
str r4, [sp, #{PC}]
mov r5, sp
mov r6, r0
ldr sp, [sp, #{STACK}]
mov r0, r5
bl zxOut
back:
mov sp, r5
mov r0, r6
ldmia sp, {{{REGS}}}
ldr r12, =zxTable
mov pc, r0
other2:
sub r4, r4, #1
other:
sub r4, r4, #1
mov r0, #1
leave:
stmia sp, {{{REGS}}}
str r4, [sp, #{PC}]
ldr sp, [sp, #{STACK}]
ldmfd sp!, {{r3-r11, lr}}
bx lr
zxRun:
stmfd sp!, {{r3-r11, lr}}
str sp, [r0, #{STACK}]
mov sp, r0
ldr r4, [sp, #{PC}]
ldr r8, [sp, #{MEM}]
ldr r12, =zxTable
ldmia sp, {{{REGS}}}
ldrb r0, [r4], #1
orr r0, r0, r5, lsr #24
add pc, r12, r0, lsl #6
.ltorg""".split('\n'): emit(x)
print('\n'.join(O))
