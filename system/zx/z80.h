// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The Spectrum's Z80. makez80.py writes the quick one, in ARM code. step() here, which is Kilobyte's, does the few instructions that
// leaves out, and all of them where there's no ARM. Both work on this, whose order makez80.py knows.
#pragma once
#include <cstddef>
#include <cstdint>

namespace zx {
struct Cpu {
    int32_t left;                                    // cycles until something else has to be seen to
    uint32_t a, f, bc, de, hl, sp;                   // nothing's ever over 16 bits, or 8
    const uint8_t* pc;
    uint8_t* mem;                                    // 64 KB, and then a little of its beginning again
    uint32_t ix, iy;
    uint32_t* which;                                 // of those, while there's a DD or an FD in front
    uint32_t a2, f2, bc2, de2, hl2;                  // the other set
    uint32_t iff, im, i;
    uint32_t r;                                      // near enough: what it was, less how many fours of cycles were left
    void* stack;                                     // ours, while it runs
    void* owner;

    uint16_t where() const { return uint16_t(pc - mem); }
    void go(uint16_t to) { pc = mem + to; }
    uint8_t refresh() const { return uint8_t((r & 0x80) | ((r - uint32_t(left >> 2)) & 0x7F)); }
    void setRefresh(uint8_t v) { r = (v & 0x80) | ((v + uint32_t(left >> 2)) & 0x7F); }
    void interrupt(uint8_t bus = 255);               // if they're allowed
    void step();                                     // one instruction, whatever it is
};
// A port. left says when it is, with this instruction's cycles gone already.
extern "C" uint8_t zxIn(Cpu* c, uint32_t port);
extern "C" void zxOut(Cpu* c, uint32_t port, uint8_t value);
// Runs until left is less than nothing (0), it comes to something that step() has to do (1), or a HALT (2).
extern "C" int zxRun(Cpu* c);
}
