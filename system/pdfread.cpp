// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "pdfread.h"
#include "aes.h"
#include "monocypher/monocypher-ed25519.h"
#include "outlines.h"
#include "picture.h"
#include "ui.h"
#include "zip.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace pdf {
namespace {
const Value NOTHING;
bool space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || !c; }
bool ends(char c) { return space(c) || strchr("()<>[]{}/%", c); }
int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
bool has(const std::string& s, const char* w) { return s.find(w) != s.npos; }

// Takes a file apart. short: it came to the end in the middle of something.
struct Lexer {
    const char *p, *e;
    bool cut = false;
    Lexer(const char* a, const char* b) : p(a), e(b) {}
    void skip() { while (p < e) { if (space(*p)) p++; else if (*p == '%') while (p < e && *p != '\n' && *p != '\r') p++; else break; } if (p >= e) cut = true; }
    double number() {
        static const double PARTS[10] = {1, 1e-1, 1e-2, 1e-3, 1e-4, 1e-5, 1e-6, 1e-7, 1e-8, 1e-9};
        bool minus = false, dot = false; uint32_t v = 0; int after = 0; double big = 0;
        while (p < e && (*p == '-' || *p == '+')) minus |= *p++ == '-';
        for (; p < e && ((*p >= '0' && *p <= '9') || *p == '.'); p++) {
            if (*p == '.') { dot = true; continue; }
            if (v >= 400000000) { if (!dot) { big = (big ? big : v) * 10 + (*p - '0'); if (big > 4294967295.0) big = 4294967295.0; } continue; }
            v = v * 10 + uint32_t(*p - '0'); after += dot;
        }
        while (p < e && !ends(*p)) p++;
        const double x = big ? big : after ? v * PARTS[std::min(after, 9)] : v;
        return minus ? -x : x;
    }
    Value next(bool refs = true, int depth = 0) {
        Value v;
        skip();
        if (p >= e) return v;
        const char c = *p;
        if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') {
            v.kind = Value::NUMBER; v.n = number();
            if (refs && c >= '0' && c <= '9') {      // it may be the first part of "12 0 R"
                const char* const was = p; const bool cutWas = cut;
                skip();
                if (p < e && *p >= '0' && *p <= '9') { number(); skip(); if (p < e && *p == 'R' && (p + 1 >= e || ends(p[1]))) { p++; v.kind = Value::REF; return v; } }
                if (p >= e) cut = true;
                p = was; cut = cutWas;
            }
            return v;
        }
        if (c == '/') {
            v.kind = Value::NAME; p++;
            while (p < e && !ends(*p)) { if (*p == '#' && p + 2 < e && hex(p[1]) >= 0 && hex(p[2]) >= 0) { v.s += char(hex(p[1]) << 4 | hex(p[2])); p += 3; } else v.s += *p++; }
            if (p >= e) cut = true;
            return v;
        }
        if (c == '(') {
            v.kind = Value::STRING; p++;
            for (int deep = 1; p < e; p++) {
                if (*p == '\\') {
                    if (++p >= e) break;
                    switch (*p) {
                        case 'n': v.s += '\n'; break; case 'r': v.s += '\r'; break; case 't': v.s += '\t'; break; case 'b': v.s += '\b'; break; case 'f': v.s += '\f'; break;
                        case '\r': if (p + 1 < e && p[1] == '\n') p++; break;
                        case '\n': break;
                        default: if (*p >= '0' && *p <= '7') { int n = 0, k = 0; while (k < 3 && p < e && *p >= '0' && *p <= '7') { n = n * 8 + *p++ - '0'; k++; } p--; v.s += char(n); } else v.s += *p;
                    }
                    continue;
                }
                if (*p == '(') deep++;
                if (*p == ')' && !--deep) { p++; return v; }
                v.s += *p;
            }
            cut = true;
            return v;
        }
        if (c == '<' && (p + 1 >= e || p[1] != '<')) {
            v.kind = Value::STRING; p++;
            int half = -1;
            while (p < e && *p != '>') { const int h = hex(*p++); if (h < 0) continue; if (half < 0) half = h; else { v.s += char(half << 4 | h); half = -1; } }
            if (half >= 0) v.s += char(half << 4);
            if (p < e) p++; else cut = true;
            return v;
        }
        if (c == '[' || c == '<') {
            const bool dict = c == '<';
            p += dict ? 2 : 1;
            v.kind = dict ? Value::DICT : Value::LIST;
            if (depth > 40) return v;
            for (;;) {
                skip();
                if (p >= e) { cut = true; return v; }
                if (!dict && *p == ']') { p++; return v; }
                if (dict && *p == '>') { p += p + 1 < e && p[1] == '>' ? 2 : 1; return v; }
                const char* const was = p;
                Value a = next(refs, depth + 1);
                if (p == was) { p++; continue; }
                if (!dict) { v.list.push_back(std::move(a)); continue; }
                if (a.kind != Value::NAME) continue;
                skip();
                if (p < e && *p == '>') continue;
                v.keys.push_back(std::move(a.s)); v.list.push_back(next(refs, depth + 1));
            }
        }
        if (c == ')' || c == ']' || c == '>' || c == '{' || c == '}') { p++; v.kind = Value::WORD; v.s = std::string(1, c); return v; }
        v.kind = Value::WORD;
        while (p < e && !ends(*p)) v.s += *p++;
        return v;
    }
};

// ------------------------------------------------------------ what data's packed with

struct Sink { std::string& out; size_t most; };
bool add(void* to, const uint8_t* p, size_t n) { Sink& s = *static_cast<Sink*>(to); if (s.out.size() + n > s.most) return false; s.out.append(reinterpret_cast<const char*>(p), n); return true; }
bool flate(const std::string& s, std::string& out, size_t most) {
    Sink k{out, most};
    if (s.size() < 6) return false;
    const bool head = (uint8_t(s[0]) & 15) == 8 && !((uint8_t(s[0]) << 8 | uint8_t(s[1])) % 31);
    const size_t from = head ? 2 : 0;
    return inflate(reinterpret_cast<const uint8_t*>(s.data()) + from, s.size() - from, add, &k) || !out.empty();
}
bool lzw(const std::string& s, std::string& out, size_t most, bool early) {
    struct E { uint16_t before; uint8_t last; uint16_t size; };
    std::vector<E> t(4097);
    for (int i = 0; i < 256; i++) t[size_t(i)] = {0xFFFF, uint8_t(i), 1};
    int bits = 9, next = 258, was = -1; uint32_t hold = 0; int have = 0;
    for (uint8_t c : s) {
        hold = hold << 8 | c; have += 8;
        if (have < bits) continue;
        const int code = int(hold >> (have - bits) & ((1u << bits) - 1)); have -= bits;
        if (code == 257) return true;
        if (code == 256) { bits = 9; next = 258; was = -1; continue; }
        if (code > next || (code == next && was < 0)) return false;
        const int k = code < next ? code : was;
        const size_t n = t[size_t(k)].size, at = out.size();
        if (at + n + 1 > most) return false;
        out.resize(at + n);
        size_t q = at + n; for (int i = k; q > at; i = t[size_t(i)].before) out[--q] = char(t[size_t(i)].last);
        if (code == next) out += out[at];
        if (was >= 0 && next < 4096) { t[size_t(next)] = {uint16_t(was), uint8_t(out[at]), uint16_t(t[size_t(was)].size + 1)}; next++; }
        const int full = next + early;
        bits = full >= 2048 ? 12 : full >= 1024 ? 11 : full >= 512 ? 10 : 9;
        was = code;
    }
    return true;
}
std::string from85(const std::string& s) {
    std::string o; uint32_t v = 0; int n = 0;
    auto put = [&](int k) { for (int i = 0; i < k; i++) o += char(v >> (24 - i * 8)); };
    for (char c : s) {
        if (c == '~') break;
        if (c == 'z' && !n) { o.append(4, char(0)); continue; }
        if (c < '!' || c > 'u') continue;
        v = v * 85 + uint32_t(c - '!');
        if (++n == 5) { put(4); v = 0; n = 0; }
    }
    if (n > 1) { for (int i = n; i < 5; i++) v = v * 85 + 84; put(n - 1); }
    return o;
}
std::string fromHex(const std::string& s) { std::string o; int half = -1; for (char c : s) { if (c == '>') break; const int h = hex(c); if (h < 0) continue; if (half < 0) half = h; else { o += char(half << 4 | h); half = -1; } } if (half >= 0) o += char(half << 4); return o; }
std::string runs(const std::string& s, size_t most) { std::string o; for (size_t i = 0; i < s.size() && o.size() < most;) { const uint8_t n = uint8_t(s[i++]); if (n == 128) break; if (n < 128) { o.append(s, i, n + 1u); i += n + 1u; } else if (i < s.size()) o.append(257u - n, s[i++]); } return o; }
// PNG's way of making rows easier to pack, and TIFF's.
void unpredict(std::string& s, int how, int colours, int bits, int columns) {
    const size_t each = size_t(std::max(1, colours * bits / 8)), row = (size_t(colours) * size_t(bits) * size_t(columns) + 7) / 8;
    if (!row || row > s.size() + 1) return;
    if (how == 2) { if (bits == 8) for (size_t r = 0; r + row <= s.size(); r += row) for (size_t i = each; i < row; i++) s[r + i] = char(s[r + i] + s[r + i - each]); return; }
    size_t to = 0;
    std::string above(row, char(0));
    for (size_t r = 0; r < s.size(); r += row + 1) {
        const int kind = uint8_t(s[r]);
        const size_t n = std::min(row, s.size() - r - 1);
        for (size_t i = 0; i < n; i++) {
            const int x = uint8_t(s[r + 1 + i]), a = i >= each ? uint8_t(s[to + i - each]) : 0, b = uint8_t(above[i]), c = i >= each ? uint8_t(above[i - each]) : 0;
            int v = x;
            switch (kind) {
                case 1: v += a; break; case 2: v += b; break; case 3: v += (a + b) / 2; break;
                case 4: { const int q = a + b - c, da = std::abs(q - a), db = std::abs(q - b), dc = std::abs(q - c); v += da <= db && da <= dc ? a : db <= dc ? b : c; break; }
            }
            s[to + i] = char(v);
        }
        for (size_t i = 0; i < n; i++) above[i] = s[to + i];
        to += n;
    }
    s.resize(to);
}

