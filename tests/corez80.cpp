// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Checks the ARM code that system/zx/makez80.py makes against Cpu::step(), an instruction at a time with everything about it picked at
// random: corez80 CODE.bin [TESTS] [each]. each: how long every one takes, too.
#include "arm.h"
#include "../system/zx/z80.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
constexpr uint32_t ASKED = 0x4000, CPU = 0x5000, STACK = 0x9000, CODE = 0x10000, END = 0xF000, MEM = 0x100000;
uint32_t seed = 1;
uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
struct Memory : arm::Bus {
    std::vector<uint8_t> b = std::vector<uint8_t>(0x120000);
    uint32_t get(uint32_t a) { uint32_t v; memcpy(&v, &b[a], 4); return v; }
    void set(uint32_t a, uint32_t v) { memcpy(&b[a], &v, 4); }
    uint32_t read(uint32_t a, int n) override { uint32_t v = 0; if (a + 4 <= b.size()) memcpy(&v, &b[a], size_t(n)); return v; }
    void write(uint32_t a, uint32_t v, int n) override { if (a + 4 <= b.size()) memcpy(&b[a], &v, size_t(n)); }
    uint8_t* hostPage(uint32_t a, bool) override { return a + 1024 <= b.size() ? &b[a & ~1023u] : nullptr; }
};
uint32_t asked, given;
const char* const NAMES[] = {"left", "A", "F", "BC", "DE", "HL", "SP", "PC", "", "IX", "IY", "", "A'", "F'", "BC'", "DE'", "HL'", "IFF", "IM", "I"};
}
namespace zx {
uint8_t zxIn(Cpu*, uint32_t a) { asked = a; return uint8_t(a ^ a >> 8 ^ 0x5A); }
void zxOut(Cpu*, uint32_t a, uint8_t v) { asked = a; given = v; }
}

