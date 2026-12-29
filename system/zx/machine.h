// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// A 48K ZX Spectrum, and its picture on the Psion's screen. Its processor has the whole of each fiftieth of a second at a time: nothing
// needs to be seen to between those but its ports.
#pragma once
#include "tape.h"
#include "z80.h"
#include <memory>

namespace zx {
constexpr int32_t FRAME = 69888;                     // cycles, of 3.5 MHz

class Machine {
public:
    Machine();
    void powerOn();
    void field();                                    // a fiftieth of a second
    Cpu cpu;
    uint32_t fields = 0;
    bool stopped = false;                            // whether it had nothing to do for some of the last one

    // Keys are 5 to a row, from the one with CAPS SHIFT on to the one with SPACE. After those, a Kempston joystick.
    enum Key { CAPS = 0, ENTER = 30, SPACE = 35, SYMBOL = 36, RIGHT = 40, LEFT, DOWN, UP, FIRE, KEYS };
    void key(int n, bool down) { keys[n] = down; }
    bool isDown(int n) const { return keys[n]; }
    void allUp() { for (bool& k : keys) k = false; }
    static bool keyFor(uint32_t letter, int& key, int& with);          // with: CAPS or SYMBOL, or -1
    bool inRom() const { return cpu.where() < 0x4000; }                 // so it's probably BASIC
    bool capsLock() const { return ram[0x5C6A] & 8; }

    uint32_t hertz() const { return tone; }          // of the speaker, near enough. 0 for quiet
    uint8_t border = 7;

    Tape tape;
    bool loading() const { return tape.playing; }
    std::string saved;                               // blocks that have been SAVEd, as a .TAP has them, until they're taken
    void loadTape() { typing = "J\"\"\n"; typed_ = 0; wait = 130; }                 // from switching on

    // 48K snapshots. False, and why, if it isn't one.
    bool openZ80(const std::string& s, std::string& why);
    bool openSna(const std::string& s, std::string& why);
    std::string save() const;                        // a .Z80

    uint8_t in(uint32_t port);
    void out(uint32_t port, uint8_t v);
    // What's on the screen, as four shades: 640 by 240. narrow: in its proper shape, rather than as wide as it's clearest.
    bool narrow = false, light = false;
    void show(uint8_t* out, bool everything = false);
private:
    std::unique_ptr<uint8_t[]> room;
    uint8_t* ram;                                    // all 64 KB: the ROM's the first 16
    bool keys[KEYS] = {};
    int32_t frameAt = 0;                             // when this one began, as the tape counts
    uint32_t tone = 0;
    uint8_t last = 0;                                // what was sent to the ULA
    int32_t firstEdge = 0, lastEdge = 0; int edges = 0;
    int asked = 0, quiet = 0;                        // how often it's looked at the tape
    bool began = false;
    int32_t tapeAt = 0;
    std::string typing; size_t typed_ = 0; int wait = 0;
    void type();
    void hear();                                     // brings the tape up to date
    void run();
    bool rom();                                      // true if it's at one of the ROM's places that are seen to here
    bool resting() const;
    void hook(bool on);
    void ready(uint16_t pc);

    uint8_t was[6912] = {};
    bool flash = false, flashWas = false, fresh = true;
    int borderWas = -1;
    uint8_t shades[2][128] = {};                     // of paper and ink for each colour of square: both ways up
    uint32_t wide[256];                              // each byte, as 16 dots
    uint32_t mixed[16][256]; uint16_t have = 0;      // and as 12, for each paper and ink
    void tables();
};
}