// ------------------------------------------------------------ letters

// Adobe's names for them, but for those that are what they say.
const char GLYPHS[] = "space 20 exclam 21 quotedbl 22 numbersign 23 dollar 24 percent 25 ampersand 26 quotesingle 27 parenleft 28 parenright 29 asterisk 2A plus 2B comma 2C hyphen 2D period 2E slash 2F zero 30 one 31 two 32 three 33 four 34 five 35 six 36 seven 37 "
    "eight 38 nine 39 colon 3A semicolon 3B less 3C equal 3D greater 3E question 3F at 40 bracketleft 5B backslash 5C bracketright 5D asciicircum 5E underscore 5F grave 60 braceleft 7B bar 7C braceright 7D asciitilde 7E exclamdown A1 cent A2 sterling A3 currency A4 "
    "yen A5 brokenbar A6 section A7 dieresis A8 copyright A9 ordfeminine AA guillemotleft AB logicalnot AC registered AE macron AF degree B0 plusminus B1 twosuperior B2 threesuperior B3 acute B4 mu B5 paragraph B6 periodcentered B7 cedilla B8 onesuperior B9 "
    "ordmasculine BA guillemotright BB onequarter BC onehalf BD threequarters BE questiondown BF Agrave C0 Aacute C1 Acircumflex C2 Atilde C3 Adieresis C4 Aring C5 AE C6 Ccedilla C7 Egrave C8 Eacute C9 Ecircumflex CA Edieresis CB Igrave CC Iacute CD Icircumflex CE "
    "Idieresis CF Eth D0 Ntilde D1 Ograve D2 Oacute D3 Ocircumflex D4 Otilde D5 Odieresis D6 multiply D7 Oslash D8 Ugrave D9 Uacute DA Ucircumflex DB Udieresis DC Yacute DD Thorn DE germandbls DF agrave E0 aacute E1 acircumflex E2 atilde E3 adieresis E4 aring E5 "
    "ae E6 ccedilla E7 egrave E8 eacute E9 ecircumflex EA edieresis EB igrave EC iacute ED icircumflex EE idieresis EF eth F0 ntilde F1 ograve F2 oacute F3 ocircumflex F4 otilde F5 odieresis F6 divide F7 oslash F8 ugrave F9 uacute FA ucircumflex FB udieresis FC "
    "yacute FD thorn FE ydieresis FF endash 2013 emdash 2014 quoteleft 2018 quoteright 2019 quotesinglbase 2C quotedblleft 201C quotedblright 201D quotedblbase 22 bullet 2022 ellipsis 2026 Euro 20AC fi FB01 fl FB02 ff FB00 ffi FB03 ffl FB04 dotlessi 69 minus 2D "
    "guilsinglleft 3C guilsinglright 3E fraction 2F dagger 2A daggerdbl 2A trademark 2122 Scaron 53 scaron 73 Zcaron 5A zcaron 7A nbspace A0 sfthyphen AD middot B7 ";
uint16_t named(const std::string& n) {
    if (n.size() == 1) return uint8_t(n[0]);
    const std::string base = n.substr(0, n.find('.'));
    if (base.size() < 2) return base.empty() ? 0 : uint8_t(base[0]);
    if (base.size() >= 7 && !base.compare(0, 3, "uni")) return uint16_t(strtoul(base.substr(3, 4).c_str(), nullptr, 16));
    if (base[0] == 'u' && base.size() >= 5 && hex(base[1]) >= 0) return uint16_t(strtoul(base.c_str() + 1, nullptr, 16));
    const char* p = GLYPHS;
    while (*p) { const char* const e = strchr(p, ' '); const char* const q = strchr(e + 1, ' '); if (size_t(e - p) == base.size() && !memcmp(p, base.data(), base.size())) return uint16_t(strtoul(e + 1, nullptr, 16)); p = q + 1; }
    return 0;
}
const uint16_t HIGH[32] = {0x20AC, 0, 0x2C, 0x66, 0x22, 0x2026, 0x2A, 0x2A, 0x5E, 0x25, 0x53, 0x3C, 0x4F, 0, 0x5A, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x7E, 0x2122, 0x73, 0x3E, 0x6F, 0, 0x7A, 0x59};       // 80 to 9F, as Windows has them
const uint16_t MAC[128] = {0xC4, 0xC5, 0xC7, 0xC9, 0xD1, 0xD6, 0xDC, 0xE1, 0xE0, 0xE2, 0xE4, 0xE3, 0xE5, 0xE7, 0xE9, 0xE8, 0xEA, 0xEB, 0xED, 0xEC, 0xEE, 0xEF, 0xF1, 0xF3, 0xF2, 0xF4, 0xF6, 0xF5, 0xFA, 0xF9, 0xFB, 0xFC,
    0x2A, 0xB0, 0xA2, 0xA3, 0xA7, 0x2022, 0xB6, 0xDF, 0xAE, 0xA9, 0x2122, 0xB4, 0xA8, 0, 0xC6, 0xD8, 0, 0xB1, 0, 0, 0xA5, 0xB5, 0, 0, 0, 0, 0, 0xAA, 0xBA, 0, 0xE6, 0xF8,
    0xBF, 0xA1, 0xAC, 0, 0x66, 0, 0, 0xAB, 0xBB, 0x2026, 0xA0, 0xC0, 0xC3, 0xD5, 0x4F, 0x6F, 0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0xF7, 0, 0xFF, 0x59, 0x2F, 0x20AC, 0x3C, 0x3E, 0xFB01, 0xFB02,
    0x2A, 0xB7, 0x2C, 0x22, 0x25, 0xC2, 0xCA, 0xC1, 0xCB, 0xC8, 0xCD, 0xCE, 0xCF, 0xCC, 0xD3, 0xD4, 0, 0xD2, 0xDA, 0xDB, 0xD9, 0x69, 0x5E, 0x7E, 0xAF, 0, 0xB7, 0, 0xB8, 0x22, 0, 0};
void put(std::string& o, uint32_t c) {
    switch (c) {
        case 0: return;
        case 0xFB00: o += "ff"; return; case 0xFB01: o += "fi"; return; case 0xFB02: o += "fl"; return; case 0xFB03: o += "ffi"; return; case 0xFB04: o += "ffl"; return;
        case 0xA0: case 0x2002: case 0x2003: case 0x2009: case 0x200A: c = ' '; break;
        case 0x2010: case 0x2011: case 0x2212: c = '-'; break;
        case 0xAD: case 0x200B: case 0xFEFF: return;
        case 0x2122: o += "(TM)"; return;
        case 0x25CF: case 0x25AA: case 0x25A0: case 0xF0B7: case 0xF0A7: case 0x2219: c = 0x2022; break;
    }
    if (c < 32) return;
    o += ui::utf8(c);
}
}

const Value& Value::operator[](const char* key) const {
    if (kind == DICT) for (size_t i = 0; i < keys.size(); i++) if (keys[i] == key) return list[i];
    return NOTHING;
}

struct Font {
    uint8_t face = 1, style = 0;
    bool two = false;                                // two bytes to a letter
    uint16_t code[256] = {};                         // what each is, if it's one
    std::vector<std::pair<uint16_t, uint16_t>> more; // and otherwise, or if the font says so itself: in order
    std::vector<std::pair<uint16_t, std::u16string>> several;
    int first = 0; std::vector<uint16_t> wide;       // in thousandths
    struct Wide { uint16_t a, b, w; };
    std::vector<Wide> widths; int usual = 1000;
    float scale = 0.001f;                           // of its widths

    int width(int c) const {
        if (two) { auto i = std::upper_bound(widths.begin(), widths.end(), c, [](int v, const Wide& w) { return v < w.a; }); if (i != widths.begin() && c <= (--i)->b) return i->w; return usual; }
        if (c >= first && c < first + int(wide.size())) return wide[size_t(c - first)];
        if (!wide.empty()) return usual;
        return OUTLINES[face][style].wide[&ui::glyph(code[c & 255] ? code[c & 255] : ' ', TEXT) - TEXT.glyphs] * 1000 / 2048;
    }
    void say(int c, std::string& o) const {
        for (auto& s : several) if (s.first == c) { for (char16_t x : s.second) put(o, x); return; }
        auto i = std::lower_bound(more.begin(), more.end(), std::pair<uint16_t, uint16_t>{uint16_t(c), 0});
        if (i != more.end() && i->first == c) { put(o, i->second); return; }
        if (!two) put(o, code[c & 255]);
    }
};
File::~File() = default;

// ------------------------------------------------------------ what's in the file

bool File::parse(uint32_t at, Value& v) const {
    for (uint32_t n = 2048;; n *= 4) {
        if (at >= in->size()) return false;
        const uint32_t k = std::min(n, in->size() - at);
        std::string s(k, char(0));
        if (!in->read(at, k, s.data())) return false;
        Lexer l(s.data(), s.data() + k);
        const int number = int(l.next(false).n), age = int(l.next(false).n);
        const Value o = l.next(false);               // 12 0 obj
        if (o.kind == Value::WORD && o.s.compare(0, 3, "obj") == 0) {
            if (o.s.size() > 3) l.p -= o.s.size() - 3;
            v = l.next();
            const Value more = l.next();
            if (v.kind == Value::DICT && more.kind == Value::WORD && more.s == "stream" && l.e - l.p > 2) { if (*l.p == '\r') l.p++; if (*l.p == '\n') l.p++; v.at = at + uint32_t(l.p - s.data()); v.number = number; v.age = uint16_t(age); if (lock) plainly(v, number, age); return true; }
            if (l.e - l.p > 8 || (!l.cut && more.kind == Value::WORD) || k < n) { if (lock) plainly(v, number, age); return v.kind != Value::NONE; }
        } else if (!l.cut || k < n) return false;
        if (n > 4000000) return false;
    }
}
Value File::object(int n) const {
    if (n < 0 || n >= int(table.size())) return {};
    if (auto i = kept.find(n); i != kept.end()) return i->second;
    const Where w = table[size_t(n)];
    Value v;
    if (w.kind == 1) { if (!parse(w.at, v)) return {}; }
    else if (w.kind == 2) {
        if (packedWhich != int(w.at)) {
            packedWhich = -1; packed.clear();
            if (w.at >= table.size() || table[w.at].kind != 1) return {};
            Value s;
            if (!parse(table[w.at].at, s) || !data(s, packed)) return {};
            // Its numbers, and where each is, at the front: that's all that's needed, as words.
            packedWhich = int(w.at);
            const int count = int(get(s, "N").n), first = int(get(s, "First").n);
            packed = std::to_string(count) + " " + std::to_string(first) + "\n" + packed;
        }
        Lexer l(packed.data(), packed.data() + packed.size());
        const int count = int(l.next(false).n), first = int(l.next(false).n);
        const char* const start = strchr(packed.c_str(), '\n') + 1;
        for (int i = 0; i < count; i++) {
            const int which = int(l.next(false).n), at = int(l.next(false).n);
            if (which != n) continue;
            if (at < 0 || start + first + at >= packed.data() + packed.size()) return {};
            Lexer q(start + first + at, packed.data() + packed.size());
            v = q.next();
            break;
        }
    } else return {};
    if (kept.size() > 60) kept.clear();
    if (v.list.size() < 2000) kept[n] = v;
    return v;
}
Value File::follow(const Value& v) const { Value x = v; for (int i = 0; i < 10 && x.kind == Value::REF; i++) x = object(int(x.n)); return x; }

