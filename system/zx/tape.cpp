// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "tape.h"
#include <cstring>

namespace zx {
void Tape::block(uint32_t from, uint32_t size, uint32_t pause, uint32_t pilot, uint32_t s1, uint32_t s2, uint32_t zero, uint32_t one, uint32_t count, int bits, bool standard) {
    standard = standard && size >= 2;
    if (count) parts.push_back({TONE, standard, 8, 0, count, pilot, 0});
    if (s1) parts.push_back({TONE, false, 8, 0, 1, s1, 0});
    if (s2) parts.push_back({TONE, false, 8, 0, 1, s2, 0});
    if (size) parts.push_back({DATA, standard, uint8_t(bits < 1 || bits > 8 ? 8 : bits), from, size, zero, one});
    if (pause) parts.push_back({PAUSE, false, 8, 0, 1, pause * 3500, 0});
}

bool Tape::open(std::string file, bool tzx, std::string& why) {
    close();
    d = std::move(file);
    auto b = [&](size_t p) { return p < d.size() ? uint32_t(uint8_t(d[p])) : 0u; };
    auto w = [&](size_t p) { return b(p) | b(p + 1) << 8; };
    auto w3 = [&](size_t p) { return w(p) | b(p + 2) << 16; };
    size_t p = 0;
    if (!tzx) {
        while (p + 2 < d.size()) {
            const uint32_t n = w(p); p += 2;
            if (p + n > d.size()) break;
            if (n) block(uint32_t(p), n, 1000, 2168, 667, 735, 855, 1710, b(p) & 0x80 ? 3223 : 8063, 8, true);
            p += n;
        }
        if (parts.empty()) why = "There's nothing on it.";
        return !parts.empty();
    }
    if (d.size() < 10 || memcmp(d.data(), "ZXTape!\x1A", 8)) { why = "It isn't really a .TZX."; d.clear(); return false; }
    size_t loop = 0; uint32_t times = 0;
    bool odd = false;
    for (p = 10; p < d.size() && parts.size() < 20000;) {
        const uint32_t id = b(p++);
        uint32_t n = 0;                              // how long it is
        switch (id) {
            case 0x10: n = 4 + w(p + 2); if (p + n <= d.size()) block(uint32_t(p + 4), n - 4, w(p), 2168, 667, 735, 855, 1710, b(p + 4) & 0x80 ? 3223 : 8063, 8, true); break;
            case 0x11: n = 18 + w3(p + 15); if (p + n <= d.size()) block(uint32_t(p + 18), n - 18, w(p + 13), w(p), w(p + 2), w(p + 4), w(p + 6), w(p + 8), w(p + 10), int(b(p + 12)), false); break;
            case 0x12: n = 4; if (w(p + 2)) parts.push_back({TONE, false, 8, 0, w(p + 2), w(p), 0}); break;
            case 0x13: n = 1 + b(p) * 2; if (p + n <= d.size() && b(p)) parts.push_back({PULSES, false, 8, uint32_t(p + 1), b(p), 0, 0}); break;
            case 0x14: n = 10 + w3(p + 7); if (p + n <= d.size()) block(uint32_t(p + 10), n - 10, w(p + 5), 0, 0, 0, w(p), w(p + 2), 0, int(b(p + 4)), false); break;
            case 0x15: n = 8 + w3(p + 5); if (p + n <= d.size() && n > 8) { parts.push_back({SAMPLES, false, uint8_t(b(p + 4) - 1 < 8 ? b(p + 4) : 8), uint32_t(p + 8), n - 8, w(p), 0}); if (w(p + 2)) parts.push_back({PAUSE, false, 8, 0, 1, w(p + 2) * 3500, 0}); } break;
            case 0x18: case 0x19: n = 4 + (w(p) | w(p + 2) << 16); odd = true; break;
            case 0x20: n = 2; parts.push_back({w(p) ? PAUSE : STOP, false, 8, 0, 1, w(p) * 3500, 0}); break;
            case 0x21: n = 1 + b(p); break;
            case 0x22: break;
            case 0x23: n = 2; break;
            case 0x24: n = 2; times = w(p); loop = parts.size(); break;
            case 0x25: { const size_t e = parts.size(); while (times > 1 && parts.size() < 20000) { for (size_t i = loop; i < e; i++) parts.push_back(Part(parts[i])); times--; } times = 0; break; }
            case 0x26: n = 2 + w(p) * 2; break;
            case 0x27: break;
            case 0x28: n = 2 + w(p); break;
            case 0x2A: n = 4; parts.push_back({STOP, false, 8, 0, 1, 0, 0}); break;
            case 0x2B: n = 5; break;
            case 0x30: n = 1 + b(p); break;
            case 0x31: n = 2 + b(p + 1); break;
            case 0x32: n = 2 + w(p); break;
            case 0x33: n = 1 + b(p) * 3; break;
            case 0x35: n = 20 + (w(p + 16) | w(p + 18) << 16); break;
            case 0x5A: n = 9; break;
            default: n = 4 + (w(p) | w(p + 2) << 16);
        }
        if (n > d.size()) break;
        p += n;
    }
    if (odd) why = "Some of it's in a way that can't be played here, so it may not load.";
    else if (parts.empty()) why = "There's nothing on it.";
    return !parts.empty();
}

// The next pulse: false when there isn't another, or it's come to where it stops.
bool Tape::next() {
    while (part < parts.size()) {
        const Part& p = parts[part];
        const uint8_t* const from = reinterpret_cast<const uint8_t*>(d.data()) + p.from;
        switch (p.kind) {
            case TONE: if (at < p.size) { at++; level = !level; left += int32_t(p.a); return true; } break;
            case PULSES: if (at < p.size) { left += from[at * 2] | from[at * 2 + 1] << 8; at++; level = !level; return true; } break;
            case DATA: if (at < ((p.size - 1) * 8 + p.bits) * 2) { left += int32_t(from[at >> 4] << (at >> 1 & 7) & 0x80 ? p.b : p.a); at++; level = !level; return true; } break;
            case SAMPLES: if (at < (p.size - 1) * 8 + p.bits) { level = from[at >> 3] << (at & 7) & 0x80; at++; left += int32_t(p.a); return true; } break;
            case PAUSE: if (!at) { at++; level = false; left += int32_t(p.a); return true; } break;
            case STOP: part++; at = 0; playing = false; return false;
        }
        part++; at = 0;
    }
    playing = false;
    return false;
}
void Tape::advance(int32_t cycles) {
    if (!playing) return;
    left -= cycles;
    while (left <= 0) if (!next()) { left = 0; return; }
}

const uint8_t* Tape::block(uint32_t& size) const {
    size_t p = part;
    while (p < parts.size() && (parts[p].kind == PAUSE || parts[p].kind == STOP)) p++;
    if (p >= parts.size() || !parts[p].standard || parts[p].kind != TONE) return nullptr;
    while (p < parts.size() && parts[p].kind != DATA) p++;
    if (p >= parts.size()) return nullptr;
    size = parts[p].size;
    return reinterpret_cast<const uint8_t*>(d.data()) + parts[p].from;
}
void Tape::past() {
    while (part < parts.size() && parts[part].kind != DATA) part++;
    part++; at = 0; left = 0; playing = level = false;
}
void Tape::add(const std::string& s) {
    const uint32_t from = uint32_t(d.size());
    d += s;
    block(from, uint32_t(s.size()), 1000, 2168, 667, 735, 855, 1710, uint8_t(s[0]) & 0x80 ? 3223 : 8063, 8, true);
}
}
