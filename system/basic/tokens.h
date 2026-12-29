// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// BASIC programs as plain text and as BASIC keeps them, with a byte for each of its words: this does just what Acorn's MATCH does
// (acorn/s/Lexical), for libraries that are plain text and for Psiren Studio. It's all in Latin 1, as BASIC is.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace basic {
#include "words.inc"
inline bool wordy(uint8_t c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= '_' && c <= 'z'); }
inline bool digit(uint8_t c) { return c >= '0' && c <= '9'; }

// One line, without its number.
inline std::string line(const std::string& s) {
    std::string o;
    bool right = false, numbers = true;              // what sort of word there could be, and whether a number would be a line's
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = uint8_t(s[i]);
        if (c == '"') { do o += s[i++]; while (i < s.size() && s[i] != '"'); if (i < s.size()) o += s[i++]; continue; }
        if (c == '&') {
            o += s[i++];
            while (i < s.size() && (digit(uint8_t(s[i])) || (s[i] >= 'A' && s[i] <= 'F') || (s[i] >= 'a' && s[i] <= 'f'))) o += s[i++];
            right = true; numbers = false;
            continue;
        }
        if (c == ' ' || c == ',') { o += s[i++]; continue; }
        if (c == ':') { o += s[i++]; right = false; numbers = false; continue; }
        if (c == '*' && !right) return o + s.substr(i);
        if (digit(c) || c == '.') {
            if (numbers && c != '.') {
                size_t e = i;
                uint32_t n = 0;
                while (e < s.size() && digit(uint8_t(s[e])) && n < 65280) n = n * 10 + uint32_t(s[e++] - '0');
                if (n < 65280) { o += char(0x8D); o += char((((n & 0xC0) >> 2) | ((n >> 8 & 0xC0) >> 4)) ^ 0x54); o += char((n & 0x3F) | 0x40); o += char((n >> 8 & 0x3F) | 0x40); i = e; continue; }
            }
            while (i < s.size() && (digit(uint8_t(s[i])) || s[i] == '.')) o += s[i++];
            right = true; numbers = false;
            continue;
        }
        if (!wordy(c)) { o += s[i++]; right = true; numbers = false; continue; }
        const Word* found = nullptr;
        size_t e = i;
        for (const Word& w : WORDS) {
            if (uint8_t(w.name[0]) != c) { if (uint8_t(w.name[0]) > c) break; continue; }               // (they're in order, by the first letter)
            const size_t n = strlen(w.name);
            size_t k = 0;
            while (k < n && i + k < s.size() && s[i + k] == w.name[k]) k++;
            const bool cut = k && k < n && i + k < s.size() && s[i + k] == '.';
            if (k < n && !cut) continue;
            if (w.job & 1 && i + k + cut < s.size() && wordy(uint8_t(s[i + k + cut]))) break;           // it's the beginning of a name
            found = &w; e = i + k + cut;
            break;
        }
        if (!found) { while (i < s.size() && wordy(uint8_t(s[i]))) o += s[i++]; right = true; numbers = false; continue; }
        int job = found->job;
        const bool named = (found->token == 0xA4 || found->token == 0xF2) && !(job & 8);
        if (job & 8) { o += char(job & 64 ? 0xC8 : job & 4 ? 0xC6 : 0xC7); o += char(found->token); if (!(job & 64) && job & 4) job &= ~4; }
        else o += char(found->token + (job & 64 && !right ? 0x40 : 0));
        if (job & 2) { right = true; numbers = false; }
        if (job & 4) { right = false; numbers = false; }
        i = e;
        if (named) while (i < s.size() && wordy(uint8_t(s[i]))) o += s[i++];
        if (job & 16) numbers = true;
        if (job & 32) return o + s.substr(i);
    }
    return o;
}

// Plain text, or a program already, as a program.
inline bool made(const std::string& s) { return s.size() > 1 && s[0] == 13 && (uint8_t(s[1]) == 0xFF || (s.size() > 4 && uint8_t(s[3]) >= 4)); }
inline std::string program(const std::string& s) {
    if (made(s)) return s;
    std::string o;
    uint32_t n = 9;                                  // numbered as BASIC does it: 10, 11 and so on
    for (size_t i = 0; i < s.size();) {
        const size_t e = std::min(s.find('\n', i), s.size());
        std::string l = s.substr(i, e - i);
        i = e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t a = 0;
        while (a < l.size() && l[a] == ' ') a++;
        n++;
        if (a < l.size() && digit(uint8_t(l[a]))) { n = 0; while (a < l.size() && digit(uint8_t(l[a]))) n = n * 10 + uint32_t(l[a++] - '0'); l.erase(0, a); }
        l = line(l).substr(0, 251);
        if (const size_t f = l.find_first_not_of(' '); f != l.npos && uint8_t(l[f]) == 0x8B) l[f] = char(0xCC);          // an ELSE of an IF with lines of its own
        o += char(13); o += char(n >> 8); o += char(n); o += char(l.size() + 4); o += l;
    }
    return o + "\x0D\xFF";
}

// And the other way. numbers: with its line numbers, if they aren't just 10, 20 and so on, or 10, 11.
inline std::string listing(const std::string& p) {
    if (!made(p)) return p;
    std::string o;
    bool usual = true;
    const uint32_t step = p.size() > 8 && uint8_t(p[3]) + 2u < p.size() && uint8_t(p[uint8_t(p[3]) + 2]) == 11 ? 1 : 10;
    uint32_t want = 10;
    for (size_t i = 0; i + 4 <= p.size() && uint8_t(p[i + 1]) != 0xFF && uint8_t(p[i + 3]) >= 4; i += uint8_t(p[i + 3]), want += step) {
        usual = usual && (uint32_t(uint8_t(p[i + 1])) << 8 | uint8_t(p[i + 2])) == want;
        if (const size_t to = i + uint8_t(p[i + 3]); p.find(char(0x8D), i + 4) < std::min(to, p.size())) usual = false;
    }
    for (size_t i = 0; i + 4 <= p.size() && uint8_t(p[i + 1]) != 0xFF && uint8_t(p[i + 3]) >= 4;) {
        const size_t e = std::min(i + uint8_t(p[i + 3]), p.size());
        if (!usual) o += std::to_string(uint32_t(uint8_t(p[i + 1])) << 8 | uint8_t(p[i + 2]));
        bool quoted = false, plain = false;
        for (size_t k = i + 4; k < e; k++) {
            uint8_t c = uint8_t(p[k]);
            if (c == '"') quoted = !quoted;
            if (c < 0x7F || quoted || plain) { o += char(c); continue; }
            if (c == 0x8D && k + 3 < e) { const uint32_t t = uint8_t(p[k + 1]); o += std::to_string((((t << 2) & 0xC0) ^ uint8_t(p[k + 2])) | uint32_t(((t << 4) & 0xC0) ^ uint8_t(p[k + 3])) << 8); k += 3; continue; }
            int kind = 0;
            if (c >= 0xC6 && c <= 0xC8 && k + 1 < e) { kind = c; c = uint8_t(p[++k]); }
            else if (c == 0xCC) c = 0x8B;
            else if (c >= 0xCF && c <= 0xD3) c = uint8_t(c - 0x40);
            for (const Word& w : WORDS) if (w.token == c && (w.job & 8 ? w.job & 64 ? 0xC8 : w.job & 4 ? 0xC6 : 0xC7 : 0) == kind) { o += w.name; plain = w.job & 32; break; }
        }
        o += '\n';
        i = e;
    }
    return o;
}
}
