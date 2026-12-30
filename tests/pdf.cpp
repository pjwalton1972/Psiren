// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// PDFs: the same words from every kind of the same one, locked or not; Words' own; and nothing goes wrong with ones that are damaged.
#include "../system/hardware.h"
#include "../system/pdfread.h"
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
struct In : pdf::Input {
    std::string s;
    explicit In(std::string t) : s(std::move(t)) {}
    uint32_t size() const override { return uint32_t(s.size()); }
    bool read(uint32_t a, uint32_t n, char* o) const override { if (a > s.size() || n > s.size() - a) return false; memcpy(o, s.data() + a, n); return true; }
};
struct Count : pages::Taker {
    std::string all; int boxes = 0, pictures = 0;
    void words(const Words& w) override { all += w.text; all += ' '; }
    void box(int, int, int, int, int32_t) override { boxes++; }
    void picture(const std::shared_ptr<const Document::Object>&, int, int, int, int) override { pictures++; }
};
static int wrong = 0;
static void check(bool good, const char* what) { if (!good) { printf("WRONG: %s\n", what); wrong++; } }
static std::string read(const std::string& n) { std::ifstream f(n, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static std::string words(const std::string& d, const char* password = nullptr, int* boxes = nullptr) {
    pdf::File f; std::string why, o;
    if (!f.open(std::make_unique<In>(d), why)) return "";
    if (f.locked()) { if (!password || f.unlock("wrong") || !f.unlock(password)) return "locked"; }
    Count c;
    for (int i = 0; i < f.count() && i < 50; i++) { f.page(i, c); o += f.words(i); }
    if (boxes) *boxes = c.boxes;
    return o;
}
int main(int, char** v) {
    const std::string at = std::string(v[1]) + "/", report = read(at + "report.pdf"), all = words(report);
    check(all.find("\x01" "1A heading\n\x01" "2Second part\n\x01pThe quick brown fox jumps over the lazy dog, and \u00A35 is what it costs; \u201Cquoted\u201D \u2014 and more. The") == 0, "the report's words");
    check(all.find("\x01pCake \u00A33.75") != all.npos, "a table's row");
    for (const char* k : {"packed", "rc4", "old", "aes", "new"}) check(words(read(at + k + ".pdf")) == all, k);
    check(words(read(at + "fish.pdf")) == "locked", "one with a password"); check(words(read(at + "fish.pdf"), "fish") == all, "and with it given");
    { std::string s = report; s.replace(s.rfind("startxref"), 9, "nothing!!"); check(words(s) == all, "one that's lost its list"); }
    { pdf::File f; std::string why; Count c; check(f.open(std::make_unique<In>(read(at + "pictures.pdf")), why), "pictures"); f.page(0, c); check(c.pictures == 2 && c.boxes > 50 && c.all == "Two pictures and a circle ", "what's in that"); }
    // Words' own.
    std::string made;
    {
        Document w;
        w.paras.assign(1, {});
        w.paras[0].text = "Na\u00EFve caf\u00E9: \u00A35 for \u201Ctwo\u201D \u2014 says Psiren.";
        w.paras[0].marks.assign(w.paras[0].text.size(), 0);
        made = pages::pdf(w, "A title", "29 December");
        pdf::File f; std::string why;
        check(f.open(std::make_unique<In>(made), why), "Words' own"); check(f.title() == "A title" && f.words(0) == "\x01p" + w.paras[0].text, "what it says");
    }
    // Damaged ones: whatever they say, it has to come to an end.
    uint32_t seed = 7;
    auto rnd = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
    const std::string kinds[] = {report, read(at + "packed.pdf"), read(at + "pictures.pdf"), read(at + "aes.pdf"), made};
    for (int i = 0; i < 1500; i++) {
        std::string s = kinds[i % 5];
        for (uint32_t n = 1 + rnd() % 12; n; n--) { const size_t p = rnd() % s.size(); if (rnd() % 3) s[p] = char(rnd()); else if (rnd() % 2) s.erase(p, rnd() % 40); else s.insert(p, std::to_string(rnd())); }
        words(s);
    }
    printf("%d wrong\n", wrong);
    return wrong != 0;
}
