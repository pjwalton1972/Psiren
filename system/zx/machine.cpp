// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "machine.h"
#include <algorithm>
#include <cstring>

extern "C" const uint8_t zxRom[];

namespace zx {
extern "C" uint8_t zxIn(Cpu* c, uint32_t port) { return static_cast<Machine*>(c->owner)->in(port); }
extern "C" void zxOut(Cpu* c, uint32_t port, uint8_t v) { static_cast<Machine*>(c->owner)->out(port, v); }
#ifndef __arm__
extern "C" int zxRun(Cpu* c) { for (;;) { if (c->left < 0) return 0; if (*c->pc == 0x76) return 2; if (*c->pc == 0xED && c->pc[1] == 0xFE) return 1; c->step(); } }
#endif
namespace {
constexpr uint16_t LOAD = 0x0556, SAVE = 0x04C2;     // LD-BYTES and SA-BYTES
inline uint32_t le(const std::string& s, size_t p) { return p + 1 < s.size() ? uint32_t(uint8_t(s[p]) | uint8_t(s[p + 1]) << 8) : 0; }
}

Machine::Machine() : room(new uint8_t[0x10000 + 64 + 4]) {
    ram = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(room.get()) + 3) & ~uintptr_t(3));
    memset(&cpu, 0, sizeof cpu);
    cpu.mem = ram; cpu.owner = this; cpu.which = &cpu.ix;
    powerOn();
}
void Machine::powerOn() {
    memset(ram, 0, 0x10000);
    memcpy(ram, zxRom, 0x4000);
    memcpy(ram + 0x10000, ram, 64);                  // for what goes off the end
    hook(true);
    cpu.a = cpu.f = 0xFF; cpu.sp = 0xFFFF; cpu.iff = cpu.im = cpu.i = cpu.r = 0; cpu.left = 0;
    border = 7; tone = 0; edges = 0; typing.clear(); wait = 0; last = 0;
    cpu.go(0);
}
// The ROM's own reading and writing of tapes is seen to here, and this is what stops it there: nothing means ED FE.
void Machine::hook(bool on) {
    for (uint16_t a : {LOAD, SAVE}) { ram[a] = on ? 0xED : zxRom[a]; ram[a + 1] = on ? 0xFE : zxRom[a + 1]; }
}

// ------------------------------------------------------------ time

void Machine::hear() {
    const int32_t n = FRAME - cpu.left;
    tape.advance(n - tapeAt);
    tapeAt = n;
}
// Waiting for a key, in BASIC, which goes round and round.
bool Machine::resting() const {
    const uint16_t p = cpu.where();
    return ((p >= 0x15D4 && p < 0x1601) || (p >= 0x10A8 && p < 0x10B8) || (p >= 0x162C && p < 0x1634)) && !(ram[0x5C3B] & 0x20) && !tape.playing;
}

bool Machine::rom() {
    const uint16_t p = cpu.where();
    if (p != LOAD && p != SAVE) return false;
    auto back = [&](bool well) {
        cpu.f = well ? cpu.f | 1 : cpu.f & ~1u;
        cpu.go(uint16_t(ram[cpu.sp] | ram[(cpu.sp + 1) & 0xFFFF] << 8)); cpu.sp = (cpu.sp + 2) & 0xFFFF;
        cpu.iff = 1;
        return true;
    };
    if (p == SAVE) {
        const uint32_t n = cpu.de + 2;
        std::string s; s.reserve(n + 2);
        s += char(n); s += char(n >> 8); s += char(cpu.a);
        uint8_t sum = uint8_t(cpu.a);
        for (uint32_t i = 0; i < cpu.de; i++) { const uint8_t v = ram[(cpu.ix + i) & 0xFFFF]; s += char(v); sum ^= v; }
        s += char(sum);
        saved += s;
        cpu.ix = (cpu.ix + cpu.de + 1) & 0xFFFF; cpu.de = 0xFFFF;
        return back(true);
    }
    uint32_t n = 0;
    const uint8_t* const b = tape.block(n);
    if (!b) {                                        // it has to hear this one, if there is one
        if (tape.there() && !tape.atEnd()) { tape.playing = began = true; quiet = 0; tapeAt = FRAME - cpu.left; }
        hook(false); cpu.step(); cpu.step(); hook(true);
        return true;
    }
    const bool check = !(cpu.f & 1);
    bool well = false;
    uint32_t k = 0;
    if (b[0] == cpu.a) {
        uint8_t sum = b[0];
        const uint32_t there = n - 2;
        well = true;
        for (; k < cpu.de && k < there; k++) {
            const uint8_t v = b[1 + k]; const uint32_t a = (cpu.ix + k) & 0xFFFF;
            sum ^= v;
            if (check) well = well && ram[a] == v; else if (a >= 0x4000) ram[a] = v;
        }
        well = well && k == cpu.de && (sum ^ b[1 + k]) == 0;
    }
    cpu.ix = (cpu.ix + k) & 0xFFFF; cpu.de -= k;
    tape.past();
    return back(well);
}