bool File::raw(const Value& v, std::string& out, size_t most) const {
    if (!v.at) return false;
    uint32_t n = uint32_t(std::max(0.0, get(v, "Length").n));
    if (v.at >= in->size()) return false;
    char tail[24] = {};
    if (!n || v.at + n > in->size() || !in->read(v.at + n, std::min<uint32_t>(20, in->size() - v.at - n), tail) || !strstr(tail, "endst")) {
        // It isn't as long as it says, so it's until the word that ends it.
        std::string s; char b[4096];
        for (uint32_t at = v.at; at < in->size() && s.size() < most;) { const uint32_t k = std::min<uint32_t>(sizeof b, in->size() - at); if (!in->read(at, k, b)) break; const size_t from = s.size() > 9 ? s.size() - 9 : 0; s.append(b, k); at += k; if (const size_t e = s.find("endstream", from); e != s.npos) { s.resize(e); break; } }
        out = std::move(s);
        return !out.empty();
    }
    if (n > most) return false;
    out.resize(n);
    return in->read(v.at, n, out.data());
}
bool File::data(const Value& v, std::string& out, size_t most) const {
    std::string s;
    out.clear();
    if (!raw(v, s, most)) return false;
    if (lock && v["Type"].s != "XRef") s = plainly(s, v.number, v.age);
    Value f = get(v, "Filter"), d = get(v, "DecodeParms");
    if (f.kind == Value::NAME) { Value l; l.kind = Value::LIST; l.list.push_back(f); f = l; Value m; m.kind = Value::LIST; m.list.push_back(d); d = m; }
    for (size_t i = 0; f.kind == Value::LIST && i < f.list.size(); i++) {
        const std::string name = follow(f.list[i]).s;
        const Value how = i < d.list.size() ? follow(d.list[i]) : Value();
        std::string o;
        if (name == "FlateDecode" || name == "Fl") { if (!flate(s, o, most)) return false; }
        else if (name == "LZWDecode" || name == "LZW") { const Value early = get(how, "EarlyChange"); if (!lzw(s, o, most, early.kind != Value::NUMBER || early.n)) return false; }
        else if (name == "ASCII85Decode" || name == "A85") o = from85(s);
        else if (name == "ASCIIHexDecode" || name == "AHx") o = fromHex(s);
        else if (name == "RunLengthDecode" || name == "RL") o = runs(s, most);
        else { out = std::move(s); return false; }  // a picture's own way
        if (const int p = int(get(how, "Predictor").n); p > 1) { auto num = [&](const char* k, int usual) { const Value q = get(how, k); return q.kind == Value::NUMBER ? int(q.n) : usual; }; unpredict(o, p, num("Colors", 1), num("BitsPerComponent", 8), num("Columns", 1)); }
        s = std::move(o);
    }
    out = std::move(s);
    return true;
}

// The list of where everything is, and those from before it was last changed.
bool File::list(uint32_t at, int depth) {
    if (depth > 60 || at >= in->size()) return false;
    char b[24] = {};
    if (!in->read(at, std::min<uint32_t>(20, in->size() - at), b)) return false;
    const char* q = b; while (q < b + 20 && space(*q)) q++;
    auto set = [&](uint32_t n, Where w) { if (n > 2000000) return; if (n >= table.size()) table.resize(n + 1); if (!table[n].kind) table[n] = w; };
    Value t;
    if (!strncmp(q, "xref", 4)) {
        // Kept a bit at a time, as there may be a lot of it.
        std::string s; uint32_t from = at + uint32_t(q - b) + 4;
        auto more = [&] { const uint32_t k = std::min<uint32_t>(16384, in->size() - from); if (!k) return false; const size_t was = s.size(); s.resize(was + k); if (!in->read(from, k, &s[was])) return false; from += k; return true; };
        if (!more()) return false;
        size_t p = 0;
        for (;;) {
            if (s.size() - p < 4096) { s.erase(0, p); p = 0; more(); }
            Lexer l(s.data() + p, s.data() + s.size());
            const Value first = l.next(false);
            if (first.kind != Value::NUMBER) break;
            const uint32_t n = uint32_t(l.next(false).n);
            p = size_t(l.p - s.data());
            for (uint32_t i = 0; i < n; i++) {
                if (s.size() - p < 64) { s.erase(0, p); p = 0; if (!more() && s.size() < 10) return false; }
                Lexer e(s.data() + p, s.data() + s.size());
                const uint32_t where = uint32_t(e.next(false).n); e.next(false);
                const Value kind = e.next(false);
                if (kind.kind != Value::WORD) return false;
                if (kind.s == "n" && where) set(uint32_t(first.n) + i, {where, 0, 1}); else if (kind.s == "f") set(uint32_t(first.n) + i, {0, 0, 3});
                p = size_t(e.p - s.data());
            }
        }
        while (s.size() - p < 8192 && more()) {}
        Lexer l(s.data() + p, s.data() + s.size());
        if (l.next().s != "trailer") return false;
        t = l.next();
    } else {
        if (!parse(at, t) || !t.at) return false;
        std::string s;
        if (!data(t, s)) return false;
        const Value w = get(t, "W"), index = get(t, "Index");
        if (w.list.size() < 3) return false;
        const int a = int(w.list[0].n), c = int(w.list[1].n), d = int(w.list[2].n);
        if (a < 0 || c < 0 || d < 0 || a + c + d < 1 || a + c + d > 24) return false;
        size_t p = 0;
        auto number = [&](int k, uint32_t usual) { if (!k) return usual; uint32_t v = 0; while (k--) v = v << 8 | uint8_t(s[p++]); return v; };
        for (size_t i = 0; i < std::max<size_t>(1, index.list.size() / 2); i++) {
            const uint32_t first = index.list.empty() ? 0 : uint32_t(index.list[i * 2].n), n = index.list.empty() ? uint32_t(get(t, "Size").n) : uint32_t(index.list[i * 2 + 1].n);
            for (uint32_t k = 0; k < n && p + size_t(a + c + d) <= s.size(); k++) { const uint32_t kind = number(a, 1), where = number(c, 0), part = number(d, 0); set(first + k, {where, uint16_t(part), uint8_t(kind == 1 || kind == 2 ? kind : 3)}); }
        }
    }
    if (trailer.kind == Value::NONE || trailer["Root"].kind == Value::NONE) trailer = t;
    if (t["XRefStm"].kind == Value::NUMBER) list(uint32_t(t["XRefStm"].n), depth + 1);
    if (t["Prev"].kind == Value::NUMBER) list(uint32_t(t["Prev"].n), depth + 1);
    return true;
}
bool File::search() {
    table.clear(); kept.clear(); packedWhich = -1;
    Value t;
    std::string s; std::vector<uint32_t> packedOnes;
    for (uint32_t at = 0; at < in->size();) {
        const uint32_t k = std::min<uint32_t>(16384, in->size() - at), was = uint32_t(s.size());
        s.resize(was + k);
        if (!in->read(at, k, &s[was])) return false;
        const uint32_t base = at - was; at += k;
        for (size_t p = 0; (p = s.find(" obj", p)) != s.npos; p += 4) {
            size_t q = p; while (q && s[q - 1] >= '0' && s[q - 1] <= '9') q--;
            if (q == p || !q || s[q - 1] != ' ') continue;
            size_t r = q - 1; while (r && s[r - 1] >= '0' && s[r - 1] <= '9') r--;
            const uint32_t n = uint32_t(strtoul(s.c_str() + r, nullptr, 10));
            if (r == q - 1 || n > 2000000) continue;
            if (n >= table.size()) table.resize(n + 1);
            table[n] = {base + uint32_t(r), 0, 1};
            const std::string_view what(s.data() + p, std::min<size_t>(300, s.size() - p));
            if (what.find("/ObjStm") != what.npos) packedOnes.push_back(n);
            if (what.find("/Catalog") != what.npos) { trailer = Value(); trailer.kind = Value::DICT; trailer.keys = {"Root"}; Value v; v.kind = Value::REF; v.n = n; trailer.list = {v}; }
        }
        s.erase(0, s.size() > 400 ? s.size() - 400 : 0);
        ui::poll();
    }
    for (uint32_t n : packedOnes) {
        Value o; std::string d;
        if (!parse(table[n].at, o) || !data(o, d)) continue;
        Lexer l(d.data(), d.data() + d.size());
        for (int i = int(get(o, "N").n), k = 0; k < i; k++) { const uint32_t which = uint32_t(l.next(false).n); l.next(false); if (which > 2000000) break; if (which >= table.size()) table.resize(which + 1); if (!table[which].kind) { table[which] = {n, uint16_t(k), 2}; } if (trailer["Root"].kind == Value::NONE && object(int(which))["Type"].s == "Catalog") { trailer = Value(); trailer.kind = Value::DICT; trailer.keys = {"Root"}; Value v; v.kind = Value::REF; v.n = which; trailer.list = {v}; } }
    }
    return trailer["Root"].kind == Value::REF;
}

// ------------------------------------------------------------ passwords