int main(int argc, char** argv) {
    static Memory m;
    FILE* f = fopen(argc > 1 ? argv[1] : "", "rb");
    if (!f || !fread(&m.b[CODE], 1, 0x40000, f)) { puts("no code"); return 1; }
    fclose(f);
    const int tests = argc > 2 ? atoi(argv[2]) : 1000000;
    const uint32_t table = m.get(CODE + 4);
    static arm::Arm a(m, arm::Arm::Model::ARM710T);
    a.reset(); a.setCpsr(0xD3);
    static uint8_t mem[0x10100];
    for (uint32_t i = 0; i < 0x10100; i++) mem[i] = m.b[MEM + i] = uint8_t(rnd() >> 7);
    static zx::Cpu c;
    c.mem = mem;
    static uint64_t spent[4][256]; static int done[4][256], other[4][256];
    int wrong = 0, gave = 0;
    for (int t = 0; t < tests && wrong < 12; t++) {
        const int kind = (t >> 8) % 5 ? (t >> 8) % 5 - 1 : 0;                // nothing in front, CB, ED, or DD or FD
        const uint8_t op = uint8_t(t);
        if ((!kind || kind == 3) && op == 0x76) continue;           // HALT leaves it all to whoever's running it
        const uint16_t at = uint16_t(0x4100 + (rnd() >> 5) % 0xBB00);
        uint8_t code[6]; int k = 0;
        if (kind) code[k++] = kind == 1 ? 0xCB : kind == 2 ? 0xED : rnd() & 64 ? 0xDD : 0xFD;
        if (kind == 3 && rnd() >> 7 & 1 && op > 0xF0) { code[k++] = 0xCB; code[k++] = uint8_t(rnd() >> 6); }
        code[k++] = op;
        while (k < 6) code[k++] = uint8_t(rnd() >> 9);
        for (uint16_t i = 0; i < 6; i++) mem[at + i] = m.b[MEM + at + i] = code[i];
        auto word = [&] { uint32_t v = rnd() >> 8 & 0xFFFF; return v == 0xFFFF ? 0x5000u : v; };         // (off the end, there's a copy of the beginning in the Spectrum, but not here)
        c.a = rnd() >> 9 & 255; c.f = rnd() >> 9 & 255; c.bc = rnd() & 0x300 ? word() : rnd() >> 12 & 3; c.de = word(); c.hl = word(); c.sp = word(); c.ix = word(); c.iy = word();
        c.a2 = rnd() >> 9 & 255; c.f2 = rnd() >> 9 & 255; c.bc2 = word(); c.de2 = word(); c.hl2 = word(); c.iff = rnd() >> 9 & 1; c.im = rnd() >> 9 & 1; c.i = rnd() >> 9 & 255; c.r = rnd() >> 9 & 255;
        c.go(at); c.left = int(rnd() >> 15 & 31);
        if ((op == 0xDD || op == 0xFD) && code[1] == 0x76) continue;
        if (c.sp == 0x4001) c.sp++;                  // half in the ROM, and half not: the quick one doesn't put either half there
        // Nothing may write over itself: that's no test of anything.
        bool near = false;
        for (uint32_t w : {c.bc, c.de, c.hl, c.sp, c.ix, c.iy, uint32_t(code[1] | code[2] << 8), uint32_t(code[2] | code[3] << 8)}) near |= w - at + 140 < 290 || w == 0xFFFF;
        if (near) continue;
        asked = given = 0; m.set(ASKED, 0); m.set(ASKED + 4, 0);
        const uint32_t before[20] = {uint32_t(c.left), c.a, c.f, c.bc, c.de, c.hl, c.sp, MEM + at, MEM, c.ix, c.iy, 0, c.a2, c.f2, c.bc2, c.de2, c.hl2, c.iff, c.im, c.i};
        for (uint32_t i = 0; i < 20; i++) m.set(CPU + i * 4, before[i]);
        for (int i = 4; i < 12; i++) a.setReg(i, 0x11111111u * uint32_t(i));
        a.setReg(0, CPU); a.setReg(13, STACK); a.setReg(14, END); a.setReg(15, CODE);
        const zx::Cpu was = c;
        c.step();
        int seen = 0, n = 0; uint32_t before_ = 0;
        uint64_t began = 0;
        for (; n < 600; n++) {                       // until it comes to the next, or gives up
            const uint32_t pc = a.reg(15);
            if (pc == END) break;
            // It gets to each by the same instruction.
            if (pc - table < 0x4000 && before_ == 0xE08CF300 && !(pc - table == 0xFF * 64 && int32_t(a.reg(5)) < 0)) { if (seen++) break; began = a.cycles(); }
            before_ = m.get(pc);
            a.step();
        }
        uint32_t after[20];
        for (uint32_t i = 0; i < 20; i++) after[i] = m.get(CPU + i * 4);
        if (a.reg(15) == END) {
            if (a.reg(0) == 0) after[7]++;           // (it was looking at the next)
            else if (a.reg(0) == 1 && after[7] == MEM + at) {                 // it's for step(), and so nothing should have changed
                other[kind][op]++; gave++;
                bool same = a.reg(13) == STACK;
                for (int i = 0; i < 20; i++) same = same && (i == 11 || after[i] == before[i]);
                if (!same) { printf("%d %02X: it gave up badly\n", kind, op); wrong++; }
                for (uint32_t i = 0; i < 0x10000; i++) m.b[MEM + i] = mem[i];
                continue;
            }
        } else {
            after[0] = a.reg(5); after[1] = a.reg(6); after[2] = a.reg(7); after[3] = a.reg(9); after[4] = a.reg(10); after[5] = a.reg(11); after[6] = a.reg(14); after[7] = a.reg(4);
        }
        after[7]--;                                  // it's read the next already
        if (a.reg(15) == END && a.reg(0)) after[7]++;
        spent[kind][op] += a.cycles() - began; done[kind][op]++;
        const uint32_t want[20] = {uint32_t(c.left), c.a, c.f, c.bc, c.de, c.hl, c.sp, MEM + c.where(), MEM, c.ix, c.iy, 0, c.a2, c.f2, c.bc2, c.de2, c.hl2, c.iff, c.im, c.i};
        bool same = n < 600 && asked == m.get(ASKED) && given == m.get(ASKED + 4);
        for (int i = 0; i < 20; i++) if (i != 11 && (i == 7 ? (after[i] - MEM) & 0xFFFF : after[i]) != (i == 7 ? want[i] - MEM : want[i])) { same = false; printf("  %s %X, not %X (was %X)", NAMES[i], after[i], want[i], before[i]); }
        for (uint32_t w : {was.bc, was.de, was.hl, was.sp - 2, was.ix, was.iy, uint32_t(code[1] | code[2] << 8), uint32_t(code[2] | code[3] << 8)}) for (uint32_t i = w - 129; i != w + 129; i++) if (mem[i & 0xFFFF] != m.b[MEM + (i & 0xFFFF)]) { same = false; printf("  memory"); break; }
        if (!same) { printf("  %02X %02X %02X %02X (%d steps, port %X %X)\n", code[0], code[1], code[2], code[3], n, m.get(ASKED), asked); wrong++; memcpy(&m.b[MEM], mem, 0x10000); }
        if (!(t & 4095) && memcmp(&m.b[MEM], mem, 0x10000)) { puts("something else was written to"); wrong++; }
    }
    if (argc > 3) for (int k = 0; k < 4; k++) for (int i = 0; i < 256; i++) if (done[k][i]) printf("%d %02X %.1f%s\n", k, i, double(spent[k][i]) / done[k][i], other[k][i] ? " and some for step()" : ""); else printf("%d %02X step()\n", k, i);
    printf("%d wrong of %d, and %d were for step()\n", wrong, tests, gave);
    return wrong != 0;
}