void Machine::run() {
    while (cpu.left >= 0) {
        const int why = zxRun(&cpu);
        if (!why) return;
        if (why == 1) { if (!rom()) cpu.step(); continue; }
        cpu.left -= (cpu.left / 4 + 1) * 4;          // HALT: until the next interrupt
        stopped = true;
        return;
    }
}
void Machine::field() {
    type();
    cpu.left += FRAME; cpu.r += uint32_t(FRAME) >> 2;
    tapeAt = 0; edges = 0; asked = 0; stopped = false;
    const bool still = resting();
    if (cpu.iff) { if (*cpu.pc == 0x76) cpu.pc++; cpu.interrupt(); }
    // BASIC only wants to see whether there's a key, and that's soon over.
    if (still) {
        constexpr int32_t SOON = 9000;
        cpu.left -= FRAME - SOON; cpu.r -= uint32_t(FRAME - SOON) >> 2;
        run();
        if (resting()) stopped = true;
        else { cpu.left += FRAME - SOON; cpu.r += uint32_t(FRAME - SOON) >> 2; run(); }
    } else run();
    hear();
    fields++;
    flash = fields >> 4 & 1;
    tone = edges > 3 && lastEdge > firstEdge ? uint32_t(int64_t(edges - 1) * 1750000 / (lastEdge - firstEdge)) : 0;
    if (tone > 9000 || tone < 30 || tape.playing) tone = 0;
    // A loader of its own: the tape's started for it when it listens hard enough, and stopped when it's finished.
    if (tape.there() && !tape.atEnd()) {
        if (!tape.playing && asked > 1500) { tape.playing = began = true; quiet = 0; }
        else if (tape.playing && began) { quiet = asked < 100 ? quiet + 1 : 0; if (quiet > 100) tape.playing = began = false; }
    }
}

// ------------------------------------------------------------ ports

uint8_t Machine::in(uint32_t port) {
    if (!(port & 1)) {
        uint8_t v = 0x1F;
        for (int r = 0; r < 8; r++) if (!(port >> (8 + r) & 1)) for (int b = 0; b < 5; b++) if (keys[r * 5 + b]) v &= uint8_t(~(1 << b));
        asked++;
        if (tape.playing) hear();
        return uint8_t(v | 0xA0 | (tape.playing ? tape.level : last >> 4 & 1) << 6);
    }
    if ((port & 0xE0) == 0) { uint8_t v = 0; for (int i = 0; i < 5; i++) v |= uint8_t(keys[RIGHT + i] << i); return v; }
    return 0xFF;
}
void Machine::out(uint32_t port, uint8_t v) {
    if (port & 1) return;
    border = v & 7;
    if ((v ^ last) & 0x10) { lastEdge = FRAME - cpu.left; if (!edges++) firstEdge = lastEdge; }
    last = v;
}