namespace {
struct Md5 {
    uint32_t h[4] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476};
    static void of(const std::string& s, uint8_t out[16]) {
        static const uint8_t TURNS[16] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};
        static uint32_t k[64];
        if (!k[0]) for (int i = 0; i < 64; i++) k[i] = uint32_t(std::floor(std::fabs(std::sin(double(i + 1))) * 4294967296.0));
        Md5 m;
        std::string d = s; d += char(0x80); while (d.size() % 64 != 56) d += char(0);
        for (int i = 0; i < 8; i++) d += char(uint64_t(s.size()) * 8 >> (i * 8));
        for (size_t p = 0; p < d.size(); p += 64) {
            uint32_t w[16], a = m.h[0], b = m.h[1], c = m.h[2], e = m.h[3];
            for (size_t i = 0; i < 16; i++) w[i] = Aes::get(reinterpret_cast<const uint8_t*>(d.data()) + p + i * 4);
            for (int i = 0; i < 64; i++) {
                const uint32_t f = i < 16 ? (b & c) | (~b & e) : i < 32 ? (e & b) | (~e & c) : i < 48 ? b ^ c ^ e : c ^ (b | ~e);
                const int g = i < 16 ? i : i < 32 ? (5 * i + 1) & 15 : i < 48 ? (3 * i + 5) & 15 : (7 * i) & 15;
                const uint32_t t = a + f + k[i] + w[g]; const int n = TURNS[i / 16 * 4 + (i & 3)];
                a = e; e = c; c = b; b += t << n | t >> (32 - n);
            }
            m.h[0] += a; m.h[1] += b; m.h[2] += c; m.h[3] += e;
        }
        for (int i = 0; i < 4; i++) Aes::put(out + i * 4, m.h[i]);
    }
    static std::string of(const std::string& s) { std::string o(16, char(0)); of(s, reinterpret_cast<uint8_t*>(o.data())); return o; }
};
std::string rc4(const std::string& key, const std::string& s) {
    uint8_t t[256], i = 0, j = 0;
    if (key.empty()) return s;
    for (int k = 0; k < 256; k++) t[k] = uint8_t(k);
    for (int k = 0; k < 256; k++) { j = uint8_t(j + t[k] + uint8_t(key[size_t(k) % key.size()])); std::swap(t[k], t[j]); }
    j = 0;
    std::string o = s;
    for (char& c : o) { i++; j = uint8_t(j + t[i]); std::swap(t[i], t[j]); c = char(uint8_t(c) ^ t[uint8_t(t[i] + t[j])]); }
    return o;
}
std::string sha256(const std::string& s) {
    static uint32_t k[64];
    static const uint32_t FIRST[8] = {0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19};
    if (!k[0]) for (int n = 2, i = 0; i < 64; n++) { bool prime = true; for (int q = 2; q * q <= n; q++) prime = prime && n % q; if (prime) { const double r = std::cbrt(double(n)); k[i++] = uint32_t((r - std::floor(r)) * 4294967296.0); } }
    uint32_t h[8]; memcpy(h, FIRST, sizeof h);
    auto ror = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    std::string d = s; d += char(0x80); while (d.size() % 64 != 56) d += char(0);
    for (int i = 7; i >= 0; i--) d += char(uint64_t(s.size()) * 8 >> (i * 8));
    for (size_t p = 0; p < d.size(); p += 64) {
        uint32_t w[64], v[8];
        for (size_t i = 0; i < 16; i++) w[i] = uint32_t(uint8_t(d[p + i * 4])) << 24 | uint32_t(uint8_t(d[p + i * 4 + 1])) << 16 | uint32_t(uint8_t(d[p + i * 4 + 2])) << 8 | uint8_t(d[p + i * 4 + 3]);
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(v, h, sizeof v);
        for (int i = 0; i < 64; i++) {
            const uint32_t a = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i], b = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int q = 7; q; q--) v[q] = v[q - 1];
            v[4] += a; v[0] = a + b;
        }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    }
    std::string o; for (uint32_t x : h) for (int i = 3; i >= 0; i--) o += char(x >> i * 8);
    return o;
}
std::string sha512(const std::string& s, bool less) {
    crypto_sha512_ctx c; crypto_sha512_init(&c);
    static const uint64_t LESS[8] = {0xCBBB9D5DC1059ED8, 0x629A292A367CD507, 0x9159015A3070DD17, 0x152FECD8F70E5939, 0x67332667FFC00B31, 0x8EB44A8768581511, 0xDB0C2E0D64F98FA7, 0x47B5481DBEFA4FA4};       // SHA-384's the same, but for where it starts
    if (less) memcpy(c.hash, LESS, sizeof LESS);
    uint8_t o[64]; crypto_sha512_update(&c, reinterpret_cast<const uint8_t*>(s.data()), s.size()); crypto_sha512_final(&c, o);
    return std::string(reinterpret_cast<char*>(o), less ? 48 : 64);
}
// The newest kind makes hard work of it, on purpose.
std::string harder(const std::string& password, const std::string& salt, bool newest) {
    std::string k = sha256(password + salt);
    if (!newest) return k;
    for (int i = 0;; i++) {
        std::string e; for (int n = 0; n < 64; n++) e += password + k;
        const Aes a(reinterpret_cast<const uint8_t*>(k.data()), 16);
        uint8_t was[16]; memcpy(was, k.data() + 16, 16);
        uint8_t* const p = reinterpret_cast<uint8_t*>(e.data());
        for (size_t q = 0; q + 16 <= e.size(); q += 16) { for (size_t n = 0; n < 16; n++) p[q + n] ^= was[n]; a.block(p + q, true); memcpy(was, p + q, 16); }
        int sum = 0; for (int n = 0; n < 16; n++) sum += p[n];
        k = sum % 3 == 0 ? sha256(e) : sha512(e, sum % 3 == 1);
        if (i >= 63 && uint8_t(e.back()) <= i - 31) break;
        if (!(i & 7) && pages::breathe) pages::breathe();
    }
    return k.substr(0, 32);
}
const uint8_t PAD[] = {0x28, 0xBF, 0x4E, 0x5E, 0x4E, 0x75, 0x8A, 0x41, 0x64, 0x00, 0x4E, 0x56, 0xFF, 0xFA, 0x01, 0x08, 0x2E, 0x2E, 0x00, 0xB6, 0xD0, 0x68, 0x3E, 0x80, 0x2F, 0x0C, 0xA9, 0xFE, 0x64, 0x53, 0x69, 0x7A};
}

bool File::unlock(const std::string& password) {
    lock = 0;                                        // what says how it's locked isn't
    const Value e = get(trailer, "Encrypt"), id = get(trailer, "ID");
    const int v = int(get(e, "V").n), r = int(get(e, "R").n);
    const std::string o = get(e, "O").s, u = get(e, "U").s;
    int kind = v >= 5 ? 3 : 1;
    if (v >= 4) {
        const std::string f = get(e, "StmF").s, how = get(get(get(e, "CF"), f.c_str()), "CFM").s;
        kind = how == "V2" ? 1 : how == "AESV2" ? 2 : how == "AESV3" ? 3 : 4;
    }
    if (v >= 5) {
        const std::string p = password.substr(0, 127), ue = get(e, "UE").s;
        if (u.size() < 48 || ue.size() < 32 || harder(p, u.substr(32, 8), r >= 6) != u.substr(0, 32)) return false;
        const std::string k = harder(p, u.substr(40, 8), r >= 6);
        const uint8_t none[16] = {};
        key = ue.substr(0, 32);
        Aes(reinterpret_cast<const uint8_t*>(k.data()), 32).unchain(reinterpret_cast<uint8_t*>(key.data()), 32, none);
    } else {
        const std::string pad(reinterpret_cast<const char*>(PAD), 32), first = id.list.empty() ? "" : follow(id.list[0]).s;
        const size_t n = r < 3 ? 5 : v == 4 ? 16 : size_t(std::clamp(int(get(e, "Length").n) / 8, 5, 16));
        std::string s = (password + pad).substr(0, 32) + o.substr(0, 32);
        const uint32_t p = uint32_t(int64_t(get(e, "P").n));
        for (int i = 0; i < 4; i++) s += char(p >> i * 8);
        s += first;
        if (r >= 4 && get(e, "EncryptMetadata").s == "false") s.append(4, char(0xFF));
        key = Md5::of(s);
        if (r >= 3) for (int i = 0; i < 50; i++) key = Md5::of(key.substr(0, n));
        key.resize(n);
        std::string test = r < 3 ? rc4(key, pad) : rc4(key, Md5::of(pad + first));
        if (r >= 3) for (int i = 1; i < 20; i++) { std::string k = key; for (char& c : k) c = char(c ^ i); test = rc4(k, test); }
        if (u.size() < 16 || test.compare(0, 16, u, 0, 16)) return false;
    }
    lock = kind; shut = false; kept.clear(); packedWhich = -1;
    std::string why;
    return ready(why);
}
std::string File::plainly(const std::string& s, int number, int age) const {
    if (lock == 4) return s;
    std::string k = key;
    if (lock < 3) {
        for (int i = 0; i < 3; i++) k += char(number >> i * 8);
        k += char(age); k += char(age >> 8);
        if (lock == 2) k += "sAlT";
        k = Md5::of(k).substr(0, std::min<size_t>(key.size() + 5, 16));
        if (lock == 1) return rc4(k, s);
    }
    if (s.size() < 32 || k.size() < 16) return "";
    std::string o = s.substr(16, (s.size() - 16) & ~size_t(15));
    Aes(reinterpret_cast<const uint8_t*>(k.data()), int(k.size())).unchain(reinterpret_cast<uint8_t*>(o.data()), o.size(), reinterpret_cast<const uint8_t*>(s.data()));
    if (const uint8_t extra = uint8_t(o.back()); extra <= 16 && extra <= o.size()) o.resize(o.size() - extra);
    return o;
}
void File::plainly(Value& v, int number, int age) const { if (v.kind == Value::STRING) v.s = plainly(v.s, number, age); for (auto& x : v.list) plainly(x, number, age); }

