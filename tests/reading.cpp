// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Books, cards and finding things: reading a book's file, damaged ones too, and lists as other programs write them.
#include "../system/cardfile.h"
#include "../system/ebook.h"
#include "../system/hardware.h"
#include "../system/searching.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

namespace hw {
static uint8_t dots[LINE * HEIGHT + 64];
uint8_t* screen = dots;
void rest() {}
bool tick() { return true; }
uint32_t clock() { return 1; }
uint32_t ticks() { return 0; }
void keys(uint8_t c[8]) { memset(c, 0, 8); }
bool off(uint32_t) { return false; }
void beep(uint32_t) {}
bool charging() { return true; }
bool penDown() { return false; }
bool pen(int&, int&) { return false; }
}
static void need(bool ok, const char* what) { if (!ok) { printf("wrong: %s\n", what); exit(1); } }
static std::string file(const std::string& n) { std::ifstream f(n, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }

struct Held : pdf::Input {
    std::string s;
    explicit Held(std::string t) : s(std::move(t)) {}
    uint32_t size() const override { return uint32_t(s.size()); }
    bool read(uint32_t at, uint32_t n, char* out) const override { if (at > s.size() || n > s.size() - at) return false; memcpy(out, s.data() + at, n); return true; }
};
static size_t through(const std::string& s, const char* name) {      // all of it, however damaged
    ebook::File b; std::string why; size_t n = 0;
    if (!b.open(std::make_unique<Held>(s), name, why)) { need(!why.empty(), "it doesn't say why"); return 0; }
    for (int i = 0; i < std::min(b.count(), 50); i++) { ebook::Chapter c; if (b.chapter(i, c)) n += c.body.size(); for (auto& l : c.links) { int k; std::string id; b.find(l, k, id); } for (auto& p : c.pictures) { std::string d; b.get(p.path, d, 100000); } }
    return n;
}

int main(int, char** argv) {
    const std::string in = std::string(argv[1]) + "/", book = file(in + "book.epub");
    {
        ebook::File b; std::string why;
        need(b.open(std::make_unique<Held>(book), "book.epub", why), "opening a book");
        need(b.title == "A Test Book" && b.by == "Pete Walton" && b.contents.size() >= 3, "what it's called, and its contents");
        std::string all; int links = 0, pictures = 0;
        for (int i = 0; i < b.count(); i++) {
            ebook::Chapter c; need(b.chapter(i, c), "a chapter");
            all += c.body;
            for (auto& l : c.links) { int k; std::string id; links += l.find("example.com") != l.npos || b.find(l, k, id); }
            for (auto& p : c.pictures) { std::string d; pictures += b.get(p.path, d, 100000) && d.substr(1, 3) == "PNG"; }
        }
        need(all.find("Na\u00EFve caf\u00E9") != all.npos && all.find("\x04" "bold words\x05") != all.npos && links >= 3 && pictures >= 1, "what's in it");
    }
    srand(1);
    for (int i = 0; i < 3000; i++) { std::string s = book; for (int k = rand() % 12 + 1; k--;) s[size_t(rand()) % s.size()] = char(rand()); if (!(i % 5)) s.resize(size_t(rand()) % s.size()); through(s, "book.epub"); }
    {
        std::string t;
        for (int i = 0; i < 4000; i++) t += "It was a long afternoon by the river, and nobody minded what\nhappened next. It was sunny, and there was a boat with a striped sail.\n\n";
        ebook::File b; std::string why;
        need(b.open(std::make_unique<Held>(t), "a.txt", why) && b.count() > 3, "plain text");
        size_t n = 0; for (int i = 0; i < b.count(); i++) { ebook::Chapter c; need(b.chapter(i, c), "a piece of it"); for (size_t a = 0; (a = c.body.find("minded what happened next.", a)) != c.body.npos; a++) n++; }
        need(n >= 3990, "its lines joined up again");
    }
    using namespace cardfile;
    Index c;
    need(c.parse(file(in + "Books.csv")) && c.columns.size() == 5 && c.cards.size() == 3 && c.cards[1][0] == "Tides, and others", "cards");
    c.columns[3].kind = DATE; c.columns[4].kind = NUMBER;
    c.sort(4, false); need(c.cards[0][4] == "98" && c.cards[2][4] == "635", "sorting numbers");
    c.cards.push_back({"\"Quoted\"", "over\ntwo lines", "", "", ""});
    c.sort(3, true); need(c.cards[0][3] == "3/4/2024" && c.cards[3][3].empty(), "sorting dates, with those that have none last");
    Index d; need(d.parse(c.format()) && d.cards == c.cards, "there and back");
    need(d.parse("a;b\n1;2\n;\n") && d.cards.size() == 2 && d.parse("One\nx\n\ny") && d.cards.size() == 2 && !d.parse(""), "others' lists");
    std::string tidy; int day;
    need(date("3/4/26", tidy, day) && tidy == "03/04/2026" && date("2024-02-29", tidy, day) && tidy == "29/02/2024" && !date("29/2/2023", tidy, day) && !date("1/13/2020", tidy, day) && !date("12", tidy, day), "dates");
    for (int i = 0; i < 20000; i++) { std::string s; for (int k = rand() % 40; k--;) s += ",\"\n;\tab\r"[rand() % 8]; Index x; if (x.parse(s)) { for (auto& r : x.cards) need(r.size() == x.columns.size(), "their lengths"); Index y; y.parse(x.format()); need(y.cards.size() == x.cards.size(), "how many come back"); } }

    Searching s("  Zoe HARBOUR ");
    s.in("The harbour, and"); need(!s.all(), "only some of it"); s.in("Zo\u00EB came"); need(s.all() && s.around == "The harbour, and", "finding words");
    s.fresh(); s.in(std::string(5000, 'x') + " zo\u00EB\nharbour"); need(s.all(), "a long line");
    Searching h("harbour wall");
    need(searchFile(h, "Report.docx", file(in + "Report.docx")) && h.all() && h.around == "The harbour wall needs mending.", "in a document");
    for (int i = 0; i < 3000; i++) { std::string t = file(in + "Report.docx"); for (int k = 5; k--;) t[size_t(rand()) % t.size()] = char(rand()); h.fresh(); searchFile(h, "a.docx", t); }
    h.fresh(); searchPage(h, "\x01" "1Title\n\x01p\x02" "000harbour\x03 \x04wall\x05"); need(h.all(), "in a page");
    puts("all as it should be");
}
