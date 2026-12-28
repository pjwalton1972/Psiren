// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// How Pascal programs are kept on the card: with a PC's letters, and the ones that are made already. Psiren Studio has this too.
#pragma once
#include "compiler.h"
#include "../ui.h"
#include <cstring>

namespace kept {
using ui::next; using ui::utf8;
constexpr char MADE[8] = {'K', 'B', 'P', 'A', 'S', '0', '0', '1'};
inline const uint16_t WIDE[128] = {0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC, 0xC4, 0xC5, 0xC9, 0xE6, 0xC6, 0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x20A7, 0x192, 0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xAA, 0xBA, 0xBF, 0x2310, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB, 0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510, 0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580, 0x3B1, 0xDF, 0x393, 0x3C0, 0x3A3, 0x3C3, 0xB5, 0x3C4, 0x3A6, 0x398, 0x3A9, 0x3B4, 0x221E, 0x3C6, 0x3B5, 0x2229, 0x2261, 0xB1, 0x2265, 0x2264, 0x2320, 0x2321, 0xF7, 0x2248, 0xB0, 0x2219, 0xB7, 0x221A, 0x207F, 0xB2, 0x25A0, 0xA0};
inline uint8_t narrow(uint32_t c) { if (c < 128) return uint8_t(c); for (int i = 0; i < 128; i++) if (WIDE[i] == c) return uint8_t(i + 128); return '?'; }
inline bool good(const std::string& s) { for (size_t i = 0; i < s.size();) if (next(s, i) == 0xFFFD) return false; return true; }
// Between how it is on the card, where a DOS program's letters are DOS's, and how it is here.
inline std::string widened(const std::string& s) {
    std::string o;
    const bool already = good(s);
    o.reserve(s.size() + 100);
    for (size_t i = 0; i < s.size(); i++) { const uint8_t c = uint8_t(s[i]); if (c == '\r' || c == 0x1A) { if (c == 0x1A) break; continue; } if (c < 128 || already) o += char(c); else o += utf8(WIDE[c - 128]); }
    return o;
}
inline std::string narrowed(const std::string& s, bool returns) {
    std::string o;
    o.reserve(s.size() + s.size() / 20);
    for (size_t i = 0; i < s.size();) { if (uint8_t(s[i]) < 128) { if (s[i] == '\n' && returns) o += '\r'; o += s[i++]; } else o += char(narrow(next(s, i))); }
    return o;
}
// One that's made, on the card: numbers, and then what each of them is a number of.
inline void put(std::string& o, uint32_t v) { for (int i = 0; i < 4; i++) o += char(v >> i * 8); }
inline std::string packed(const pascal::Program& p) {
    std::string o(MADE, sizeof MADE), names;
    put(o, pascal::version());
    for (auto& k : p.known) { names += k.first; names += '\0'; }
    for (auto& f : p.files) { names += f; names += '\0'; }
    for (uint32_t v : {uint32_t(p.code.size()), uint32_t(p.data.size()), p.below, p.entry, p.stack, uint32_t(p.moves.size()), uint32_t(p.known.size()), uint32_t(p.lines.size()), uint32_t(p.files.size()), uint32_t(names.size())}) put(o, v);
    o.append(reinterpret_cast<const char*>(p.code.data()), p.code.size() * 4);
    o += p.data;
    for (auto& v : p.moves) put(o, v.at << 1 | v.code);
    for (auto& k : p.known) put(o, uint32_t(k.second));
    for (auto& l : p.lines) { put(o, l.at); put(o, uint32_t(l.file) << 16 | l.line); }
    return o + names;
}
inline bool unpack(const std::string& s, pascal::Program& p) {
    if (s.size() < sizeof MADE + 44 || memcmp(s.data(), MADE, sizeof MADE)) return false;
    size_t at = sizeof MADE;
    auto get = [&] { uint32_t v = 0; if (at + 4 <= s.size()) memcpy(&v, s.data() + at, 4); at += 4; return v; };
    if (get() != pascal::version()) return false;
    uint32_t n[10];
    for (uint32_t& v : n) v = get();
    for (uint32_t v : n) if (v > 8u << 20) return false;
    if (at + n[0] * 4 + n[1] + n[5] * 4 + n[6] * 4 + n[7] * 8 + n[9] != s.size() || n[3] >= n[0] || n[1] < 200) return false;
    p = {};
    p.code.resize(n[0]); memcpy(p.code.data(), s.data() + at, n[0] * 4); at += n[0] * 4;
    p.data = s.substr(at, n[1]); at += n[1];
    p.below = n[2]; p.entry = n[3]; p.stack = n[4];
    for (uint32_t i = 0; i < n[5]; i++) { const uint32_t v = get(); if ((v >> 1) + 4 > n[1]) return false; p.moves.push_back({v >> 1, bool(v & 1)}); }
    std::vector<int32_t> where;
    for (uint32_t i = 0; i < n[6]; i++) where.push_back(int32_t(get()));
    for (uint32_t i = 0; i < n[7]; i++) { const uint32_t a = get(), b = get(); p.lines.push_back({a, uint16_t(b >> 16), uint16_t(b)}); }
    auto name = [&] { const size_t e = std::min(s.find('\0', at), s.size()); std::string x = s.substr(at, e - at); at = std::min(e + 1, s.size()); return x; };
    for (uint32_t i = 0; i < n[6]; i++) p.known.push_back({name(), where[i]});
    for (uint32_t i = 0; i < n[8]; i++) p.files.push_back(name());
    return true;
}
}