bool File::open(std::unique_ptr<Input> i, std::string& why) {
    in = std::move(i);
    std::string s(std::min<uint32_t>(2048, in->size()), char(0));
    if (s.size() < 20 || !in->read(0, uint32_t(s.size()), s.data()) || s.find("%PDF") == s.npos) { why = "It isn't really a PDF."; return false; }
    in->read(in->size() - uint32_t(s.size()), uint32_t(s.size()), s.data());
    const size_t p = s.rfind("startxref");
    if (p == s.npos || !list(uint32_t(strtoul(s.c_str() + p + 9, nullptr, 10)), 0)) trailer = Value();
    if (trailer["Encrypt"].kind != Value::NONE) { if (unlock("")) return true; if (lock) { why = "It's damaged, or it's a kind that can't be read here."; return false; } shut = true; return true; }
    return ready(why);
}
bool File::ready(std::string& why) {
    auto works = [&] { const Value root = get(trailer, "Root"), tree = get(root, "Pages"); many = int(get(tree, "Count").n); Value one; return many > 0 && find(0, one); };
    if (!works()) {
        const bool was = lock;
        if (!was) trailer = Value();
        if (was || !search() || !works()) { why = "It's damaged, or it's a kind that can't be read here."; return false; }
    }
    Value one; find(0, one);
    const Value box = get(one, "CropBox").kind == Value::LIST ? get(one, "CropBox") : get(one, "MediaBox");
    if (box.list.size() == 4) { w = int(std::abs(follow(box.list[2]).n - follow(box.list[0]).n) * 20); h = int(std::abs(follow(box.list[3]).n - follow(box.list[1]).n) * 20); }
    if (int(get(one, "Rotate").n) % 180) std::swap(w, h);
    if (w < 200 || h < 200 || w > 400000 || h > 400000) { w = 11906; h = 16838; }
    return true;
}
std::string File::title() const {
    const Value t = get(get(trailer, "Info"), "Title");
    std::string o;
    if (t.s.size() > 1 && t.s[0] == '\xFE' && t.s[1] == '\xFF') for (size_t i = 2; i + 1 < t.s.size(); i += 2) put(o, uint32_t(uint8_t(t.s[i]) << 8 | uint8_t(t.s[i + 1])));
    else for (uint8_t c : t.s) put(o, c >= 128 && c < 160 ? HIGH[c - 128] : c);
    return o;
}
// Page i, with what it has from those above it.
bool File::find(int i, Value& page) const {
    Value n = get(get(trailer, "Root"), "Pages");
    static const char* const DOWN[] = {"Resources", "MediaBox", "CropBox", "Rotate"};
    Value from[4];
    for (int depth = 0; depth < 40; depth++) {
        for (int k = 0; k < 4; k++) if (n[DOWN[k]].kind != Value::NONE) from[k] = n[DOWN[k]];
        const Value kids = get(n, "Kids");
        if (kids.kind != Value::LIST) {
            if (i || n.kind != Value::DICT) return false;
            for (int k = 0; k < 4; k++) if (n[DOWN[k]].kind == Value::NONE && from[k].kind != Value::NONE) { n.keys.push_back(DOWN[k]); n.list.push_back(from[k]); }
            page = std::move(n);
            return true;
        }
        bool found = false;
        for (auto& k : kids.list) {
            Value c = follow(k);
            const int many_ = c["Kids"].kind == Value::NONE ? 1 : int(get(c, "Count").n);
            if (i < many_) { n = std::move(c); found = true; break; }
            i -= many_;
        }
        if (!found) return false;
    }
    return false;
}

std::shared_ptr<Font> File::font(const Value& ref) const {
    const int id = ref.kind == Value::REF ? int(ref.n) : -1;
    if (id >= 0) if (auto i = fonts.find(id); i != fonts.end()) return i->second;
    auto f = std::make_shared<Font>();
    const Value v = follow(ref);
    Value own = v;
    const std::string kind = get(v, "Subtype").s;
    if (kind == "Type0") { f->two = true; const Value d = get(v, "DescendantFonts"); own = d.kind == Value::LIST && !d.list.empty() ? follow(d.list[0]) : d; }
    const Value about = get(own, "FontDescriptor");
    std::string name = get(v, "BaseFont").s;
    if (name.size() > 7 && name[6] == '+') name.erase(0, 7);
    name = low(name);
    const int flags = int(get(about, "Flags").n);
    f->face = has(name, "cour") || has(name, "mono") || has(name, "consol") || has(name, "typewr") || has(name, "cmtt") || has(name, "lmtt") || flags & 1 ? 3 : has(name, "calibri") || has(name, "carlito") || has(name, "sans") || has(name, "segoe") || has(name, "verdana") || has(name, "tahoma") ? 0
        : has(name, "arial") || has(name, "helv") || has(name, "heros") || has(name, "cmss") || has(name, "lmss") ? 1 : has(name, "times") || has(name, "roman") || has(name, "serif") || has(name, "georgia") || has(name, "garamond") || has(name, "book") || has(name, "palat") || has(name, "minion") || has(name, "cambria") || !name.compare(0, 2, "cm") || !name.compare(0, 2, "lm") || flags & 2 ? 2 : 1;
    if (has(name, "bold") || has(name, "black") || has(name, "heavy") || has(name, "demi") || has(name, "cmbx") || flags & 0x40000) f->style |= 1;
    if (has(name, "ital") || has(name, "obli") || has(name, "cmti") || (flags & 64 && !has(name, "roman"))) f->style |= 2;
    if (f->two) {
        const Value dw = get(own, "DW"), w = get(own, "W");
        if (dw.kind == Value::NUMBER) f->usual = int(dw.n);
        for (size_t i = 0; i + 1 < w.list.size();) {
            const int a = int(follow(w.list[i]).n); const Value b = follow(w.list[i + 1]);
            if (b.kind == Value::LIST) { for (size_t k = 0; k < b.list.size(); k++) f->widths.push_back({uint16_t(a + int(k)), uint16_t(a + int(k)), uint16_t(std::max(0.0, follow(b.list[k]).n))}); i += 2; }
            else if (i + 2 < w.list.size()) { f->widths.push_back({uint16_t(a), uint16_t(b.n), uint16_t(std::max(0.0, follow(w.list[i + 2]).n))}); i += 3; } else break;
        }
        std::sort(f->widths.begin(), f->widths.end(), [](const Font::Wide& a, const Font::Wide& b) { return a.a < b.a; });
    } else {
        const Value e = get(v, "Encoding"), w = get(v, "Widths");
        const std::string base = e.kind == Value::NAME ? e.s : get(e, "BaseEncoding").s;
        for (int c = 32; c < 256; c++) f->code[c] = c < 127 ? uint16_t(c) : c < 128 ? 0 : base == "MacRomanEncoding" ? MAC[c - 128] : c < 160 ? HIGH[c - 128] : uint16_t(c);
        if (has(name, "symbol")) f->code[0xB7] = 0x2022;
        if (has(name, "dingbat")) for (int c = 'l'; c <= 'w'; c++) f->code[c] = 0x2022;
        // One with letters of its own, and TeX's, have these low down.
        if (e.kind == Value::NONE) { static const uint16_t TEX[5] = {0xFB00, 0xFB01, 0xFB02, 0xFB03, 0xFB04}; if (!name.compare(0, 2, "cm")) for (int c = 0; c < 5; c++) f->code[11 + c] = TEX[c]; }
        const Value d = get(e, "Differences");
        int c = 0;
        for (auto& x : d.list) { const Value q = follow(x); if (q.kind == Value::NUMBER) c = int(q.n); else if (q.kind == Value::NAME && c >= 0 && c < 256) f->code[c++] = named(q.s); }
        f->first = int(get(v, "FirstChar").n);
        for (auto& x : w.list) f->wide.push_back(uint16_t(std::clamp(follow(x).n, 0.0, 65535.0)));
        if (!f->wide.empty()) { const Value m = get(about, "MissingWidth"); f->usual = int(m.n); }
        if (kind == "Type3") { const Value m = get(v, "FontMatrix"); if (m.list.size() == 6 && m.list[0].n) f->scale = float(std::abs(m.list[0].n)); }
    }
    // What its letters are, if it says so itself.
    std::string s;
    if (const Value u = get(v, "ToUnicode"); u.at && data(u, s)) {
        Lexer l(s.data(), s.data() + s.size());
        auto num = [](const std::string& x) { uint32_t n = 0; for (uint8_t c : x) n = n << 8 | c; return n; };
        auto words = [&](uint32_t c, const std::string& to, uint32_t on = 0) {
            if (to.size() <= 2) { f->more.push_back({uint16_t(c), uint16_t(num(to) + on)}); return; }
            std::u16string t; for (size_t i = 0; i + 1 < to.size() && i < 16; i += 2) t += char16_t(uint8_t(to[i]) << 8 | uint8_t(to[i + 1]));
            t.back() = char16_t(t.back() + on);
            f->several.push_back({uint16_t(c), t});
        };
        std::string last;
        while (!l.cut) {
            const Value t = l.next(false);
            if (t.kind != Value::WORD) continue;
            if (t.s == "beginbfchar") for (;;) { const Value a = l.next(false); if (a.kind != Value::STRING) break; const Value b = l.next(false); words(num(a.s), b.s); }
            else if (t.s == "beginbfrange") for (;;) {
                const Value a = l.next(false); if (a.kind != Value::STRING) break;
                const Value b = l.next(false), c = l.next(false);
                const uint32_t x = num(a.s), y = std::min(num(b.s), x + 4096);
                for (uint32_t k = x; k <= y; k++) if (c.kind == Value::LIST) { if (k - x < c.list.size()) words(k, c.list[k - x].s); } else words(k, c.s, k - x);
            }
        }
        std::sort(f->more.begin(), f->more.end());
    }
    if (id >= 0) { if (fonts.size() > 40) fonts.clear(); fonts[id] = f; }
    return f;
}

// ------------------------------------------------------------ what's on a page

struct Matrix {
    float a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Matrix then(const Matrix& m) const { return {a * m.a + b * m.c, a * m.b + b * m.d, c * m.a + d * m.c, c * m.b + d * m.d, e * m.a + f * m.c + m.e, e * m.b + f * m.d + m.f}; }
    float x(float p, float q) const { return p * a + q * c + e; }
    float y(float p, float q) const { return p * b + q * d + f; }
};
struct Paint { int32_t colour = 0; int parts = 1; bool ink = false; };             // ink: it's how much there is, so 0 is none
struct Gone { int x0 = -2000000, y0 = -2000000, x1 = 2000000, y1 = 2000000; };
struct Look {
    Matrix m;                                        // to 20ths of a point, from the top left
    Paint fill, line;
    float thick = 1, apart = 0, spaces = 0, across = 1, down = 0, up = 0, size = 0;
    int how = 0;
    std::shared_ptr<Font> font;
    Gone clip;
};
struct State { Look look; std::vector<Look> kept; int boxes = 0, wide = 0, tall = 0; };

