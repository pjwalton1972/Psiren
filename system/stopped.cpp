// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// When something's gone so wrong that Psiren can't carry on, this says what it was, for a photograph: start.S comes here with the
// registers. And it's checked as it starts that all of it arrived.
#include "hardware.h"
#include "ui.h"
#include <cstdio>

extern const char BUILT[];                           // made by build.sh
extern "C" {
extern const uint8_t _start[], __data_end[], __bss_end[];
uint32_t damaged = 0;                                // what it adds up to, if that's not what it should

// Before anything else has run. A table of 256 is made first, as four megabytes is a lot to do a bit at a time.
void whole() {
    uint32_t t[256];
    for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); t[i] = c; }
    uint32_t c = ~0u;
    for (const uint8_t* p = _start + 16; p < __data_end; p++) c = c >> 8 ^ t[(c ^ *p) & 0xFF];
    if (const uint32_t want = *reinterpret_cast<const uint32_t*>(_start + 12); ~c != want) damaged = ~c ? ~c : 1;
}

// r: supervisor mode's sp and lr, then r0 to r12, then where it was
void stopped(int kind, const uint32_t* r, uint32_t mode) {
    using namespace ui;
    static const char* const WHAT[] = {"It went to address 0", "An instruction that isn't one", "A call to nothing", "It ran off into nowhere", "It used an address it can't", "?", "It got stuck", "?"};
    uint32_t why, where;
    asm volatile("mrc p15, 0, %0, c5, c0, 0" : "=r"(why));
    asm volatile("mrc p15, 0, %0, c6, c0, 0" : "=r"(where));
    char s[120];
    fill(0, 0, W, H, 0);
    fill(0, 0, W, 24, 3); invert(0, 0, W, 24); 
    ui::text(8, 1, "Psiren has stopped", BOLD);
    invert(0, 0, W, 24);
    ui::text(8, 28, "Please take a photograph of this. Then press the Psion's reset button.", SMALL);
    int y = 50;
    auto line = [&] { ui::text(8, y, s, SMALL); y += 17; };
    snprintf(s, sizeof s, "%s.   Made %s%s", WHAT[kind & 7], BUILT + 8, damaged ? "   DAMAGED" : ""); line();
    snprintf(s, sizeof s, "at %08lX   mode %02lX   why %02lX   where %08lX", static_cast<unsigned long>(r[15]), static_cast<unsigned long>(mode & 0xFF), static_cast<unsigned long>(why & 0xFF), static_cast<unsigned long>(where)); line();
    for (int i = 0; i < 15; i += 5) {
        int n = 0;
        for (int k = i; k < i + 5; k++) n += snprintf(s + n, sizeof s - size_t(n), "%s %08lX   ", k == 0 ? "sp" : k == 1 ? "lr" : k < 12 ? (const char*[]){"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9"}[k - 2] : k == 12 ? "r10" : k == 13 ? "r11" : "r12", static_cast<unsigned long>(r[k]));
        line();
    }
    // What's on the stack that could be where it was called from.
    const uint32_t from = uint32_t(uintptr_t(_start)), to = uint32_t(uintptr_t(__data_end)), top = 0xC07F0000;
    int n = snprintf(s, sizeof s, "from"), many = 0;
    for (uint32_t a = r[0] & ~3u; a > from && a < top && many < 24; a += 4) {
        const uint32_t v = *reinterpret_cast<const uint32_t*>(a);
        if (v < from + 0x100 || v >= to) continue;
        n += snprintf(s + n, sizeof s - size_t(n), " %06lX", static_cast<unsigned long>(v & 0xFFFFFF));
        if (++many % 8 == 0) { line(); n = snprintf(s, sizeof s, "       "); }
    }
    if (many % 8) line();
    for (;;) {}
}
}
