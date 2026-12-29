// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// A cassette: a .TAP or .TZX, played from the file as it is, as there isn't room for every pulse of one.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace zx {
class Tape {
public:
    bool open(std::string file, bool tzx, std::string& why);
    void close() { d.clear(); parts.clear(); rewind(); }
    bool there() const { return !parts.empty(); }
    bool atEnd() const { return part >= parts.size() && left <= 0; }
    void rewind() { part = 0; at = 0; left = 0; level = playing = false; }
    size_t place() const { return part; }
    void goTo(size_t p) { rewind(); part = p < parts.size() ? p : parts.size(); }
    bool playing = false, level = false;
    void advance(int32_t cycles);
    // The next block, if it's one that the ROM can read: how much of it there is, and where. Null if it's something else.
    const uint8_t* block(uint32_t& size) const;
    void past();                                     // it's been read
    void add(const std::string& block);              // one that's been saved: to the end
private:
    enum Kind : uint8_t { TONE, PULSES, DATA, SAMPLES, PAUSE, STOP };
    struct Part { Kind kind; bool standard; uint8_t bits; uint32_t from, size, a, b; };       // TONE: size of a. DATA: a for nought and b for one. PAUSE: a
    std::string d;
    std::vector<Part> parts;
    size_t part = 0; uint32_t at = 0;                // which pulse of it's next
    int32_t left = 0;
    void block(uint32_t from, uint32_t size, uint32_t pause, uint32_t pilot, uint32_t s1, uint32_t s2, uint32_t zero, uint32_t one, uint32_t count, int bits, bool standard);
    bool next();
};
}