namespace {
int32_t rgb(float r, float g, float b) { auto k = [](float v) { return int32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); }; return k(r) << 16 | k(g) << 8 | k(b); }
int32_t colour(const std::vector<Value>& v, bool ink) {
    std::vector<float> n; for (auto& x : v) if (x.kind == Value::NUMBER) n.push_back(float(x.n));
    if (n.size() >= 4) return rgb((1 - n[0]) * (1 - n[3]), (1 - n[1]) * (1 - n[3]), (1 - n[2]) * (1 - n[3]));
    if (n.size() == 3) return rgb(n[0], n[1], n[2]);
    if (n.empty()) return 0x909090;                  // a pattern
    const float g = ink ? 1 - n[0] : n[0];
    return rgb(g, g, g);
}
struct Point { int x, y; };
int whole(float v) { return v > 500000.0f ? 500000 : v < -500000.0f ? -500000 : int(v); }        // damaged ones say anything
}

void File::page(int i, pages::Taker& to) const {
    Value p;
    if (!find(i, p)) return;
    Value box = get(p, "CropBox"); if (box.list.size() != 4) box = get(p, "MediaBox");
    float b[4] = {0, 0, w / 20.0f, h / 20.0f};
    if (box.list.size() == 4) for (size_t k = 0; k < 4; k++) b[k] = follow(box.list[k]).n;
    if (b[0] > b[2]) std::swap(b[0], b[2]);
    if (b[1] > b[3]) std::swap(b[1], b[3]);
    const int turn = sideways ? 0 : ((int(get(p, "Rotate").n) / 90) % 4 + 4) % 4;
    const float pw = std::max(1.0f, b[2] - b[0]), ph = std::max(1.0f, b[3] - b[1]), sw = turn & 1 ? ph : pw, sh = turn & 1 ? pw : ph, k = std::min(w / sw, h / sh);
    State s;
    s.wide = w; s.tall = h;
    s.look.m = turn == 0 ? Matrix{k, 0, 0, -k, -b[0] * k, b[3] * k} : turn == 1 ? Matrix{0, k, k, 0, -b[1] * k, -b[0] * k} : turn == 2 ? Matrix{-k, 0, 0, k, b[2] * k, -b[1] * k} : Matrix{0, -k, -k, 0, b[3] * k, b[2] * k};
    const Value c = get(p, "Contents");
    std::string all, one;
    if (c.kind == Value::LIST) { for (auto& x : c.list) if (data(follow(x), one)) all += one + "\n"; }
    else data(c, all);
    run(all, get(p, "Resources"), s, to, 0);
}

void File::picture(const Value& x, const State& st, pages::Taker& to) const {
    const Matrix& m = st.look.m;
    const float x0 = std::min({m.x(0, 0), m.x(1, 0), m.x(0, 1), m.x(1, 1)}), x1 = std::max({m.x(0, 0), m.x(1, 0), m.x(0, 1), m.x(1, 1)}), y0 = std::min({m.y(0, 0), m.y(1, 0), m.y(0, 1), m.y(1, 1)}), y1 = std::max({m.y(0, 0), m.y(1, 0), m.y(0, 1), m.y(1, 1)});
    if (x1 < st.look.clip.x0 || x0 > st.look.clip.x1 || y1 < st.look.clip.y0 || y0 > st.look.clip.y1 || x1 - x0 < 10 || y1 - y0 < 10) return;
    const int pw = int(get(x, "Width").n), ph = int(get(x, "Height").n), bits = get(x, "ImageMask").s == "true" ? 1 : std::max(1, int(get(x, "BitsPerComponent").n));
    static struct { const File* f = nullptr; uint32_t at = 0; std::shared_ptr<Document::Object> o; } last[4]; static int next = 0;
    std::shared_ptr<Document::Object> o;
    if (onlyWords) { to.picture(o, whole(x0), whole(y0), whole(x1 - x0), whole(y1 - y0)); return; }
    for (auto& l : last) if (l.f == this && l.at == x.at) o = l.o;
    auto grey = [&] { to.box(whole(x0), whole(y0), whole(x1 - x0), whole(y1 - y0), 0xB0B0B0); };
    if (!o) {
        std::string d;
        const bool plain_ = data(x, d, 3000000);
        o = std::make_shared<Document::Object>();
        o->picture.w = whole(x1 - x0); o->picture.h = whole(y1 - y0);
        if (!plain_) {
            if (d.size() < 4 || d[0] != '\xFF' || d[1] != '\xD8') { grey(); return; }        // one that can't be shown
            o->picture.data = std::move(d); o->picture.kind = "jpg";
        } else {
            if (pw < 1 || ph < 1 || pw > 20000 || ph > 20000) return;
            Value space_ = get(x, "ColorSpace");
            std::string kind = space_.kind == Value::LIST && !space_.list.empty() ? follow(space_.list[0]).s : space_.s, colours;
            int parts = kind == "DeviceRGB" || kind == "RGB" || kind == "CalRGB" || kind == "Lab" ? 3 : kind == "DeviceCMYK" || kind == "CMYK" ? 4 : 1, base = 3;
            if (kind == "ICCBased" && space_.list.size() > 1) parts = std::max(1, int(get(follow(space_.list[1]), "N").n));
            if ((kind == "Indexed" || kind == "I") && space_.list.size() > 3) {
                const Value b = follow(space_.list[1]), t = follow(space_.list[3]);
                const std::string bk = b.kind == Value::LIST && !b.list.empty() ? follow(b.list[0]).s : b.s;
                base = bk == "DeviceGray" || bk == "CalGray" ? 1 : bk == "DeviceCMYK" ? 4 : bk == "ICCBased" && b.list.size() > 1 ? std::max(1, int(get(follow(b.list[1]), "N").n)) : 3;
                if (t.at) data(t, colours); else colours = t.s;
            }
            const bool ink = kind == "Separation" || kind == "DeviceN", mask = get(x, "ImageMask").s == "true";
            const Value turn = get(x, "Decode");
            bool other = turn.list.size() > 1 && follow(turn.list[0]).n > follow(turn.list[1]).n;
            const size_t row = (size_t(pw) * size_t(parts) * size_t(bits) + 7) / 8;
            // Down to no more than the Psion can use.
            const int gw = std::min(pw, 600), gh = std::max(1, std::min(ph, int(int64_t(ph) * gw / pw) > 900 ? 900 : int(int64_t(ph) * gw / pw)));
            picture::Grey g; g.w = gw; g.h = gh; g.dots.assign(size_t(gw * gh), 255);
            std::vector<uint32_t> sum(size_t(gw), 0); std::vector<uint16_t> n(size_t(gw), 0);
            const uint8_t* const q = reinterpret_cast<const uint8_t*>(d.data());
            for (int y = 0, at = 0; y < ph; y++) {
                if (size_t(y + 1) * row <= d.size()) for (int i = 0; i < pw; i++) {
                    int v[4] = {};
                    for (int c = 0; c < std::min(parts, 4); c++) { const size_t bit = (size_t(i) * size_t(parts) + size_t(c)) * size_t(bits); const uint8_t* const r = q + size_t(y) * row + bit / 8; v[c] = bits == 8 ? *r : bits == 16 ? *r : (*r >> (8 - bits - int(bit & 7)) & ((1 << bits) - 1)); if (bits < 8 && colours.empty()) v[c] = v[c] * 255 / ((1 << bits) - 1); }
                    int l;
                    if (!colours.empty()) { const size_t k = size_t(v[0]) * size_t(base); auto u = [&](size_t j) { return j < colours.size() ? int(uint8_t(colours[j])) : 0; }; l = base == 1 ? u(k) : base == 4 ? (255 - (u(k) * 77 + u(k + 1) * 151 + u(k + 2) * 28) / 256) * (255 - u(k + 3)) / 255 : (u(k) * 77 + u(k + 1) * 151 + u(k + 2) * 28) >> 8; }
                    else l = parts == 3 ? (v[0] * 77 + v[1] * 151 + v[2] * 28) >> 8 : parts == 4 ? (255 - ((v[0] * 77 + v[1] * 151 + v[2] * 28) >> 8)) * (255 - v[3]) / 255 : v[0];
                    if (other != ink) l = 255 - l;
                    const size_t to_ = size_t(int64_t(i) * gw / pw);
                    sum[to_] += uint32_t(l); n[to_]++;
                }
                if (int(int64_t(y + 1) * gh / ph) > at || y == ph - 1) { if (at < gh) for (size_t i = 0; i < size_t(gw); i++) if (n[i]) g.dots[size_t(at * gw) + i] = uint8_t(sum[i] / n[i]); at = int(int64_t(y + 1) * gh / ph); std::fill(sum.begin(), sum.end(), 0); std::fill(n.begin(), n.end(), uint16_t(0)); }
            }
            if (mask) { const int l = ((st.look.fill.colour >> 16 & 255) * 77 + (st.look.fill.colour >> 8 & 255) * 151 + (st.look.fill.colour & 255) * 28) >> 8; for (uint8_t& v : g.dots) v = uint8_t(l + (255 - l) * v / 255); }
            d = std::string();
            const std::vector<uint8_t> four = picture::shown(g, gw, gh);
            o->picture.data = picture::png(four.data(), gw, gh, (gw + 3) / 4); o->picture.kind = "png";
        }
        last[next] = {this, x.at, o}; next = (next + 1) & 3;
    }
    to.picture(o, whole(x0), whole(y0), whole(x1 - x0), whole(y1 - y0));
}

