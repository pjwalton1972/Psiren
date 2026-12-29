// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// An app, all in one file: NAME.APP, in the card's APPS. Psiren Studio makes them, and so do Pascal and BASIC here.
//   PSIAPP01, what it's in (P, B, or O for OPL), whether there's an icon, how many files (2 bytes), and the icon: 24 by 24 dots, as the screen has them.
//   Then each file: how long its name is (1 byte), its name, how long it is (4 bytes), and what's in it.
// Pascal's is the made program (.KPP) first, and then what it was made from, for when Psiren's compiler has changed. BASIC's program is first. OPL's is the made one (.OPO) first, and then its text.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace app {
constexpr char MAGIC[] = "PSIAPP01";
constexpr int SIDE = 24, ICON = SIDE * SIDE / 4, BEFORE = 12 + ICON;
struct App {
    char language = 'P';
    bool hasIcon = false;
    uint8_t icon[ICON] = {};
    std::vector<std::pair<std::string, std::string>> files;
};
inline std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
inline bool isApp(const std::string& name) { const std::string l = low(name); return l.size() > 4 && l.compare(l.size() - 4, 4, ".app") == 0; }

// An icon as text, which is how it's kept beside a program: 24 lines of . for paper, - and + for the greys, and # for ink.
inline bool icon(const std::string& text, uint8_t* out) {
    memset(out, 0, ICON);
    int x = 0, y = 0; bool any = false;
    for (char c : text) {
        if (c == '\n') { if (x) y++; x = 0; continue; }
        const int v = c == '.' ? 0 : c == '-' ? 1 : c == '+' ? 2 : c == '#' ? 3 : -1;
        if (v < 0 || x >= SIDE || y >= SIDE) continue;
        out[y * SIDE / 4 + x / 4] |= uint8_t(v << (x & 3) * 2); any |= v; x++;
    }
    return any;
}
inline std::string iconText(const uint8_t* p) { std::string s; for (int y = 0; y < SIDE; y++) { for (int x = 0; x < SIDE; x++) s += ".-+#"[p[y * SIDE / 4 + x / 4] >> (x & 3) * 2 & 3]; s += '\n'; } return s; }

inline std::string pack(const App& a) {
    std::string o(MAGIC, 8);
    o += a.language; o += char(a.hasIcon); o += char(a.files.size()); o += char(a.files.size() >> 8);
    o.append(reinterpret_cast<const char*>(a.icon), ICON);
    for (auto& f : a.files) { const std::string n = f.first.substr(0, 255); o += char(n.size()); o += n; for (int i = 0; i < 4; i++) o += char(f.second.size() >> i * 8); o += f.second; }
    return o;
}
// The beginning of one is enough for its icon.
inline bool head(const std::string& s, App& a) {
    if (s.size() < size_t(BEFORE) || memcmp(s.data(), MAGIC, 8) || (s[8] != 'P' && s[8] != 'B' && s[8] != 'O')) return false;
    a.language = s[8]; a.hasIcon = s[9] & 1; a.files.clear();
    memcpy(a.icon, s.data() + 12, ICON);
    return true;
}
inline bool unpack(const std::string& s, App& a) {
    if (!head(s, a)) return false;
    size_t at = BEFORE;
    for (int n = uint8_t(s[10]) | uint8_t(s[11]) << 8; n; n--) {
        if (at >= s.size()) return false;
        const size_t k = uint8_t(s[at++]);
        if (at + k + 4 > s.size()) return false;
        std::string name = s.substr(at, k); at += k;
        uint32_t z = 0; for (int i = 0; i < 4; i++) z |= uint32_t(uint8_t(s[at++])) << i * 8;
        if (z > s.size() - at) return false;
        a.files.emplace_back(std::move(name), s.substr(at, z)); at += z;
    }
    return !a.files.empty();
}
// One of its files, whatever its letters are, and with that ending if it was asked for without.
inline const std::string* file(const App& a, const std::string& name, const char* end = "") {
    for (auto& f : a.files) { const std::string n = low(f.first); if (n == low(name) || n == low(name) + end) return &f.second; }
    return nullptr;
}
}