bool Machine::keyFor(uint32_t c, int& key, int& with) {
    static const char ROWS[] = "*zxcvasdfgqwert1234509876poiuy\nlkjh *mnb", SIGNS[] = "*:`?/" "~|\\{}" "   <>" "!@#$%" "_)('&" "\"; ][" " =+-^" "  .,*";      // (Z is :, X the pound, and so on)
    with = -1;
    if (c >= 'A' && c <= 'Z') { with = CAPS; c += 32; }
    if (c == '*') { key = 39; with = SYMBOL; return true; }
    if (c == 0xA3) c = '`';
    for (int i = 1; i < 40; i++) if (uint32_t(uint8_t(ROWS[i])) == c && i != SYMBOL) { key = i; return true; }
    for (int i = 1; i < 39; i++) if (uint32_t(uint8_t(SIGNS[i])) == c && c > ' ' && !strchr("~|\\{}[]", int(c))) { key = i; with = SYMBOL; return true; }
    return false;
}
// LOAD "" and Enter, once it's ready.
void Machine::type() {
    if (typing.empty()) return;
    if (wait > 12) { wait--; return; }
    const char c = typing[typed_];
    int k = 33, with = -1;                           // J is LOAD
    if (c != 'J') keyFor(uint8_t(c), k, with);
    const bool down = wait > 8;
    key(k, down); if (with >= 0) key(with, down);
    if (!wait--) { wait = 12; if (++typed_ == typing.size()) { typing.clear(); typed_ = 0; } }
}

// ------------------------------------------------------------ snapshots

