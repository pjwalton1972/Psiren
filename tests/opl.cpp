// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Runs an OPL program (its text, or an .OPO) with a folder for a card: opl CARD PROGRAM [what's done to it...]. What it prints is printed.
//   key N or 'x', tap X Y, drag X Y X Y, ms N (that much time goes by), dialog N [set I VALUE]... end, menu N, shot FILE.ppm
#include "../system/opl/compiler.h"
#include "../system/opl/machine.h"
#include "../system/hardware.h"
#include "../system/outlines.h"
#include <cstring>
#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace hw {
static uint8_t dots[LINE * HEIGHT + 64]; uint8_t* screen = dots; uint8_t serialRing[1];
void rest() {} bool tick() { return true; } uint32_t clock() { return 851508600; } void setClock(uint32_t) {} void keys(uint8_t c[8]) { memset(c, 0, 8); } bool off(uint32_t) { return false; } void beep(uint32_t) {} uint32_t ticks() { return 0; }
bool charging() { return true; } bool penDown() { return false; } bool pen(int&, int&) { return false; }
}
namespace fs = std::filesystem;
static std::string all(const fs::path& n) { std::ifstream f(n, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static fs::path card;
static fs::path real(const std::string& p) {          // whatever its letters are
    fs::path at = card; size_t i = 0;
    while (i < p.size()) { size_t e = p.find('/', i); if (e == p.npos) e = p.size(); const std::string n = p.substr(i, e - i); fs::path next = at / n; if (!fs::exists(next) && fs::is_directory(at)) for (auto& x : fs::directory_iterator(at)) if (!strcasecmp(x.path().filename().c_str(), n.c_str())) next = x.path(); at = next; i = e + 1; }
    return at;
}
struct Try : opl::Host {
    std::deque<std::string> todo; uint32_t now_ = 1000; int waits = 0;
    uint8_t* screen() override { return hw::dots; }
    const Font& font(int f, int s, int z) override { return letters::font(f, s, z); }
    std::string next() { if (todo.empty()) return ""; std::string s = todo.front(); todo.pop_front(); return s; }
    void shot(const std::string& n) { std::ofstream f(n, std::ios::binary); f << "P5 640 240 255\n"; for (int i = 0; i < 640 * 240; i++) f << char(255 - (hw::dots[i / 4] >> (i & 3) * 2 & 3) * 85); }
    std::deque<opl::Input> more;
    bool wait(opl::Input& in, int ms) override {
        using I = opl::Input; if (!ms) return false;          // (looking isn't what makes the next thing happen)
        if (!more.empty()) { in = more.front(); more.pop_front(); return true; }
        const std::string w = todo.empty() ? "" : todo.front();
        if (w == "key") { next(); const std::string k = next(); in.kind = I::KEY; in.key = k[0] == '\'' ? uint8_t(k[1]) : atoi(k.c_str()); return true; }
        if (w == "tap") { next(); in.kind = I::DOWN; in.x = stoi(next()); in.y = stoi(next()); I u = in; u.kind = I::UP; more.push_back(u); return true; }
        if (w == "drag") { next(); in.kind = I::DOWN; in.x = stoi(next()); in.y = stoi(next()); I u = in; u.kind = I::MOVE; u.x = stoi(next()); u.y = stoi(next()); more.push_back(u); u.kind = I::UP; more.push_back(u); return true; }
        if (w == "ms") { next(); int left = stoi(next()); const int go = ms < 0 ? left : std::min(left, ms); now_ += uint32_t(go); if (left > go) { todo.push_front(std::to_string(left - go)); todo.push_front("ms"); } return false; }
        if (w == "shot") { next(); shot(next()); return wait(in, ms); }
        if (ms > 0 && ++waits < 2000) { now_ += uint32_t(ms); return false; }
        in.kind = I::STOP; return true;
    }
    uint32_t ms() override { return now_; }
    opl::Time now() override { return {2026, 12, 29, 10, 10, 0, 1}; }
    void beep(int h, int ms) override { printf("[beep %d %d]\n", h, ms); }
    bool read(const std::string& p, std::string& d) override { const auto f = real(p); if (!fs::is_regular_file(f)) return false; d = all(f); return true; }
    bool write(const std::string& p, const std::string& d) override { std::ofstream f(real(p), std::ios::binary); f << d; return bool(f); }
    bool remove(const std::string& p) override { std::error_code e; return fs::remove(real(p), e); }
    bool rename(const std::string& a, const std::string& b) override { std::error_code e; fs::rename(real(a), real(b), e); return !e; }
    bool folder(const std::string& p, bool make) override { std::error_code e; return make ? fs::create_directory(real(p), e) || fs::is_directory(real(p)) : fs::remove(real(p), e); }
    bool list(const std::string& p, std::vector<opl::Found>& l) override { const auto f = real(p); if (!fs::is_directory(f)) return false; for (auto& x : fs::directory_iterator(f)) l.push_back({x.path().filename(), x.is_regular_file() ? uint32_t(x.file_size()) : 0, x.is_directory()}); std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.name < b.name; }); return true; }
    int dialog(opl::Dialog& d) override {
        printf("[dialog %s", d.title.c_str()); for (auto& i : d.items) { printf(" | %s: %s", i.prompt.c_str(), i.kind == opl::Dialog::TEXT || i.kind == opl::Dialog::EDIT || i.kind == opl::Dialog::FILE || i.kind == opl::Dialog::MANY ? i.text.c_str() : std::to_string(i.n).c_str()); for (auto& n : i.names) printf(" <%s>", n.c_str()); } for (auto& b : d.buttons) printf(" (%s %d)", b.first.c_str(), b.second); printf("]\n");
        if (todo.empty() || todo.front() != "dialog") return 0;
        next(); const int k = stoi(next()); std::string w; while ((w = next()) == "set") { auto& i = d.items[size_t(stoi(next()))]; const std::string v = next(); i.text = v; i.n = atof(v.c_str()); } return k;
    }
    int menu(const std::vector<opl::MenuItem>& c, int& on) override { printf("[menu"); for (auto& k : c) { printf(" | %s:", k.text.c_str()); for (auto& i : k.more) printf(" %s=%d%s", i.text.c_str(), i.key, i.more.empty() ? "" : ">"); } printf("]\n"); if (todo.empty() || todo.front() != "menu") return 0; next(); on = 257; return stoi(next()); }
    int popup(int, int, int, const std::vector<opl::MenuItem>& c) override { return menu({{"", 0, c}}, *new int); }
    void said(const char* p, size_t n) override { fwrite(p, 1, n, stdout); }
    static bool inc(void*, const std::string& n, std::string& t) { std::string l; for (char c : n) l += char(tolower(c)); return opl::included(l, t) || !(t = all(real("OPL/" + n))).empty(); }
    static bool make(const std::string& s, std::string& d) { opl::About a; opl::Mistake m; if (opl::compile("X.opl", s, d, a, m, inc)) return true; printf("[%s line %d column %d: %s]\n", m.file.c_str(), m.line, m.column, m.why.c_str()); return false; }
};
int main(int n, char** v) {
    if (n < 3) return 1;
    card = v[1]; const std::string f = v[2]; std::string d = all(f); if (!opl::Machine::check(d) && !Try::make(all(f), d)) return 1;
    Try h; for (int i = 3; i < n; i++) h.todo.push_back(v[i]);
    auto m = std::make_unique<opl::Machine>(h, 1 << 20);
    const auto r = m->run("D:\\OPL\\" + fs::path(f).filename().string(), d);
    if (r.stopped) printf("[stopped]\n"); else if (r.error) printf("[%d %s in %s]\n", r.error, r.why.c_str(), r.procedure.c_str());
    while (!h.todo.empty()) { const auto w = h.next(); if (w == "shot") h.shot(h.next()); }
    return r.error != 0;
}