void File::run(const std::string& s, const Value& what, State& st, pages::Taker& to, int depth) const {
    if (depth > 8) return;
    Lexer l(s.data(), s.data() + s.size());
    std::vector<Value> v;
    Matrix text, line;
    std::vector<std::vector<Point>> path;
    float px = 0, py = 0; bool clip = false;
    // What it can use, which is only looked at if it does: a page may be made of a thousand little ones of these.
    static const char* const USED[] = {"Font", "XObject", "ColorSpace", "ExtGState"};
    std::unique_ptr<Value> used[4];
    auto from_ = [&](int i) -> const Value& { if (!used[i]) used[i].reset(new Value(get(what, USED[i]))); return *used[i]; };
    auto n = [&](size_t i) { return i < v.size() ? float(v[i].n) : 0.0f; };
    auto box = [&](int x0, int y0, int x1, int y1, int32_t c) {
        const Gone& g = st.look.clip;
        x0 = std::max({x0, g.x0, -100}); y0 = std::max({y0, g.y0, -100}); x1 = std::min({x1, g.x1, st.wide + 100}); y1 = std::min({y1, g.y1, st.tall + 100});
        if (x1 <= x0 || y1 <= y0 || ++st.boxes > 30000) return;
        to.box(x0, y0, x1 - x0, y1 - y0, c);
    };
    auto upright = [](const std::vector<Point>& p) { if (p.size() < 4 || p.size() > 5) return false; for (size_t i = 1; i < p.size(); i++) if (std::abs(p[i].x - p[i - 1].x) > 1 && std::abs(p[i].y - p[i - 1].y) > 1) return false; return p.size() == 4 || (std::abs(p[4].x - p[0].x) < 1 && std::abs(p[4].y - p[0].y) < 1); };
    auto around = [](const std::vector<Point>& p) { Gone g{2000000, 2000000, -2000000, -2000000}; for (auto& q : p) { g.x0 = std::min(g.x0, q.x); g.x1 = std::max(g.x1, q.x); g.y0 = std::min(g.y0, q.y); g.y1 = std::max(g.y1, q.y); } return g; };
    auto fill = [&](bool odd) {
        if (onlyWords) return;
        const int32_t c = st.look.fill.colour;
        bool all = true; for (auto& p : path) all = all && (p.size() < 3 || upright(p));
        if (all && (path.size() < 2 || !odd)) { for (auto& p : path) if (p.size() > 2) { const Gone g = around(p); box(g.x0, g.y0, g.x1, g.y1, c); } return; }
        // Anything else is made of thin boxes across it.
        Gone g{2000000, 2000000, -2000000, -2000000}; for (auto& p : path) { const Gone q = around(p); g.x0 = std::min(g.x0, q.x0); g.x1 = std::max(g.x1, q.x1); g.y0 = std::min(g.y0, q.y0); g.y1 = std::max(g.y1, q.y1); }
        g.y0 = std::max(g.y0, st.look.clip.y0); g.y1 = std::min(g.y1, st.look.clip.y1);
        const int step = std::max(16, (g.y1 - g.y0) / 400);          // which is about a dot
        std::vector<std::pair<int, int>> xs;
        for (int y = std::max(0, g.y0) + std::min(step, g.y1 - g.y0) / 2; y < std::min(st.tall, g.y1) && st.boxes < 30000; y += step) {
            xs.clear();
            for (auto& p : path) for (size_t i = 0, n_ = p.size(); i < n_; i++) {
                const Point &a = p[i], &b = p[i + 1 < n_ ? i + 1 : 0];
                if ((a.y <= y) == (b.y <= y)) continue;
                const int u = y - a.y, dx = b.x - a.x, dy = b.y - a.y;
                xs.push_back({a.x + (std::abs(u) < 32768 && std::abs(dx) < 32768 ? u * dx / dy : int(int64_t(u) * dx / dy)), a.y < b.y ? 1 : -1});
            }
            std::sort(xs.begin(), xs.end());
            int w_ = 0;
            for (size_t i = 0; i + 1 < xs.size(); i++) { w_ += odd ? 1 : xs[i].second; if (odd ? w_ & 1 : w_) box(xs[i].first, y - step / 2, std::max(xs[i].first + 1, xs[i + 1].first), y + step - step / 2, c); }
        }
    };
    auto stroke = [&] {
        if (onlyWords) return;
        const Matrix& m = st.look.m;
        const int t = std::max(8, whole(st.look.thick * std::sqrt(std::abs(m.a * m.d - m.b * m.c)))) / 2;
        const int32_t c = st.look.line.colour;
        for (auto& p : path) for (size_t i = 1; i < p.size() && st.boxes < 30000; i++) {
            const Point &a = p[i - 1], &b = p[i];
            const int dx = b.x - a.x, dy = b.y - a.y;
            if (std::abs(dx) < 4 || std::abs(dy) < 4) { box(std::min(a.x, b.x) - t, std::min(a.y, b.y) - t, std::max(a.x, b.x) + t, std::max(a.y, b.y) + t, c); continue; }
            const int k = std::clamp(std::max(std::abs(dx), std::abs(dy)) / 16, 1, 600);
            for (int j = 0; j < k; j++) { const int x = a.x + dx * j / k, y = a.y + dy * j / k, u = a.x + dx * (j + 1) / k, q = a.y + dy * (j + 1) / k; box(std::min(x, u) - t, std::min(y, q) - t, std::max(x, u) + t, std::max(y, q) + t, c); }
        }
    };
    auto done = [&] {
        if (clip) { Gone g{2000000, 2000000, -2000000, -2000000}; for (auto& p : path) { const Gone q = around(p); g.x0 = std::min(g.x0, q.x0); g.x1 = std::max(g.x1, q.x1); g.y0 = std::min(g.y0, q.y0); g.y1 = std::max(g.y1, q.y1); } Gone& c = st.look.clip; c.x0 = std::max(c.x0, g.x0); c.y0 = std::max(c.y0, g.y0); c.x1 = std::min(c.x1, g.x1); c.y1 = std::min(c.y1, g.y1); clip = false; }
        path.clear();
    };
    auto start = [&](float x, float y) { path.push_back({{whole(st.look.m.x(x, y)), whole(st.look.m.y(x, y))}}); px = x; py = y; };
    auto on = [&](float x, float y) { if (path.empty()) start(x, y); else if (path.back().size() < 5000) path.back().push_back({whole(st.look.m.x(x, y)), whole(st.look.m.y(x, y))}); px = x; py = y; };
    auto curve = [&](float a, float b, float c, float d, float x, float y) {
        // Worked out on the paper, in whole numbers, in as many bits as its size calls for.
        if (onlyWords) { on(x, y); return; }
        if (path.empty()) start(px, py);
        auto& p = path.back();
        const Matrix& m = st.look.m;
        const Point p0 = p.back(), p1{whole(m.x(a, b)), whole(m.y(a, b))}, p2{whole(m.x(c, d)), whole(m.y(c, d))}, p3{whole(m.x(x, y)), whole(m.y(x, y))};
        const int far = std::abs(p1.x - p0.x) + std::abs(p1.y - p0.y) + std::abs(p2.x - p1.x) + std::abs(p2.y - p1.y) + std::abs(p3.x - p2.x) + std::abs(p3.y - p2.y), k = far < 60 ? 1 : far < 250 ? 2 : far < 1200 ? 4 : 8, all = k * k * k;
        for (int i = 1; i < k && p.size() < 5000; i++) { const int u = k - i, f = 3 * u * u * i, g = 3 * u * i * i, h = i * i * i; auto at = [&](int q0, int q1, int q2, int q3) { return q0 + (f * (q1 - q0) + g * (q2 - q0) + h * (q3 - q0)) / all; }; p.push_back({at(p0.x, p1.x, p2.x, p3.x), at(p0.y, p1.y, p2.y, p3.y)}); }
        p.push_back(p3); px = x; py = y;
    };

    // Words, one at a time, each where it really is.
    std::string word; float from = 0, fromY = 0, till = 0;
    auto flush = [&] {
        if (word.empty()) return;
        const Matrix m = Matrix{st.look.size * st.look.across, 0, 0, st.look.size, 0, st.look.up}.then(text).then(st.look.m);
        const float size = std::hypot(m.c, m.d);
        if (st.look.how != 3 && st.look.how != 7 && std::abs(m.b) < std::abs(m.a) * 0.2f && size > 5 && from < st.look.clip.x1 && till > st.look.clip.x0 && fromY > st.look.clip.y0 && fromY - size < st.look.clip.y1)
            to.words({whole(from), whole(fromY), std::min(100000, whole(size + 0.5f)), whole(till - from), 0, st.look.font->face, st.look.font->style, st.look.how == 1 ? st.look.line.colour : st.look.fill.colour, word});
        word.clear();
    };
    auto move = [&](float t) { text = Matrix{1, 0, 0, 1, t, 0}.then(text); };
    auto say = [&](const std::string& t) {
        if (!st.look.font) return;
        const Font& f = *st.look.font;
        for (size_t i = 0; i + (f.two ? 1 : 0) < t.size(); i += f.two ? 2 : 1) {
            const int c = f.two ? uint8_t(t[i]) << 8 | uint8_t(t[i + 1]) : uint8_t(t[i]);
            const Matrix m = Matrix{1, 0, 0, 1, 0, st.look.up}.then(text).then(st.look.m);
            std::string o; f.say(c, o);
            const bool gap = o == " " || o.empty();
            if (gap) flush(); else if (word.empty()) { from = m.x(0, 0); fromY = m.y(0, 0); }
            if (!gap) word += o;
            move((float(f.width(c)) * f.scale * st.look.size + st.look.apart + (c == 32 && !f.two ? st.look.spaces : 0)) * st.look.across);
            if (!gap) { const Matrix e = text.then(st.look.m); till = e.x(0, 0); }
        }
    };
    auto newLine = [&](float x, float y) { flush(); line = Matrix{1, 0, 0, 1, x, y}.then(line); text = line; };
    auto kindOf = [&](const std::string& name, Paint& p) {
        Value c = get(from_(2), name.c_str());
        const std::string k = c.kind == Value::LIST && !c.list.empty() ? follow(c.list[0]).s : c.kind == Value::NAME ? c.s : name;
        p.ink = k == "Separation" || k == "DeviceN"; p.colour = p.ink ? 0 : 0;
    };

    int since = 0;
    while (!l.cut) {
        Value t = l.next(false);
        if (t.kind == Value::NONE) break;
        if (t.kind != Value::WORD) { if (v.size() < 600) v.push_back(std::move(t)); continue; }
        if (!(++since & 511) && pages::breathe) pages::breathe();
        const std::string& o = t.s;
        uint32_t code = 0; for (char c : o) code = code << 8 | uint8_t(c);
        auto is = [&](std::string_view w_) __attribute__((always_inline)) { uint32_t c_ = 0; for (char c : w_) c_ = c_ << 8 | uint8_t(c); return code == c_; };
        if (is("true") || o == "false" || is("null")) { v.push_back(t); continue; }
        switch (o[0]) {
            case 'q': if (is("q") && st.kept.size() < 200) st.kept.push_back(st.look); break;
            case 'Q': if (is("Q") && !st.kept.empty()) { flush(); st.look = st.kept.back(); st.kept.pop_back(); } break;
            case 'c':
                if (is("cm")) st.look.m = Matrix{n(0), n(1), n(2), n(3), n(4), n(5)}.then(st.look.m);
                else if (is("c")) curve(n(0), n(1), n(2), n(3), n(4), n(5));
                else if (is("cs") && !v.empty()) { flush(); kindOf(v[0].s, st.look.fill); }
                break;
            case 'C': if (is("CS") && !v.empty()) kindOf(v[0].s, st.look.line); break;
            case 'v': if (is("v")) curve(px, py, n(0), n(1), n(2), n(3)); break;
            case 'y': if (is("y")) curve(n(0), n(1), n(2), n(3), n(2), n(3)); break;
            case 'm': if (is("m")) start(n(0), n(1)); break;
            case 'l': if (is("l")) on(n(0), n(1)); break;
            case 'h': if (is("h") && !path.empty()) path.back().push_back(Point(path.back()[0])); break;
            case 'r':
                if (is("re")) { const float x = n(0), y = n(1), a = n(2), b = n(3); start(x, y); on(x + a, y); on(x + a, y + b); on(x, y + b); on(x, y); }
                else if (is("rg")) { flush(); st.look.fill = {colour(v, false), 3, false}; }
                break;
            case 'R': if (is("RG")) st.look.line = {colour(v, false), 3, false}; break;
            case 'g': if (is("g")) { flush(); st.look.fill = {colour(v, false), 1, false}; } else if (is("gs") && !v.empty()) { const Value g = get(from_(3), v[0].s.c_str()), f = get(g, "Font"); if (f.list.size() == 2) { flush(); st.look.font = font(f.list[0]); st.look.size = follow(f.list[1]).n; } if (get(g, "LW").kind == Value::NUMBER) st.look.thick = get(g, "LW").n; } break;
            case 'G': if (is("G")) st.look.line = {colour(v, false), 1, false}; break;
            case 'k': if (is("k")) { flush(); st.look.fill = {colour(v, false), 4, false}; } break;
            case 'K': if (is("K")) st.look.line = {colour(v, false), 4, false}; break;
            case 's': if (is("sc") || is("scn")) { flush(); st.look.fill.colour = colour(v, st.look.fill.ink); } else if (is("s")) { if (!path.empty()) path.back().push_back(Point(path.back()[0])); stroke(); done(); } break;
            case 'S': if (is("SC") || is("SCN")) st.look.line.colour = colour(v, st.look.line.ink); else if (is("S")) { stroke(); done(); } break;
            case 'w': if (is("w")) st.look.thick = n(0); break;
            case 'W': clip = true; break;
            case 'n': if (is("n")) done(); break;
            case 'f': case 'F': fill(is("f*")); done(); break;
            case 'b': case 'B':
                if (is("BT")) { text = line = Matrix(); break; }
                if (is("BI")) {                      // a small picture, in the middle of everything: it's passed over
                    while (!l.cut) { const Value q = l.next(false); if (q.kind == Value::WORD && q.s == "ID") break; }
                    while (l.p + 2 < l.e && !(space(l.p[0]) && l.p[1] == 'E' && l.p[2] == 'I' && (l.p + 3 >= l.e || space(l.p[3])))) l.p++;
                    l.p = std::min(l.p + 3, l.e);
                    break;
                }
                if (o.size() > 2 || (o.size() == 2 && o[1] != '*')) break;          // BDC and so on
                if (o[0] == 'b' && !path.empty()) path.back().push_back(Point(path.back()[0]));
                fill(o.size() == 2); stroke(); done();
                break;
            case 'E': if (is("ET")) flush(); break;
            case 'T':
                if (is("Tf") && !v.empty()) { flush(); st.look.font = font(from_(0)[v[0].s.c_str()]); st.look.size = n(1); }
                else if (is("Td")) newLine(n(0), n(1));
                else if (is("TD")) { st.look.down = -n(1); newLine(n(0), n(1)); }
                else if (is("Tm")) { flush(); line = text = Matrix{n(0), n(1), n(2), n(3), n(4), n(5)}; }
                else if (is("T*")) newLine(0, -st.look.down);
                else if (is("Tc")) st.look.apart = n(0);
                else if (is("Tw")) st.look.spaces = n(0);
                else if (is("Tz")) st.look.across = n(0) / 100;
                else if (is("TL")) st.look.down = n(0);
                else if (is("Ts")) { flush(); st.look.up = n(0); }
                else if (is("Tr")) { flush(); st.look.how = int(n(0)); }
                else if (is("Tj") && !v.empty()) say(v[0].s);
                else if (is("TJ") && !v.empty()) for (auto& x : v[0].list) { if (x.kind == Value::STRING) say(x.s); else if (x.kind == Value::NUMBER) { if (std::abs(x.n) > 160) flush(); move(float(x.n) * -0.001f * st.look.size * st.look.across); } }
                break;
            case '\'': newLine(0, -st.look.down); if (!v.empty()) say(v[0].s); break;
            case '"': st.look.spaces = n(0); st.look.apart = n(1); newLine(0, -st.look.down); if (v.size() > 2) say(v[2].s); break;
            case 'D':
                if (is("Do") && !v.empty()) {
                    flush();
                    const Value x = get(from_(1), v[0].s.c_str());
                    const std::string kind = get(x, "Subtype").s;
                    if (kind == "Image") picture(x, st, to);
                    else if (kind == "Form") {
                        std::string in_;
                        const Value m = get(x, "Matrix"), own = get(x, "Resources");
                        if (data(x, in_)) {
                            const size_t had = st.kept.size(); st.kept.push_back(st.look);
                            auto f = [&](size_t i) { return float(follow(m.list[i]).n); };
                            if (m.list.size() == 6) st.look.m = Matrix{f(0), f(1), f(2), f(3), f(4), f(5)}.then(st.look.m);
                            run(in_, own.kind == Value::DICT ? own : what, st, to, depth + 1);
                            st.look = st.kept[had]; st.kept.resize(had);
                        }
                    }
                }
                break;
        }
        v.clear();
    }
    flush();
}

