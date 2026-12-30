// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Files from the 5mx's own Word and Sheet, for reading. What's in them was worked out by Frodo Looijaard for psiconv.
#pragma once
#include <cstdint>
#include <string>
struct Document;
struct Book;

namespace psion {
constexpr uint32_t WORD = 0x1000007F, SHEET = 0x10000088, TEXT = 0x10000085;
inline uint32_t kindOf(const std::string& s) {       // one of those, from its first 16 bytes; or 0
    auto at = [&](size_t i) { uint32_t v = 0; for (size_t k = 4; k--;) v = v << 8 | uint8_t(s[i + k]); return v; };
    if (s.size() < 16 || at(0) != 0x10000037 || at(4) != 0x1000006D) return 0;
    const uint32_t c = at(8);
    return c == WORD || c == SHEET || c == TEXT ? c : 0;
}
// And the ones that psionstore.h reads.
constexpr uint32_t AGENDA = 0x10000084, DATA = 0x10000086, CONTACTS = 0x10000EBE;
inline uint32_t storeOf(const std::string& s) {
    auto at = [&](size_t i) { uint32_t v = 0; for (size_t k = 4; k--;) v = v << 8 | uint8_t(s[i + k]); return v; };
    if (s.size() < 16 || at(0) != 0x10000050) return 0;
    return at(4) == CONTACTS ? CONTACTS : at(4) == 0x1000006D && (at(8) == AGENDA || at(8) == DATA) ? at(8) : 0;
}
#ifdef PSION_CHECK
extern int differ;                                  // for the tests: how many sums don't come to what's in the file
#endif
// Why not, or nullptr if it's fine.
const char* read(const std::string& file, Document& d);
const char* read(const std::string& file, Book& b);
}
