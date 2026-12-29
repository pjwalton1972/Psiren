// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The Spectrum: BASIC, saving and loading, quickly and by ear, and carrying on from a snapshot.
#include "../system/zx/machine.h"
#include <cstdio>
#include <cstring>
using namespace zx;
static int wrong = 0;
static void check(bool well, const char* what) { if (!well) { printf("wrong: %s\n", what); wrong++; } }
static void fields(Machine& m, int n) { while (n--) m.field(); }
static void type(Machine& m, const char* s) {
    for (; *s; s++) {
        int k, with;
        if (!Machine::keyFor(uint8_t(*s), k, with)) { check(false, "a key"); continue; }
        m.key(k, true); if (with >= 0) m.key(with, true);
        fields(m, 5);
        m.key(k, false); if (with >= 0) m.key(with, false);
        fields(m, 7);
    }
}
// What's at some place on the screen, by the ROM's own letters.
static std::string text(const Machine& m, int row, int n) {
    std::string s;
    for (int c = 0; c < n; c++) {
        uint8_t b[8]; char is = '?';
        for (int l = 0; l < 8; l++) b[l] = m.cpu.mem[0x4000 | (row & 24) << 8 | l << 8 | (row & 7) << 5 | c];
        for (int ch = 32; ch < 128; ch++) if (!memcmp(b, m.cpu.mem + 0x3C00 + ch * 8, 8)) { is = char(ch); break; }
        s += is;
    }
    return s;
}
int main(int argc, char** argv) {
    static Machine m;
    std::string why;
    fields(m, 120);
    check(text(m, 23, 8) == "\x7F 1982 S", "starting");
    // Every sign: PRINT and all of them.
    const std::string signs = "!@#$%&'()_<>;-+=:?/*,.^";
    type(m, ("p\"" + signs + "aZ\"\n").c_str());
    fields(m, 60);
    check(text(m, 0, int(signs.size()) + 2) == signs + "aZ", "typing");
    fields(m, 50); m.stopped = false; m.field(); check(m.stopped, "resting while it waits for a key");
    // NEW, and then a program that's saved: A, NEW, 10 PRINT "Here", SAVE "x".
    type(m, "a\n"); fields(m, 150);
    type(m, "10p\"Here\"\n"); fields(m, 20);
    type(m, "s\"x\"\n"); fields(m, 60); type(m, " "); fields(m, 200);
    check(m.saved.size() == 37 && m.saved[0] == 19 && size_t(uint8_t(m.saved[21])) + 23 == m.saved.size(), "saving");
    const std::string tap = m.saved; m.saved.clear();
    if (argc > 1) { FILE* f = fopen(argv[1], "wb"); fwrite(tap.data(), 1, tap.size(), f); fclose(f); }
    for (int way = 0; way < 2; way++) {              // from the .TAP at once, and as a .TZX that has to be heard
        static Machine n;
        n.powerOn();
        std::string t = tap;
        if (way) {
            t = std::string("ZXTape!\x1A\x01\x14", 10);
            auto w = [&](int v) { t += char(v); t += char(v >> 8); };
            for (size_t p = 0; p + 2 < tap.size();) { const int k = uint8_t(tap[p]) | uint8_t(tap[p + 1]) << 8; t += '\x11'; for (int v : {2168, 667, 735, 855, 1710, 3223}) w(v); t += '\x08'; w(1000); w(k); t += '\0'; t += tap.substr(p + 2, size_t(k)); p += 2 + size_t(k); }
        }
        check(n.tape.open(t, way, why), "opening the tape");
        n.loadTape();
        fields(n, way ? 1100 : 260);
        type(n, "r\n"); fields(n, 40);
        check(text(n, 0, 4) == "Here", way ? "hearing a tape" : "loading");
        static Machine o;
        check(o.openZ80(n.save(), why), "a snapshot");
        check(!memcmp(o.cpu.mem + 0x4000, n.cpu.mem + 0x4000, 0xC000) && o.cpu.hl == n.cpu.hl && o.cpu.where() == n.cpu.where() && o.cpu.sp == n.cpu.sp, "what's in it");
        type(o, "p7*6\n"); fields(o, 40);
        check(text(o, 1, 2) == "42" || text(o, 0, 2) == "42", "carrying on");
    }
    // BEEP 1,9 is 440 hertz: extended mode, and Z with SYMBOL SHIFT.
    m.key(Machine::CAPS, true); m.key(Machine::SYMBOL, true); fields(m, 5); m.key(Machine::CAPS, false); fields(m, 3); m.key(1, true); fields(m, 5); m.key(1, false); m.key(Machine::SYMBOL, false); fields(m, 7);
    type(m, "1,9\n");
    uint32_t h = 0; for (int i = 0; i < 40; i++) { m.field(); if (m.hertz()) h = m.hertz(); }
    if (h < 435 || h > 445) { printf("%u hertz\n", h); wrong++; }
    puts(wrong ? "" : "The Spectrum's well");
    return wrong != 0;
}