// ------------------------------------------------------------ words, to be set out afresh

namespace {
struct Gather : pages::Taker {
    struct Bit { int x, y, size, till; uint8_t style, face; std::string text; };
    struct Line { int x, y, size, till; bool bold, fixed; std::string text; bool row = false; };     // row: it's of a table
    std::vector<Line> lines;
    void words(const Words& w) override {
        const std::string t(w.text);
        if (!lines.empty()) {
            Line& l = lines.back();
            const int s = std::max(l.size, w.size), gap = w.x - l.till;
            if (std::abs(w.y - l.y) < s * 2 / 5 && gap > -s && gap < s * 12) {
                if (gap > s * 3 / 25) { const bool far = gap > s * 2; if (far && l.text != "\u2022") l.row = true; l.text += far && !l.fixed && l.text != "\u2022" ? "  \u2022  " : gap > s * 3 ? "    " : " "; }
                l.text += t; l.till = w.x + w.wide; l.size = s; l.bold = l.bold && w.style & 1;
                return;
            }
        }
        lines.push_back({w.x, w.y, w.size, w.x + w.wide, bool(w.style & 1), w.face == 3, t});
    }
    void box(int, int, int, int, int32_t) override {}
    void picture(const std::shared_ptr<const Document::Object>&, int, int y, int w, int h) override { if (w > 2000 && h > 1000) lines.push_back({0, y, 0, 0, false, false, ""}); }
};
}
std::string File::words(int i) const {
    Gather g;
    onlyWords = true;
    page(i, g);
    if (g.lines.empty()) { sideways = true; page(i, g); sideways = false; }
    onlyWords = false;                               // it may be that it's turned on its side
    // The size that most of it's in.
    std::map<int, size_t> sizes;
    for (auto& l : g.lines) sizes[(l.size + 5) / 10] += l.text.size();
    int usual = 0; size_t most = 0;
    for (auto& s : sizes) if (s.second > most) { most = s.second; usual = s.first * 10; }
    std::string o;
    const Gather::Line* was = nullptr;
    char kind = 0; int right = 0;
    for (auto& l : g.lines) right = std::max(right, l.till);
    for (auto& l : g.lines) {
        if (!l.size) { o += "\n\x01p[A picture]"; was = nullptr; kind = 0; continue; }
        const bool dot = !l.text.compare(0, 3, "\u2022");
        const char k = l.size > usual * 3 / 2 && l.text.size() < 200 ? '1' : l.size > usual * 23 / 20 && l.text.size() < 200 ? '2' : l.fixed ? 'c' : l.bold && l.text.size() < 90 ? '3' : dot ? 'A' : 'p';
        bool on = false;                             // it's more of what's before
        if (was && (k == kind || (kind == 'A' && k == 'p' && l.x > was->x)) && k != 'c' && !dot && !l.row && !was->row) {
            const int down = l.y - was->y;
            const char end = was->text.empty() ? ' ' : was->text.back();
            const bool short_ = was->till < right - usual * 12 && strchr(".:!?", end);
            on = down < was->size * 8 / 5 && down > -was->size * 100 && !(down < 0 && strchr(".!?", end)) && !short_ && !(l.x > was->x + l.size && kind == 'p' && down > 0 && strchr(".:!?\"", end));
        }
        std::string t; for (char c : l.text) if (uint8_t(c) >= 32) t += c;
        if (on) {
            if (o.size() > 1 && o.back() == '-' && t.size() && t[0] >= 'a' && t[0] <= 'z' && o[o.size() - 2] != ' ') o.pop_back(); else o += ' ';
            o += t;
        } else { o += o.empty() ? "\x01" : "\n\x01"; o += k; o += dot ? "\u2022" + t.substr(3) : t; kind = k; }
        was = &l;
    }
    return o;
}
std::string File::plain(int i) const { std::string o; const std::string s = words(i); for (size_t k = 0; k < s.size(); k++) if (s[k] == 1) k++; else o += s[k]; return o; }
}