void Machine::ready(uint16_t pc) {
    memcpy(ram, zxRom, 0x4000); hook(true);
    cpu.left = 0; cpu.go(pc);
    typing.clear(); allUp(); tone = 0; fresh = true;
}
bool Machine::openSna(const std::string& s, std::string& why) {
    if (s.size() != 49179) { why = s.size() > 100000 ? "It's for a Spectrum with 128K, and this is a 48K." : "It isn't really a .SNA."; return false; }
    auto b = [&](size_t i) { return uint32_t(uint8_t(s[i])); };
    memcpy(ram + 0x4000, s.data() + 27, 0xC000);
    cpu.i = b(0); cpu.hl2 = le(s, 1); cpu.de2 = le(s, 3); cpu.bc2 = le(s, 5); cpu.f2 = b(7); cpu.a2 = b(8); cpu.hl = le(s, 9); cpu.de = le(s, 11); cpu.bc = le(s, 13); cpu.iy = le(s, 15); cpu.ix = le(s, 17);
    cpu.iff = b(19) >> 2 & 1; cpu.left = 0; cpu.setRefresh(uint8_t(b(20))); cpu.f = b(21); cpu.a = b(22); cpu.sp = le(s, 23); cpu.im = std::min<uint32_t>(b(25) & 3, 2); border = b(26) & 7;
    const uint16_t pc = uint16_t(ram[cpu.sp] | ram[(cpu.sp + 1) & 0xFFFF] << 8);
    cpu.sp = (cpu.sp + 2) & 0xFFFF;
    ready(pc);
    return true;
}
bool Machine::openZ80(const std::string& s, std::string& why) {
    if (s.size() < 60) { why = "It isn't really a .Z80."; return false; }
    auto b = [&](size_t i) { return uint32_t(uint8_t(s[i])); };
    // What's packed: ED ED, how many, and of what.
    auto unpack = [&](size_t from, size_t to, uint8_t* out, size_t n) {
        size_t o = 0;
        while (from < to && o < n) {
            if (from + 3 < to && b(from) == 0xED && b(from + 1) == 0xED) { for (uint32_t k = b(from + 2); k && o < n; k--) out[o++] = uint8_t(b(from + 3)); from += 4; }
            else out[o++] = uint8_t(b(from++));
        }
        return o == n;
    };
    const uint32_t how = b(12) == 255 ? 1 : b(12);
    uint32_t pc = le(s, 6);
    if (pc) {
        if (!(how & 0x20)) { if (s.size() < 30 + 0xC000) { why = "Some of it's missing."; return false; } memcpy(ram + 0x4000, s.data() + 30, 0xC000); }
        else if (!unpack(30, s.size(), ram + 0x4000, 0xC000)) { why = "Some of it's missing."; return false; }
    } else {
        const uint32_t more = le(s, 30), kind = b(34);
        if (kind > (more == 23 ? 1u : 3u) || kind == 2) { why = "It's for a Spectrum with 128K, or something else, and this is a 48K."; return false; }
        pc = le(s, 32);
        for (size_t p = 32 + more; p + 3 <= s.size();) {
            const uint32_t n = le(s, p), page = b(p + 2), size = n == 0xFFFF ? 0x4000 : n;
            p += 3;
            uint8_t* const to = page == 8 ? ram + 0x4000 : page == 4 ? ram + 0x8000 : page == 5 ? ram + 0xC000 : nullptr;
            if (p + size > s.size()) { why = "Some of it's missing."; return false; }
            if (to) { if (n == 0xFFFF) memcpy(to, s.data() + p, 0x4000); else if (!unpack(p, p + size, to, 0x4000)) { why = "Some of it's missing."; return false; } }
            p += size;
        }
    }
    cpu.a = b(0); cpu.f = b(1); cpu.bc = le(s, 2); cpu.hl = le(s, 4); cpu.sp = le(s, 8); cpu.i = b(10); cpu.left = 0; cpu.setRefresh(uint8_t((b(11) & 0x7F) | how << 7)); border = how >> 1 & 7;
    cpu.de = le(s, 13); cpu.bc2 = le(s, 15); cpu.de2 = le(s, 17); cpu.hl2 = le(s, 19); cpu.a2 = b(21); cpu.f2 = b(22); cpu.iy = le(s, 23); cpu.ix = le(s, 25); cpu.iff = b(27) != 0; cpu.im = std::min<uint32_t>(b(29) & 3, 2);
    ready(uint16_t(pc));
    return true;
}
std::string Machine::save() const {
    std::string s(86, char(0));
    auto w = [&](size_t at, uint32_t v) { s[at] = char(v); s[at + 1] = char(v >> 8); };
    s[0] = char(cpu.a); s[1] = char(cpu.f); w(2, cpu.bc); w(4, cpu.hl); w(8, cpu.sp); s[10] = char(cpu.i); s[11] = char(cpu.refresh() & 0x7F); s[12] = char(cpu.refresh() >> 7 | border << 1);
    w(13, cpu.de); w(15, cpu.bc2); w(17, cpu.de2); w(19, cpu.hl2); s[21] = char(cpu.a2); s[22] = char(cpu.f2); w(23, cpu.iy); w(25, cpu.ix); s[27] = s[28] = char(cpu.iff); s[29] = char(cpu.im);
    w(30, 54); w(32, cpu.where());
    for (int page : {8, 4, 5}) {
        const uint8_t* const p = ram + (page == 8 ? 0x4000 : page == 4 ? 0x8000 : 0xC000);
        const size_t at = s.size();
        s += std::string(2, char(0)); s += char(page);
        for (uint32_t i = 0; i < 0x4000;) {
            uint32_t n = 1;
            while (n < 255 && i + n < 0x4000 && p[i + n] == p[i]) n++;
            if (n >= 5 || (p[i] == 0xED && n >= 2)) { s += "\xED\xED"; s += char(n); s += char(p[i]); i += n; }
            else { const bool ed = p[i] == 0xED; s += char(p[i++]); if (ed && i < 0x4000) s += char(p[i++]); }          // (what's after an ED is never packed)
        }
        const uint32_t n = uint32_t(s.size() - at - 3);
        s[at] = char(n); s[at + 1] = char(n >> 8);
    }
    return s;
}

// ------------------------------------------------------------ the picture

void Machine::tables() {
    static const uint8_t LEVEL[8] = {0, 0, 1, 1, 2, 2, 3, 3};                // black, blue, red, magenta, green, cyan, yellow and white
    for (int c = 0; c < 128; c++) {
        const int ink = c & 7, paper = c >> 3 & 7;
        int p = LEVEL[paper], i = LEVEL[ink];
        if (!(c & 64) && p == 3 && paper != 7) p = 2;
        // Whatever they are, there's enough between them to read by.
        if (ink != paper) { if (std::abs(p - i) < 2) i = p > 1 ? std::max(0, p - 2) : p + 2; } else i = p;
        shades[0][c] = uint8_t(p | i << 2); shades[1][c] = uint8_t((3 - p) | (3 - i) << 2);
    }
    for (uint32_t b = 0; b < 256; b++) { uint32_t w = 0; for (int i = 0; i < 8; i++) if (b << i & 0x80) w |= 15u << i * 4; wide[b] = w; }
    have = 0;
}

