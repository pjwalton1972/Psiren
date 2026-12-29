// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// What Psiren Studio has of Psiren itself: its components, to draw a form just as the Psion will, and its Pascal compiler, which says
// what's wrong and makes a program. build.sh makes it, and studio.js is the rest.
#include "../system/hardware.h"
#include "../system/kit.h"
#include "../system/basic/examples.h"
#include "../system/basic/tokens.h"
#include "../system/pascal/examples.h"
#include "../system/pascal/kept.h"
#include <emscripten.h>
#include <map>

// There's no Psion here, only somewhere to draw.
namespace hw {
static uint8_t dots[LINE * HEIGHT + 64];
uint8_t* screen = dots;
void rest() {}
bool tick() { return true; }
uint32_t clock() { return 851508600; }               // ten past ten
void setClock(uint32_t) {}
void keys(uint8_t c[8]) { memset(c, 0, 8); }
bool off(uint32_t) { return false; }
void beep(uint32_t) {}
uint32_t ticks() { return 0; }
bool charging() { return true; }
bool penDown() { return false; }
bool pen(int&, int&) { return false; }
}

namespace {
std::string answer, form;
uint32_t picture[ui::W * ui::H];
std::map<std::string, std::string> files;            // by their names in small letters
pascal::Program program;
std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
std::string thin(const std::string& s) { std::string o; for (size_t i = 0; i < s.size();) { const uint32_t c = ui::next(s, i); o += c < 256 ? char(c) : c == 0x2018 || c == 0x2019 ? '\'' : c == 0x201C || c == 0x201D ? '"' : c == 0x2013 || c == 0x2014 ? '-' : '?'; } return o; }
bool find(void*, const std::string& name, std::string& text) { const auto i = files.find(low(name)); if (i == files.end()) return false; text = kept::narrowed(i->second, false); return true; }
}

extern "C" {
EMSCRIPTEN_KEEPALIVE uint8_t* room(size_t n) { return static_cast<uint8_t*>(malloc(n)); }
EMSCRIPTEN_KEEPALIVE void done(uint8_t* p) { free(p); }

// What the form looks like: 640 by 240 dots, in the screen's four shades. what: something that's wrong with it, or nothing.
EMSCRIPTEN_KEEPALIVE const char* look(const char* text) {
    answer.clear();
    kit::Kit k;
    k.still = true;
    const int f = k.load(text, answer);
    if (!f) return answer.c_str();
    memset(hw::dots, 0, sizeof hw::dots);
    k.show(f); k.draw();
    static const uint32_t SHADES[4] = {0xFF88AA99, 0xFF617B6E, 0xFF2E3A33, 0xFF141410};
    for (int i = 0; i < ui::W * ui::H; i++) picture[i] = SHADES[hw::dots[i >> 2] >> (i & 3) * 2 & 3];
    return "";
}
EMSCRIPTEN_KEEPALIVE const uint32_t* shown() { return picture; }
EMSCRIPTEN_KEEPALIVE int usual(int kind, bool height) { int w, h; kit::Kit::usual(kit::Kind(kind), w, h); return height ? h : w; }

EMSCRIPTEN_KEEPALIVE void empty() { files.clear(); }
EMSCRIPTEN_KEEPALIVE void file(const char* name, const char* text) { files[low(name)] = text; }
// Nothing if it's right, or the file, line, column and what's wrong.
EMSCRIPTEN_KEEPALIVE const char* make(const char* name) {
    pascal::Mistake m;
    program = {};
    std::string t;
    if (!find(nullptr, name, t)) return "\t0\t0\tThere's no program";
    if (pascal::compile(name, t, program, m, find, nullptr)) return "";
    answer = m.file + "\t" + std::to_string(m.line) + "\t" + std::to_string(m.column) + "\t" + m.why;
    return answer.c_str();
}
// What was made, as it goes on a card.
EMSCRIPTEN_KEEPALIVE const char* made() { form = kept::packed(program); return form.data(); }
EMSCRIPTEN_KEEPALIVE size_t madeSize() { return form.size(); }
// How it's kept on a card: a PC's letters, and lines that end as a PC's do. And back again.
EMSCRIPTEN_KEEPALIVE const char* narrow(const char* s) { form = kept::narrowed(s, true); return form.data(); }
EMSCRIPTEN_KEEPALIVE const char* widen(const char* s) { answer = kept::widened(s); return answer.c_str(); }
// BASIC's: a program as it's kept on a card, as plain text for one (in its own Latin 1), and back from either. And its words.
EMSCRIPTEN_KEEPALIVE const char* basicMade(const char* s) { form = basic::program(thin(s)); return form.data(); }
EMSCRIPTEN_KEEPALIVE const char* basicPlain(const char* s) { form = thin(s); return form.data(); }
EMSCRIPTEN_KEEPALIVE const char* basicText(const char* p, size_t n) {
    std::string s(p, n);
    if (basic::made(s)) s = basic::listing(s); else if (kept::good(s)) { answer = s; return answer.c_str(); }
    answer.clear();
    for (char c : s) if (c != '\r') answer += ui::utf8(uint8_t(c));
    return answer.c_str();
}
EMSCRIPTEN_KEEPALIVE const char* word(size_t i) { return i < sizeof basic::WORDS / sizeof *basic::WORDS ? basic::WORDS[i].name : ""; }
// The examples that come with Psiren: a name, and then what's in it. Nothing after the last.
EMSCRIPTEN_KEEPALIVE const char* example(size_t i, bool text) {
    constexpr size_t P = sizeof kept::EXAMPLES / sizeof *kept::EXAMPLES, B = sizeof basic::EXAMPLES / sizeof *basic::EXAMPLES;
    return i < P ? text ? kept::EXAMPLES[i].text : kept::EXAMPLES[i].name : i < P + B ? text ? basic::EXAMPLES[i - P].text : basic::EXAMPLES[i - P].name : "";
}
}
