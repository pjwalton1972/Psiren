// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Files that EPOC's own Word and Sheet saved, on a 5mx in the emulator. Every sum has the answer that Sheet itself got, so what's
// worked out here has to be the same. And damaged ones, which mustn't do any harm.
// (tests/psion/word and the first few cells of the others began as the examples that come with psiconv, which is GPL.)
#include "../system/book.h"
#include "../system/document.h"
#include "../system/hardware.h"
#include "../system/picture.h"
#include "../system/psionfile.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
namespace hw {
static uint8_t dots[LINE * HEIGHT + 64];
uint8_t* screen = dots;
void rest() {}
bool tick() { return true; }
uint32_t clock() { return 0; }
void setClock(uint32_t) {}
void keys(uint8_t c[8]) { memset(c, 0, 8); }
bool off(uint32_t) { return false; }
void beep(uint32_t) {}
uint32_t ticks() { return 0; }
bool charging() { return true; }
bool penDown() { return false; }
bool pen(int&, int&) { return false; }
}
static int wrong = 0;
static void check(bool good, const std::string& what) { if (!good) { printf("WRONG: %s\n", what.c_str()); wrong++; } }
static std::string load(const std::string& n) { std::ifstream f(n, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static std::string cell(const Book& b, int r, int c) { const auto* x = b.tables[0].at(r, c); return x ? b.show(*x) : ""; }

int main(int, char** v) {
    const std::string at = std::string(v[1]) + "/", files[] = {load(at + "word"), load(at + "sums1"), load(at + "sums2"), load(at + "graph")};
    { Book b; check(!psion::read(load(at + "still"), b) && b.tables[0].stillRows == 4 && b.tables[0].stillColumns == 1 && b.tables[0].widths[2] == 105, "rows and columns that stay in sight, and how wide they are"); }
    {
        Document d;
        check(psion::kindOf(files[0]) == psion::WORD && !psion::read(files[0], d), "a Word file");
        const auto& p = d.paras;
        check(p.size() == 28 && p[1].kind == Document::HEAD1 && p[1].text == "This is a Heading 1", "its heading");
        check(p.size() > 23 && d.shapeOf(p[9]).align == Document::CENTRE && d.shapeOf(p[10]).align == Document::RIGHT && d.shapeOf(p[12]).left == 3402, "how paragraphs lie");
        int bullets = 0, pictures = 0, tables = 0, pages = 0;
        for (auto& q : p) { bullets += q.list == Document::BULLET; pages += q.page; if (q.object) (q.object->isTable() ? tables : pictures)++; }
        check(bullets == 3 && pictures == 1 && tables == 1 && pages == 2, "bullets, a picture, a table and new pages");
        for (auto& q : p) if (q.object && q.object->isTable()) check(q.object->table.rows.size() == 1 && q.object->table.rows[0][0].paras[0].text == "Tea" && q.object->table.rows[0][1].paras[0].text == "2.5", "what's in the table");
            else if (q.object) { int w = 0, h = 0; check(picture::size(q.object->picture.data, w, h) && w > 20 && h > 10, "the picture"); }
        check(d.header.size() == 2 && d.header[0].text == "This is the header, centered." && !d.footer.empty() && d.footer[0].text == "1:21am \xEE\x80\x82", "the words at the top, and the date at the bottom");
        check(p[3].text.find("is quite unreadable") != std::string::npos && (d.marksIn(p[3].kind, p[3].marks[p[3].text.find("his")]) & Document::STRUCK), "marks");
        Document again; check(!again.read(d.write(Document::DOCX, 0x5B9E0000), Document::DOCX) && again.paras.size() == p.size(), "saved as Word's");
    }
    const struct { int file, r; const char *sum, *is; } SUMS[] = {
        {1, 5, "=PMT(1000,0.01,12)", "-179,761.74"}, {1, 8, "=(2000/1000)^(1/10)-1", "0.07177346254"}, {1, 11, "=DATE(2000,1,1)", nullptr}, {1, 18, "=SUM($A$2:$C$2,A5,3)", "1243"}, {1, 20, "=AND(A2=1,B2=2)", "TRUE"},
        {1, 22, "=\"ab\"&\"cd\"&A2", "abcd1"}, {1, 25, "=IF(A2>0,\"yes\",\"no\")", "yes"}, {1, 27, "=-7-3*TRUNC(-7/3)", "-1"}, {1, 40, "=10-(3-2)", "9"}, {1, 41, "=(2^3)^2", "64"},
        {2, 8, "=N(A5)", "1234"}, {2, 28, "=A5+$A$2*A$5-$A5", "1234"}, {2, 30, "=IF(A2=2,1,IF(B2=2,\"two\",\"other\"))", "two"}, {2, 40, "=\"say \"\"hi\"\"\"", "say \"hi\""}};
    for (int f = 1; f < 4; f++) {
        Book b;
        check(psion::kindOf(files[f]) == psion::SHEET && !psion::read(files[f], b), "a Sheet file");
        for (auto& s : SUMS) if (s.file == f) { const auto* x = b.tables[0].at(s.r, 2); check(x && x->text == s.sum, std::string(s.sum) + ", which came as " + (x ? x->text : "nothing")); if (s.is && x && x->look.format == Book::PLAIN && s.is[0] != '-') check(b.show(*x) == s.is, std::string(s.sum) + " is " + b.show(*x)); }
        if (f == 1) { check(cell(b, 68, 2) == "01/03/2026" && cell(b, 69, 2) == "12:30" && cell(b, 1, 3) == "\u00A34.0000" && cell(b, 1, 4) == "500.00000%", "dates, times, money and percents"); }
        if (f == 3) {
            const auto& g = b.tables[0].graphs;
            check(g.size() == 1 && g[0].title == "Sales" && g[0].along == "Month" && g[0].up.empty() && g[0].kind == Book::Graph::UPRIGHT && g[0].series.size() == 1 && g[0].series[0].values == "Sheet1!$B$6:$B$8" && g[0].series[0].labels == "Sheet1!$A$6:$A$8", "the graph");
            check(b.names.size() == 1 && b.names[0].name == "Total" && cell(b, 8, 2) == "72" && b.tables[0].at(8, 1)->look.bold, "a name, and bold");
        }
        Book again; check(!again.read(b.write(Book::XLSX, 0x5B9E0000), Book::XLSX) && again.count() == b.count(), "saved as Excel's");
    }
#ifdef PSION_CHECK
    check(psion::differ <= 1, "sums that aren't what Sheet got");          // (one that's wrong both ways, but not for the same reason)
#endif
    uint32_t seed = 9;
    auto rnd = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
    for (int i = 0; i < 8000; i++) {
        std::string s = files[i & 3];
        for (uint32_t n = 1 + rnd() % 10; n; n--) { const size_t p = 16 + rnd() % (s.size() - 16); if (rnd() % 4) s[p] = char(rnd()); else if (rnd() % 2) s.resize(p + 1); else s.erase(p, 1 + rnd() % 9); if (s.size() < 40) break; }
        if (i & 3) { Book b; psion::read(s, b); } else { Document d; psion::read(s, d); }
    }
    printf("%d wrong\n", wrong);
    return wrong != 0;
}