void Machine::show(uint8_t* out, bool everything) {
    if (fresh || everything) { tables(); fresh = false; borderWas = -1; everything = true; }
    constexpr int LINE = 160;
    // Off the Spectrum, 0's black. On the Psion, 3 is.
    const uint8_t* const look = shades[light ? 1 : 0];
    const uint8_t edge = uint8_t(look[(border << 3) | 7 | 64] & 3) , off = uint8_t(3 - edge);
    const int side = narrow ? 32 : 16;               // bytes, at each side
    if (borderWas != (border | light << 3)) {
        borderWas = border | light << 3;
        for (int y = 0; y < 240; y++) { memset(out + y * LINE, off * 0x55, size_t(side)); memset(out + (y + 1) * LINE - side, off * 0x55, size_t(side)); }
    }
    const bool turned = flash != flashWas; flashWas = flash;
    const uint8_t* const mem = ram + 0x4000;
    int y = 0;
    for (int row = 0; row < 24; row++) {
        const uint32_t* const now = reinterpret_cast<const uint32_t*>(mem + 6144 + row * 32); const uint32_t* const then = reinterpret_cast<const uint32_t*>(was + 6144 + row * 32);
        uint32_t changed = everything ? 0xFF : 0;     // which fours of squares
        for (int k = 0; k < 8 && changed != 0xFF; k++) if (now[k] != then[k] || (turned && now[k] & 0x80808080)) changed |= 1u << k;
        const int third = (row & 24) << 8 | (row & 7) << 5;
        for (int l = 0; l < 8 && changed != 0xFF; l++) {
            const uint32_t* const a = reinterpret_cast<const uint32_t*>(mem + third + l * 256); const uint32_t* const b = reinterpret_cast<const uint32_t*>(was + third + l * 256);
            for (int k = 0; k < 8; k++) if (a[k] != b[k]) changed |= 1u << k;
        }
        for (int k = 0; k < 8; k++) if (changed >> k & 1) {
            for (int c = k * 4; c < k * 4 + 4; c++) {
                const uint8_t attr = mem[6144 + row * 32 + c];
                uint8_t s = look[attr & 127];
                if (attr & 128 && flash) s = uint8_t(s >> 2 | (s & 3) << 2);
                int at = y;
                if (!narrow) {
                    const uint32_t paper = (3u - (s & 3)) * 0x55555555u, turn = paper ^ (3u - (s >> 2)) * 0x55555555u;
                    uint32_t* const to = reinterpret_cast<uint32_t*>(out + side) + c;
                    for (int l = 0; l < 8; l++) {
                        const uint32_t w = paper ^ (wide[mem[third + l * 256 + c]] & turn);
                        to[at * (LINE / 4)] = w; at++;
                        if ((row * 8 + l) % 4 == 3) { to[at * (LINE / 4)] = w; at++; }        // five lines for every four
                    }
                } else {
                    if (!(have >> s & 1)) {
                        have |= uint16_t(1 << s);
                        const uint32_t p = 3 - (s & 3), i = 3 - (s >> 2), m = p == i ? p : (p + i + (p + i > 3)) / 2;
                        for (uint32_t b = 0; b < 256; b++) { uint32_t w = 0; for (int d = 0; d < 4; d++) { const uint32_t e = b << d * 2 & 0x80, f = b << d * 2 & 0x40; w |= ((e ? i : p) | (e && f ? i : e || f ? m : p) << 2 | (f ? i : p) << 4) << d * 6; } mixed[s][b] = w; }
                    }
                    uint8_t* const to = out + side + c * 3;
                    for (int l = 0; l < 8; l++) {
                        const uint32_t w = mixed[s][mem[third + l * 256 + c]];
                        for (int twice = 0; twice < 1 + ((row * 8 + l) % 4 == 3); twice++, at++) { uint8_t* const t = to + at * LINE; t[0] = uint8_t(w); t[1] = uint8_t(w >> 8); t[2] = uint8_t(w >> 16); }
                    }
                }
            }
        }
        y += 10;
    }
    memcpy(was, mem, sizeof was);
}
}
