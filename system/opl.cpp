// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "opl.h"
#include "alarms.h"
#include "apps.h"
#include "games.h"
#include "code.h"
#include "fat.h"
#include "files.h"
#include "forms.h"
#include "hardware.h"
#include "kit.h"
#include "menus.h"
#include "outlines.h"
#include "opl/compiler.h"
#include "opl/examples.h"
#include "opl/machine.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace {
using namespace ui;
constexpr const char* FOLDER = "OPL";
constexpr int FOOT = 221, STOPPED = -999;
const FileUse USE = {"OPL", FOLDER, "New program", {{".opl", "OPL"}, {".opo", "Made"}, {".oph", "Part of one"}, {".oxh", "Part of one"}}, GO_OPL};

std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
void split(const std::string& path, std::string& folder, std::string& name) { const size_t c = path.rfind('/'); folder = c == path.npos ? "" : path.substr(0, c); name = c == path.npos ? path : path.substr(c + 1); }
bool isUtf(const std::string& s) { for (size_t i = 0; i < s.size();) { const uint8_t c = uint8_t(s[i]); const size_t n = c < 128 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : 0; if (!n || i + n > s.size()) return false; for (size_t k = 1; k < n; k++) if ((s[i + k] & 0xC0) != 0x80) return false; i += n; } return true; }
uint32_t u4(const std::string& s, size_t i) { return i + 4 <= s.size() ? uint32_t(uint8_t(s[i]) | uint8_t(s[i + 1]) << 8 | uint8_t(s[i + 2]) << 16) | uint32_t(uint8_t(s[i + 3])) << 24 : 0; }

// A program as it is on the card, in the letters that it's shown in here. The Psion's own Program editor kept one inside a file of its own sort.
std::string shown(std::string s) {
    if (u4(s, 0) == 0x10000037 && u4(s, 8) == 0x10000085) {
        std::string t; const size_t toc = u4(s, 16); const int n = toc < s.size() ? uint8_t(s[toc]) / 2 : 0;
        for (int i = 0; i < n; i++) if (u4(s, toc + 1 + size_t(i) * 8) == 0x10000085) {
            size_t p = u4(s, toc + 5 + size_t(i) * 8) + 4;
            for (int k = 0; k < 20 && p < s.size(); k++, p += 8) if (u4(s, p) == 0x10000064) {
                p += 4; const uint32_t v = u4(s, p); const size_t z = v & 1 ? v & 2 ? 4 : 2 : 1, len = z == 1 ? (v & 255) >> 1 : z == 2 ? (v & 0xFFFF) >> 2 : v >> 3;
                t = s.substr(std::min(p + z, s.size()), len); break;
            }
        }
        for (char& c : t) if (c == 6 || c == 7) c = '\n';
        s = t; return opl::utf(s);
    }
    std::string o; for (char c : s) { if (c == 0x1A) break; if (c != '\r') o += c; }
    if (isUtf(o)) return o;
    std::string w; for (char c : o) w += c == '\n' || c == '\t' ? std::string(1, c) : opl::utf(std::string(1, c));
    return w;
}
std::string kept(const std::string& t, bool returns) { std::string o; for (char c : opl::psion(t)) { if (c == '\n' && returns) o += '\r'; o += c; } return o; }

// ------------------------------------------------ what a program sees of the Psion

class Outside : public opl::Host {
public:
    Outside(Fat& f, const app::App* p) : card(f), packed(p) {}
    int go = 0; std::string title;
    bool stopped = false;

    uint8_t* screen() override { return hw::screen; }
    const Font& font(int f, int s, int z) override { return letters::font(f, s, z); }
    uint32_t ms() override { const uint32_t t = hw::ticks(); passed += t - last; last = t; return uint32_t(passed / (hw::TIMER / 1000)); }
    opl::Time now() override { const Now n = ui::now(); return {n.year, n.month + 1, n.day, n.hour, n.minute, n.second, (n.weekday + 6) % 7}; }
    bool wait(opl::Input& in, int t) override {
        if (stopped || go) { in.kind = opl::Input::STOP; return true; }
        static uint32_t end; static Outside* me; me = this; end = ms() + uint32_t(std::max(t, 0)); in = {};
        if (hw::tick()) { ui::looked(); if (!(++beats & 63) && alarms::due()) alarms::attend(); if (t < 0 || t > 20) ui::idle(false); }
        ui::watch = !t ? +[] { return true; } : t > 0 ? +[] { return int32_t(end - me->ms()) <= 0; } : nullptr;
        for (;;) {
            const Event e = ui::wait();
            if (e.kind == Event::DATA) { ui::watch = nullptr; return false; }
            if (e.kind == Event::TICK) continue;
            if (!take(e, in)) { if (stopped || go) { in.kind = opl::Input::STOP; break; } continue; }
            break;
        }
        ui::watch = nullptr; return true;
    }
    void beep(int hertz, int t) override { hw::beep(uint32_t(hertz)); for (const uint32_t end = ms() + uint32_t(std::min(t, 5000)); int32_t(end - ms()) > 0;) hw::rest(); hw::beep(0); }
    void off() override { hw::off(); settle(); }
    uint32_t freeKB() override { return card.freeKB(); }

    const std::string* inside(const std::string& p) const { if (!packed) return nullptr; const std::string l = lower(p); return l.compare(0, 4, "opl/") ? nullptr : app::file(*packed, p.substr(4)); }
    bool read(const std::string& p, std::string& d) override { if (const std::string* s = inside(p)) { d = *s; return true; } std::string f, n; split(p, f, n); return card.read(f, n, d); }
    bool write(const std::string& p, const std::string& d) override { std::string f, n; split(p, f, n); return !n.empty() && d.size() <= Fat::BIGGEST && card.write(f, n, d, ui::now().dos); }
    bool remove(const std::string& p) override { std::string f, n; split(p, f, n); return card.remove(f, n); }
    bool rename(const std::string& a, const std::string& b) override { std::string f, n, g, k; split(a, f, n); split(b, g, k); return card.move(f, n, g, k); }
    bool folder(const std::string& p, bool make) override { return make ? card.makeFolder(p, ui::now().dos) : card.removeFolder(p); }
    bool list(const std::string& p, std::vector<opl::Found>& l) override {
        std::vector<Fat::Entry> e; const bool there = card.list(p, e); for (auto& x : e) l.push_back({x.name, x.size, x.folder});
        if (packed && lower(p) == "opl") { for (auto& f : packed->files) l.push_back({f.first, uint32_t(f.second.size()), false}); return true; }
        return there;
    }

    int menu(const std::vector<opl::MenuItem>& cards, int& on) override {
        // What's asked for has its own strip along the top, as everything here does.
        std::vector<std::vector<Choice>> l(cards.size()); std::vector<std::string> words; words.reserve(400); std::vector<const opl::MenuItem*> which{nullptr};
        for (size_t i = 0; i < cards.size(); i++) {
            bool line = false;
            for (const auto& it : cards[i].more) {
                const int k = abs(it.key), c = k & 255; std::string s = opl::utf(it.text); if (k & 0x2000) s = "\u2022 " + s; if (k & 0x1000) s = "(" + s + ")"; if (!it.more.empty()) s += "\u2026";
                words.push_back(s); const char* a = words.back().c_str(); words.push_back(!it.more.empty() || c <= 32 ? "" : c >= 'A' && c <= 'Z' ? std::string("Shift+Ctrl+") + char(c) : std::string("Ctrl+") + char(c >= 'a' && c <= 'z' ? c - 32 : c));
                which.push_back(&it); l[i].push_back({a, int(which.size()) - 1, words.back().c_str(), line}); line = it.key < 0;
            }
        }
        std::vector<std::string> names; std::vector<DropDown> d; names.reserve(cards.size()); for (size_t i = 0; i < cards.size(); i++) { names.push_back(opl::utf(cards[i].text)); d.push_back({names.back().c_str(), l[i].data(), int(l[i].size())}); }
        const MenuBar bar(d.data(), int(d.size())); bar.draw(title); settle();
        const int k = bar.open(std::clamp(on >> 8, 0, int(d.size()) - 1)); settle();
        if (isGo(k)) { go = k; return STOPPED; }
        if (k <= 0 || k >= int(which.size())) return 0;
        const opl::MenuItem* it = which[size_t(k)];
        for (size_t i = 0, n = 1; i < cards.size(); n += cards[i++].more.size()) if (size_t(k) < n + cards[i].more.size()) { on = int(i << 8 | (size_t(k) - n)); break; }
        if (!it->more.empty()) return popup(0, 0, 0, it->more);
        return it->key & 0x1000 && it->key > 0 ? 0 : abs(it->key) & 255;
    }
    int popup(int, int, int, const std::vector<opl::MenuItem>& l) override {
        std::vector<std::string> n; std::vector<Item> i; for (auto& x : l) { std::string s = opl::utf(x.text); if (abs(x.key) & 0x2000) s = "\u2022 " + s; n.push_back(s); } for (size_t k = 0; k < l.size() && k < 12; k++) i.push_back({n[k].c_str(), int(k) + 1});
        const Event e = ui::menu(i.data(), int(i.size())); settle(); if (isGo(e.key)) { go = e.key; return STOPPED; }
        return e.key > 0 && e.key <= int(l.size()) ? abs(l[size_t(e.key - 1)].key) & 255 : 0;
    }
    int dialog(opl::Dialog& d) override;

    int beats = 0;
private:
    Fat& card; const app::App* packed; uint64_t passed = 0; uint32_t last = hw::ticks();
    bool take(const Event& e, opl::Input& in) {
        using I = opl::Input; in.mods = (e.shift ? 2 : 0) | (e.ctrl ? 4 : 0) | (caps ? 16 : 0);
        if (e.kind == Event::PEN || e.kind == Event::MOVE || e.kind == Event::UP) { in.kind = e.kind == Event::PEN ? I::DOWN : e.kind == Event::MOVE ? I::MOVE : I::UP; in.x = e.x; in.y = e.y; return true; }
        if (e.kind != Event::KEY || !e.key) return false;
        if (isGo(e.key)) { go = e.key; return false; }
        if (e.ctrl && e.key == ESC) { stopped = true; return false; }
        in.kind = I::KEY; int k = e.key;
        switch (e.key) {
        case ENTER: k = 13; in.scan = 3; break; case BACK: in.scan = 1; break; case TAB: in.scan = 2; break; case ESC: in.scan = 4; break; case FORWARD: k = 8; in.scan = 1; in.mods |= 2; break;
        case LEFT: k = 4103; in.scan = 14; break; case RIGHT: k = 4104; in.scan = 15; break; case UP: k = 4105; in.scan = 16; break; case DOWN: k = 4106; in.scan = 17; break;
        case HOME: k = 4098; in.scan = 5; break; case END: k = 4099; in.scan = 6; break; case PAGEUP: k = 4100; in.scan = 7; break; case PAGEDOWN: k = 4101; in.scan = 8; break;
        case DO_MENU: k = 4150; in.scan = 148; break; case DO_CLIP: k = 10001; break; case DO_BIGGER: k = 10003; break; case DO_SMALLER: k = 10004; break;
        default:
            if (e.key >= 0x110000) return false;
            in.scan = e.key >= 'a' && e.key <= 'z' ? e.key - 32 : e.key < 128 ? e.key : 0; k = uint8_t(opl::psion(utf8(uint32_t(e.key)))[0]);
            if (e.ctrl && (k | 32) >= 'a' && (k | 32) <= 'z') k &= 31;
        }
        in.key = k; return true;
    }
};

// ---- dialogs, made of the same things as anyone's
int days(int y, int m, int d) { static const int D[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334}; const int l = y - (m <= 2); return (y - 1900) * 365 + l / 4 - l / 100 + l / 400 - 460 + D[m - 1] + d - 1; }          // from 1/1/1900
void date(int n, int& y, int& m, int& d) { y = 1900 + n / 366; while (days(y + 1, 1, 1) <= n) y++; m = 12; while (m > 1 && days(y, m, 1) > n) m--; d = n - days(y, m, 1) + 1; }
bool numbers(const std::string& s, std::vector<int>& v) { v.clear(); bool in = false; for (char c : s) { if (c >= '0' && c <= '9') { if (!in) v.push_back(0); v.back() = v.back() * 10 + c - '0'; in = true; } else { in = false; if (c == '-') return false; } } return !v.empty(); }
int Outside::dialog(opl::Dialog& d) {
    using D = opl::Dialog;
    constexpr int MARGIN = 14; int step = 28, prompt = 0, wide = 0; const int n = int(d.items.size());
    std::vector<std::string> p, val; int tall = 0, few = 0;          // lines to choose from go together in a list
    auto chosen = [&](int k) { return k >= 0 && k < n && d.items[size_t(k)].kind == D::TEXT && d.items[size_t(k)].flags & 0x400; };
    auto run = [&](int k) { int c = 0; while (chosen(k + c)) c++; return c; };
    auto high = [](int c) { return std::min(c, 7) * 22 + 4; };
    for (int k = 0; k < n; k++) if (chosen(k) && !chosen(k - 1)) { tall += high(run(k)) + 4; few += run(k); }
    for (auto& i : d.items) {
        p.push_back(opl::utf(i.prompt)); char b[32]; std::string v; int w = 0;
        switch (i.kind) {
        case D::TEXT: v = opl::utf(i.text); w = width(v) + 4; if (i.flags & 0x400) { if (!p.back().empty() && !v.empty()) v = "   " + v; v = p.back() + v; p.back().clear(); w = width(v) + 30; } break;
        case D::CHOICE: for (auto& x : i.names) w = std::max(w, width(opl::utf(x)) + 44); break;
        case D::LONG: snprintf(b, sizeof b, "%.0f", i.n); v = b; w = 130; break;
        case D::FLOAT: snprintf(b, sizeof b, "%.12g", i.n); v = b; w = 150; break;
        case D::TIME: { const int t = int(i.n); if (i.flags & 1) snprintf(b, sizeof b, "%02d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else snprintf(b, sizeof b, "%02d:%02d", t / 3600, t / 60 % 60); v = b; w = 100; break; }
        case D::DATE: { int y, m, q; date(std::max(0, int(i.n)), y, m, q); snprintf(b, sizeof b, "%d/%d/%d", q, m, y); v = b; w = 120; break; }
        case D::EDIT: v = opl::utf(i.text); w = std::clamp((i.lines ? i.lines : std::min(i.most, 30)) * 9 + 20, 70, 380); break;
        case D::SECRET: w = std::clamp(i.most * 9 + 20, 70, 260); break;
        case D::FILE: v = opl::utf(i.text); w = 330; break;
        case D::CHECK: w = 30; break; case D::MANY: v = opl::utf(i.text); w = 330; break; case D::LINE: break;
        }
        val.push_back(v); if (!p.back().empty()) prompt = std::max(prompt, width(p.back()) + 14); wide = std::max(wide, w);
    }
    int rows = n - few; for (auto& i : d.items) if (i.kind == D::MANY) rows += 2;
    const bool named = !(d.flags & 2) && !d.title.empty(), side = d.flags & 1 && d.buttons.size() <= 4; if (rows > 5) step = std::max(21, std::min(28, ((side || d.buttons.empty() ? 196 : 164) - tall) / rows));
    std::vector<std::string> bt; int bw = 0; for (auto& b : d.buttons) { bt.push_back(opl::utf(b.first)); bw = std::max(bw, std::max(76, width(bt.back()) + 26)); }
    int w = std::max({prompt + wide, named ? width(opl::utf(d.title), BOLD) + 20 : 0, side ? 0 : int(bt.size()) * (bw + 10) - 10}) + MARGIN * 2 + (side && !bt.empty() ? bw + 14 : 0); w = std::clamp(w, 180, W - 20);
    const int h = std::min(212, 16 + rows * step + tall + (bt.empty() || side ? 0 : 36)); const int field = w - MARGIN * 2 - prompt - (side && !bt.empty() ? bw + 14 : 0);
    // Its shape, and then what's in it, so that nothing in the words can upset it.
    std::string f = "Form D\nWidth=" + std::to_string(w) + "\nHeight=" + std::to_string(h) + "\n"; int y = 8, at = 1; std::vector<int> who, label, press;
    auto part = [&](const char* kind, int x, int yy, int ww, int hh, const std::string& more = "") { f += std::string(kind) + " p" + std::to_string(at) + "\nLeft=" + std::to_string(x) + "\nTop=" + std::to_string(yy) + "\nWidth=" + std::to_string(ww) + "\nHeight=" + std::to_string(hh) + "\n" + more; return ++at; };
    for (int k = 0; k < n; k++) {
        const auto& i = d.items[size_t(k)]; const bool alone = i.kind == D::TEXT && i.prompt.empty(); const int x = alone ? MARGIN : MARGIN + prompt, ww = alone ? field + prompt : field, lh = std::min(step - 2, 24);
        if (chosen(k)) { label.push_back(0); if (chosen(k - 1)) who.push_back(0); else { const int c = run(k); who.push_back(part("ListBox", MARGIN, y, field + prompt, high(c))); y += high(c) + 4; } continue; }
        label.push_back(i.prompt.empty() || i.kind == D::LINE ? 0 : part("Label", MARGIN, y + (step - lh) / 2 - 1, prompt - 8, lh));
        const int align = i.flags & 3;
        switch (i.kind) {
        case D::TEXT: who.push_back(part("Label", x, y + (step - lh) / 2 - 1, ww, lh, align == 1 ? "Align=Right\n" : align == 2 ? "Align=Centre\n" : "")); break;
        case D::CHOICE: who.push_back(part("ComboBox", x, y, std::min(ww, wide), step - 3)); break; case D::CHECK: who.push_back(part("CheckBox", x, y, 30, step - 3)); break;
        case D::MANY: who.push_back(part("Memo", x, y, ww, step * 3 - 4)); y += step * 2; break; case D::LINE: who.push_back(0); break;
        default: who.push_back(part("Edit", x, y, i.kind == D::FILE ? ww - 40 : std::min(ww, wide), step - 3, i.kind == D::SECRET ? "Password=1\n" : "")); if (i.kind == D::FILE) part("Button", x + ww - 36, y, 36, step - 3, "Text=...\n");
        }
        y += step;
    }
    int bx = (w - (int(bt.size()) * (bw + 10) - 10)) / 2; for (size_t k = 0; k < bt.size(); k++) { const int c = d.buttons[k].second; const std::string how = c < 0 || (c & 255) == 27 ? "Cancel=1\n" : (c & 255) == 13 ? "Default=1\n" : ""; press.push_back(side ? part("Button", w - MARGIN - bw, 8 + int(k) * 32, bw, 26, how) : part("Button", bx, h - 36, bw, 28, how)); bx += bw + 10; }
    static uint8_t was[hw::LINE * hw::HEIGHT]; memcpy(was, hw::screen, sizeof was);
    auto kit = std::make_unique<kit::Kit>(); std::string wrong; if (!kit->load(f, wrong)) { ask("The dialog can't be shown", wrong, "OK"); return 0; }
    if (!d.title.empty() && named) kit->setText(1, opl::utf(d.title)); else kit->setNumber(1, kit::READ_ONLY, 1);
    for (size_t k = 0; k < d.items.size(); k++) { const auto& i = d.items[k]; if (label[k]) kit->setText(label[k], p[k]); if (!who[k]) continue; if (chosen(int(k))) { for (int c = 0; c < run(int(k)); c++) kit->add(who[k], val[k + size_t(c)]); kit->setNumber(who[k], kit::INDEX, 0); } else if (i.kind == D::CHOICE) { for (auto& x : i.names) kit->add(who[k], opl::utf(x)); kit->setNumber(who[k], kit::INDEX, std::clamp(int(i.n), 1, std::max(1, int(i.names.size()))) - 1); } else if (i.kind == D::CHECK) kit->setNumber(who[k], kit::CHECKED, i.n != 0); else kit->setText(who[k], val[k]); }
    for (size_t k = 0; k < bt.size(); k++) kit->setText(press[k], bt[k]);
    kit->show(1); settle(); int out = -1; const uint8_t* const e0 = was;
    auto whole = [&](int key) {          // takes what's been typed: false if something isn't right
        for (size_t k = 0; k < d.items.size(); k++) {
            auto& i = d.items[k]; if (!who[k]) continue; const std::string t = kit->text(who[k]); std::string bad; double v = 0; std::vector<int> q;
            switch (i.kind) {
            case D::CHOICE: i.n = kit->number(who[k], kit::INDEX) + 1; break; case D::CHECK: i.n = kit->number(who[k], kit::CHECKED) ? -1 : 0; break;
            case D::EDIT: case D::SECRET: case D::FILE: case D::MANY: i.text = opl::psion(t); if (int(i.text.size()) > i.most) bad = std::to_string(i.most) + " letters is the most."; if (i.kind == D::FILE && i.text.empty() && !(i.flags & 0x20)) bad = "It needs a file's name."; break;
            case D::LONG: case D::FLOAT: { char* e; v = strtod(t.c_str(), &e); while (*e == ' ') e++; if (t.empty() || *e) bad = "It should be a number."; break; }
            case D::TIME: if (!numbers(t, q) || q.size() < 2 || q.size() > 3 || q[1] > 59 || (q.size() > 2 && q[2] > 59) || q[0] > (i.flags & 2 ? 9999 : 23)) bad = "It should be a time, like 9:30."; else v = q[0] * 3600 + q[1] * 60 + (q.size() > 2 ? q[2] : 0); break;
            case D::DATE: if (numbers(t, q) && q.size() == 3 && q[2] < 100) q[2] += q[2] < 80 ? 2000 : 1900; { bool ok = q.size() == 3 && q[1] >= 1 && q[1] <= 12 && q[0] >= 1 && q[0] <= 31 && q[2] >= 1900 && q[2] < 2155; if (ok) { v = days(q[2], q[1], q[0]); int a, b, c; date(int(v), a, b, c); ok = b == q[1]; } if (!ok) bad = "It should be a date, like 31/12/2026."; } break;
            default: break;
            }
            if (i.kind == D::LONG || i.kind == D::FLOAT || i.kind == D::TIME || i.kind == D::DATE) { if (bad.empty() && (v < i.least || v > i.top)) { auto say = [&](double x) { char b[32]; if (i.kind == D::DATE) { int a, m, c; date(int(x), a, m, c); snprintf(b, sizeof b, "%d/%d/%d", c, m, a); } else if (i.kind == D::TIME) snprintf(b, sizeof b, "%d:%02d", int(x) / 3600, int(x) / 60 % 60); else snprintf(b, sizeof b, "%.10g", x); return std::string(b); }; bad = "It should be from " + say(i.least) + " to " + say(i.top) + "."; } if (bad.empty()) i.n = v; }
            if (!bad.empty()) { ask(p[k].empty() ? "That isn't right" : p[k], bad, "OK"); kit->focusOn(who[k]); memcpy(hw::screen, e0, sizeof was); kit->again(1); return false; }
        }
        out = key; return true;
    };
    auto button = [&](size_t k) { const int c = d.buttons[k].second; if (c < 0) out = 0; else if ((c & 255) == 27) { whole(27); if (out < 0) out = 27; } else whole(c & 255); };
    while (out < 0) {
        kit->draw(); Event e = ui::wait(); auto line = [&](size_t k) { return k < who.size() ? int(k) + (chosen(int(k)) ? std::max(0, kit->number(who[k], kit::INDEX)) : 0) + (named ? 2 : 1) : 1; };
        if (e.kind == Event::TICK) { kit->tick(); continue; }
        if (e.kind == Event::KEY) {
            if (!e.key) continue;
            if (isGo(e.key)) { go = e.key; out = STOPPED; break; }
            const int on = kit->focused(); size_t k = 0; while (k < who.size() && who[k] != on) k++; const D::Kind what = k < who.size() ? d.items[k].kind : D::TEXT;
            bool used = false;
            for (size_t b = 0; b < d.buttons.size() && !used; b++) { const int q = abs(d.buttons[b].second), c = q & 255; if ((c == 13 && e.key == ENTER && what != D::MANY) || (c == 27 && e.key == ESC) || (c > 32 && (e.key | 32) == (c | 32) && (e.ctrl || (q & 0x200))) || (c == 32 && e.key == ' ' && what != D::EDIT && what != D::MANY)) { button(b); used = true; } }
            if (used) continue;
            if (e.key == ESC) { out = 0; break; }
            if (e.key == ENTER && what != D::MANY) { if (d.buttons.empty()) whole(line(k)); continue; }
            const int here = k < who.size() && chosen(int(k)) ? kit->number(who[k], kit::INDEX) : -1;
            if ((e.key == UP || e.key == DOWN) && what != D::MANY && !(here >= 0 && (e.key == UP ? here > 0 : here + 1 < run(int(k))))) { e.shift = e.key == UP; e.key = TAB; }
            if ((e.key == LEFT || e.key == RIGHT) && what == D::CHOICE) e.key = e.key == LEFT ? UP : DOWN;
            if ((e.key == LEFT || e.key == RIGHT) && what == D::CHECK) e.key = ' ';
        }
        kit->take(e); int a, b;
        while (kit->next(a, b) && out < 0) {
            if (b == kit::CLOSING) { out = 0; break; }
            if (b == kit::CHOSEN && d.buttons.empty()) for (size_t k = 0; k < who.size(); k++) if (who[k] == a && chosen(int(k))) whole(line(k));
            if (b != kit::CLICKED) continue;
            for (size_t k = 0; k < press.size(); k++) if (press[k] == a) button(k);
            for (size_t k = 0; k < who.size(); k++) if (d.items[k].kind == D::FILE && who[k] + 1 == a) {
                std::string t = kit->text(who[k]); for (char& c : t) if (c == '\\') c = '/';
                std::string dir, nm; split(t.size() > 2 && t[1] == ':' ? t.substr(3) : t, dir, nm); if (dir.empty()) dir = FOLDER;
                std::vector<Fat::Entry> l; card.list(dir, l); std::vector<std::string> names; for (auto& x : l) if (!x.folder) names.push_back(x.name);
                const int c = names.empty() ? (ask("There's nothing there", "Type the name of the file instead.", "OK"), -1) : pick(p[k].empty() ? "Which file?" : p[k].c_str(), names); if (c >= 0) { std::string v = "D:\\" + dir + "\\" + names[size_t(c)]; for (char& x : v) if (x == '/') x = '\\'; kit->setText(who[k], v); }
                memcpy(hw::screen, was, sizeof was); kit->again(1);
            }
        }
        if (stopped) out = STOPPED;
    }
    kit->hide(1); memcpy(hw::screen, was, sizeof was); settle(); return out;
}

// ------------------------------------------------ making one, and running it

struct Source { Fat* card; std::string folder; const app::App* packed; };
bool find(void* w, const std::string& name, std::string& t) {
    const Source& s = *static_cast<Source*>(w);
    std::string n = name; if (const size_t c = n.find_last_of("\\/:"); c != n.npos) n.erase(0, c + 1);
    if (s.packed) if (const std::string* p = app::file(*s.packed, n)) { t = opl::psion(shown(*p)); return true; }
    for (const std::string& f : {s.folder, std::string(FOLDER)}) if (s.card->read(f, n, t)) { t = opl::psion(shown(t)); return true; }
    return opl::included(lower(n), t);
}
bool forStudio = false;
opl::Ending play(Fat& card, const std::string& path, std::string made, const app::App* packed, int& then) {
    fill(0, 0, W, H, 0); settle();
    Outside o(card, packed); std::string f, n; split(path, f, n); o.title = n.substr(0, n.rfind('.'));
    std::string where = "D:\\" + path; for (char& c : where) if (c == '/') c = '\\';
    uint32_t memory = 1 << 20; for (; memory > 128 << 10; memory -= 128 << 10) if (void* q = malloc(memory + (900 << 10))) { free(q); break; }
    opl::Ending e;
    { auto m = std::make_unique<opl::Machine>(o, memory); e = m->run(opl::psion(where), made); }
    ui::watch = nullptr; hw::beep(0); letters::forget(); then = o.go;
    if (forStudio) card.write("", "STUDIO.OUT", e.why.empty() ? "finished" : "wrong\t" + opl::utf(e.file) + "\t" + std::to_string(e.line) + "\t" + opl::utf(e.why), ui::now().dos);
    forStudio = false; settle(); return e;
}
std::string said(const opl::Ending& e) { return e.why.empty() ? "" : opl::utf(e.why) + (e.procedure.empty() ? "" : ", in " + opl::utf(e.procedure) + ":"); }

// ------------------------------------------------ writing one

enum Do { NEW = 1, OPEN_IT, SAVE, SAVE_AS, REVERT, LEAVE, UNDO, REDO, CUT, COPY, PASTE, ALL_OF_IT, FIND, FIND_NEXT, REPLACE, GO_LINE, RUN, CHECK, MAKE, MAKE_OPO, BIGGER, SMALLER, CAPS, KEYS, ABOUT, SAMPLES };
const Choice FILE_[] = {{"New", NEW, "Ctrl+N"}, {"Open\u2026", OPEN_IT, "Ctrl+O"}, {"Save", SAVE, "Ctrl+S"}, {"Save as\u2026", SAVE_AS}, {"Go back to what's on the card", REVERT, "", true}, {"Home", LEAVE, "", true}};
const Choice EDIT[] = {{"Undo", UNDO, "Ctrl+Z"}, {"Do it again", REDO, "Ctrl+Y"}, {"Cut", CUT, "Ctrl+X", true}, {"Copy", COPY, "Ctrl+C"}, {"Paste", PASTE, "Ctrl+V"}, {"All of it", ALL_OF_IT, "Ctrl+A"}};
const Choice SEARCH[] = {{"Find\u2026", FIND, "Ctrl+F"}, {"Find the next", FIND_NEXT, "Ctrl+G"}, {"Replace\u2026", REPLACE, "Ctrl+H"}, {"Go to line\u2026", GO_LINE, "Ctrl+L", true}};
const Choice PROGRAM[] = {{"Run", RUN, "Ctrl+R"}, {"Translate, to look for mistakes", CHECK, "Ctrl+T"}, {"Make an app of it", MAKE, "Ctrl+M", true}, {"Make an .OPO, for any Series 5", MAKE_OPO}};
const Choice OPTIONS[] = {{"Bigger letters", BIGGER, "+"}, {"Smaller letters", SMALLER, "\u2013"}, {"Caps Lock", CAPS, "Fn+Tab", true}};
const Choice HELPS[] = {{"Keys", KEYS}, {"Get the examples", SAMPLES}, {"About this OPL", ABOUT}};
#define N(x) int(sizeof x / sizeof *x)
const DropDown MENUS[] = {{"File", FILE_, N(FILE_)}, {"Edit", EDIT, N(EDIT)}, {"Search", SEARCH, N(SEARCH)}, {"Program", PROGRAM, N(PROGRAM)}, {"Options", OPTIONS, N(OPTIONS)}, {"Help", HELPS, N(HELPS)}};
const MenuBar BAR(MENUS, N(MENUS));
constexpr const char* FIRST = "PROC Main:\n  PRINT \"Hello\"\n  GET\nENDP\n";

class Desk {
public:
    explicit Desk(Fat& f) : card(f) { self = this; code.size = size; code.opl = true; }
    ~Desk() { size = code.size; self = nullptr; }
    int run() {
        std::vector<Fat::Entry> l;
        if (!card.list(FOLDER, l) && card.makeFolder(FOLDER, now().dos)) for (auto& e : opl::EXAMPLES) card.write(FOLDER, e.name, kept(e.text, true), now().dos);
        for (;;) {
            const Chosen c = chooseFile(card, USE, place, then, note);
            if (c == Chosen::LEAVE) return then;
            if (c == Chosen::FRESH) fresh();
            else if (const std::string n = lower(place.name); n.ends_with(".opo")) { const int k = oplHere(card, (place.folder.empty() ? place.name : place.folder + "/" + place.name).c_str()); if (k && k != GO_OPL) return k; continue; }
            else if (!load()) continue;
            leaving = [] { self->keep(); };
            write(); leaving = nullptr; code.set("");
            if (then) return then;
        }
    }

private:
    static Desk* self; static int size;
    Fat& card; FilePlace place; CodeEditor code;
    std::string note, message, sought, instead, footed; bool returns = true, bad = false; int then = 0;

    void fresh() { returns = true; place = {FOLDER, ""}; code.set(FIRST); code.go(size_t(5)); code.at = 9; }
    bool load() {
        std::string s;
        if (!card.read(place.folder, place.name, s)) { note = "It can't be read, or it's too big."; return false; }
        if (s.size() > CodeEditor::MOST * 3 / 4) { note = "It's too long to change here."; return false; }
        returns = s.empty() || s.find("\r\n") != s.npos || u4(s, 0) == 0x10000037; code.set(shown(s)); return true;
    }
    std::string title() const { return place.name.empty() ? "New program" : place.name; }
    bool keep(bool insist = false) {          // it's kept without being asked
        if (!insist && !code.changed) return true;
        if (place.name.empty()) { card.makeFolder(FOLDER, now().dos); place = {FOLDER, freshName(card, FOLDER, "Untitled", ".opl")}; }
        if (!card.write(place.folder, place.name, kept(code.text, returns), now().dos)) { say("It couldn't be saved: the card may be full, or have come out", true); return false; }
        code.changed = false; return true;
    }
    void head() { BAR.draw(title()); }
    void say(const std::string& s, bool wrong = false) { message = s; bad = wrong; }
    void foot() {
        const std::string right = std::to_string(code.line() + 1) + ":" + std::to_string(code.column() + 1) + (code.changed ? "  *" : "   "), is = message + "\t" + right + (bad ? "!" : "");
        if (is == footed) return;
        footed = is; fill(0, FOOT, W, H - FOOT, 0); fill(0, FOOT, W, 1, 2); const int r = W - 90;
        if (message.empty()) ui::text(10, FOOT + 1, "Ctrl+R runs it    Menu for the rest    Esc when you've finished", SMALL, 2);
        else { ui::text(10, FOOT + 1, fitted(message, r - 20, SMALL), SMALL); if (bad) invert(0, FOOT + 1, r, H - FOOT - 1); }
        ui::text(W - 80, FOOT + 1, right, SMALL);
    }
    void draw() { fill(0, 0, W, H, 0); head(); code.place(MenuBar::TALL + 1, FOOT); footed = "\t"; code.draw(); foot(); }
    void write() {
        then = 0; message.clear(); bad = false; draw();
        for (;;) {
            const Event e = wait(); if (e.kind == Event::TICK) continue;
            int does = 0;
            if (e.kind == Event::KEY) {
                if (!e.key) continue;
                if (!message.empty()) say("");
                if (e.key == ESC) { if (keep()) return; foot(); if (ask("It couldn't be saved", "Leave it anyway, and lose what's changed?", "Leave it", "Stay here", 1) == 0) return; draw(); continue; }
                if (e.key == DO_MENU) does = BAR.open(0); else if (e.key == DO_BIGGER) does = BIGGER; else if (e.key == DO_SMALLER) does = SMALLER;
                else if (e.key == DO_CLIP) { const Event c = clipMenu(); if (c.key) { if (isGo(c.key)) does = c.key; else code.key(c); } }
                else if (isGo(e.key)) does = e.key;
                else if (e.ctrl) switch (e.key | 32) { case 'n': does = NEW; break; case 'o': does = OPEN_IT; break; case 's': does = SAVE; break; case 'f': does = FIND; break; case 'g': does = FIND_NEXT; break; case 'h': does = REPLACE; break; case 'l': does = GO_LINE; break; case 'r': does = RUN; break; case 't': case 'k': does = CHECK; break; case 'm': does = MAKE; break; }
                if (!does && e.key < DO_MENU) code.key(e);
            } else if (e.kind == Event::PEN && e.y < MenuBar::TALL) { if (const int m = BAR.at(e.x, e.y); m >= 0) does = BAR.open(m); }
            else if (e.kind == Event::PEN || e.kind == Event::MOVE) { if (e.y < FOOT || e.kind == Event::MOVE) code.pen(e); }
            if (does && !act(does)) return;
            code.draw(); foot();
        }
    }
    void edits(int k) { code.key({Event::KEY, k, false, true}); }
    bool act(int d) {          // false if it's time to go
        if (isGo(d)) { if (d == GO_OPL) return true; if (!keep()) return true; then = d; return false; }
        switch (d) {
        case NEW: if (keep()) { fresh(); head(); code.again(); } break;
        case OPEN_IT: return !keep();
        case SAVE: if (keep(true)) { head(); say("Saved"); } break;
        case SAVE_AS: { FilePlace p = place; if (p.name.empty()) p.name = "Untitled.opl"; card.makeFolder(FOLDER, now().dos); const FilePlace was = place; if (askName(card, USE, p)) { place = p; if (keep(true)) say("Saved"); else place = was; } draw(); break; }
        case REVERT: if (place.name.empty()) { say("It hasn't been saved yet"); break; } if (ask("Go back to what's on the card?", "What's been changed since it was last saved goes.", "Go back", "Don't", 1) == 0) load(); draw(); break;
        case LEAVE: if (!keep()) return true; then = GO_HOME; return false;
        case UNDO: edits('z'); break; case REDO: edits('y'); break; case CUT: edits('x'); break; case COPY: edits('c'); break; case PASTE: edits('v'); break; case ALL_OF_IT: edits('a'); break;
        case FIND: { std::string s = code.chosen(); if (s.empty() || s.size() > 60 || s.find('\n') != s.npos) s = sought; if (askWords("Find", "What to look for", s) && !s.empty()) { sought = s; if (!code.find(s, true)) say("\u201C" + s + "\u201D isn't there"); } draw(); break; }
        case FIND_NEXT: if (sought.empty()) return act(FIND); if (!code.find(sought)) say("\u201C" + sought + "\u201D isn't there"); break;
        case REPLACE: {
            std::string s = sought; if (!askWords("Replace", "What to look for", s) || s.empty() || !askWords("Replace", "What to put instead", instead)) { draw(); break; }
            sought = s; const std::string low = lower(code.text), want = lower(s); std::string o; size_t i = 0; int n = 0; for (size_t p; (p = low.find(want, i)) != low.npos; i = p + want.size(), n++) { o.append(code.text, i, p - i); o += instead; }
            if (n) { o.append(code.text, i); const size_t at = std::min(code.at, o.size()); code.from = 0; code.at = code.text.size(); code.put(o); code.go(at); }
            draw(); say(n ? std::to_string(n) + (n == 1 ? " was replaced" : " were replaced") : "\u201C" + s + "\u201D isn't there"); break; }
        case GO_LINE: { std::string s; if (askWords("Go to a line", "Which line", s) && atoi(s.c_str()) > 0) code.go(atoi(s.c_str()) - 1, 0); draw(); break; }
        case CHECK: { std::string m; if (made(m)) say("No mistakes: it comes to " + std::to_string(m.size()) + " bytes"); break; }
        case RUN: {
            std::string m; if (!made(m)) break;
            keep(); int to = 0; const std::string p = (place.folder.empty() ? "" : place.folder + "/") + (place.name.empty() ? std::string("Untitled.opl") : place.name);
            const opl::Ending e = play(card, p, std::move(m), nullptr, to);
            if (to && to != GO_OPL && keep()) { then = to; return false; }
            if (!e.why.empty()) { if (e.line && lower(opl::utf(e.file)) == lower(title())) code.go(e.line - 1, 0); say(said(e), true); } else say(e.stopped ? "Stopped" : "");
            draw(); break; }
        case MAKE: case MAKE_OPO: {
            std::string m, t; if (!made(m) || !keep()) break;
            const std::string name = place.name.empty() ? std::string("Untitled") : place.name.substr(0, place.name.rfind('.'));
            if (d == MAKE_OPO) { if (card.write(place.folder, name + ".opo", m, now().dos)) say(name + ".opo is beside it on the card"); else say("It couldn't be saved: the card may be full, or have come out", true); break; }
            app::App a; a.language = 'O'; a.files.emplace_back(name + ".opo", m); a.files.emplace_back(name + ".opl", kept(code.text, returns));
            // And whatever's named in it that's beside it: what it includes, its pictures, and its modules.
            const std::string& x = code.text; for (size_t i = 0; (i = x.find('"', i)) != x.npos;) { const size_t e = x.find('"', i + 1); if (e == x.npos) break; std::string n = x.substr(i + 1, e - i - 1); i = e + 1; const std::string l = lower(n); if (l.size() > 4 && (l.ends_with(".mbm") || l.ends_with(".opo") || l.ends_with(".oph") || l.ends_with(".oxh")) && n.find_first_of("\\/") == n.npos && !app::file(a, n) && card.read(place.folder, n, t)) a.files.emplace_back(n, t); }
            if (card.read(place.folder, name + ".ICN", t)) a.hasIcon = app::icon(t, a.icon);
            card.makeFolder("APPS", now().dos);
            if (!card.write("APPS", name + ".APP", app::pack(a), now().dos)) say("It couldn't be saved: the card may be full, or have come out", true); else say(name + ".APP is in APPS on the card. My programs can start it");
            break; }
        case BIGGER: if (code.size < 3) { code.size++; code.again(); } break; case SMALLER: if (code.size) { code.size--; code.again(); } break;
        case CAPS: caps = !caps; say(caps ? "Caps Lock is on" : "Caps Lock is off"); break;
        case KEYS: case ABOUT: help(d); draw(); break;
        case SAMPLES: { int n = 0; for (auto& e : opl::EXAMPLES) { std::string t; if (!card.read(FOLDER, e.name, t) && card.write(FOLDER, e.name, kept(e.text, true), now().dos)) n++; } n += games::sources(card, FOLDER); say(n ? "They're in OPL now: Sketch, Books, Stars and Mines" : "They're all there already, in OPL"); break; }
        }
        return true;
    }
    bool made(std::string& m) {
        opl::About a; opl::Mistake w; Source s{&card, place.folder, nullptr}; say("Translating\u2026"); foot();
        if (opl::compile(opl::psion(title()), opl::psion(code.text), m, a, w, find, &s)) { say(""); return true; }
        const std::string f = opl::utf(w.file);
        if (f == title()) { code.go(std::max(0, w.line - 1), 0); size_t at = code.at; for (int i = 1; i < w.column && at < code.text.size() && code.text[at] != '\n'; i++) next(code.text, at); code.go(at); say(opl::utf(w.why), true); }
        else say(f + ", line " + std::to_string(w.line) + ": " + opl::utf(w.why), true);
        return false;
    }
    void help(int which) {
        static const char* const K[] = {"Ctrl+R\tRuns it", "Ctrl+T\tTranslates it, which only looks for mistakes", "Ctrl+Esc\tStops a program that's running", "Ctrl+M\tMakes an app of it, for My programs", "Ctrl+F, Ctrl+G\tFinds something, and then the next", "Tab, Shift+Tab\tMoves what's chosen in and out", "Ctrl+left, right\tA word at a time"};
        static const char* const A[] = {"It's the language that Psions had built in, as the Series 5 has it.", "Programs that were made on a Series 5 run here: .OPO files, and .APP ones too.", "What's made here is the same as a Series 5 makes, so it runs on one of those.", "C: and D: are both the card. A program's own files are beside it, in OPL.", "Databases are kept in a simpler way: the Psion's own can be read, and are", "copied to a new one, with the old one kept as .old, if they're changed.", "What it doesn't have: programs for a Series 3, printing, sound files, and", "OPXs that aren't Date, Bmp, System, Buffer or SystInfo."};
        const char* const* l = which == KEYS ? K : A; const int n = which == KEYS ? N(K) : N(A);
        fill(0, 0, W, H, 0); ui::text(10, 0, which == KEYS ? "Keys" : "About this OPL", BOLD); invert(0, 0, W, MenuBar::TALL);
        for (int i = 0; i < n; i++) { const char* tab = strchr(l[i], '\t'); const int y = 28 + i * 23; if (tab) { ui::text(16, y, std::string_view(l[i], size_t(tab - l[i])), BOLD); ui::text(160, y, tab + 1); } else ui::text(16, y, l[i]); }
        fill(0, FOOT, W, 1, 2); ui::text(10, FOOT + 1, "Press any key", SMALL, 2);
        for (;;) { const Event v = wait(); if (v.kind == Event::PEN || (v.kind == Event::KEY && v.key)) break; }
    }
};
Desk* Desk::self = nullptr;
int Desk::size = 1;
}

bool oplProgram(const std::string& s) { return s.size() >= 16 && u4(s, 0) == 0x10000037 && (u4(s, 4) == 0x10000073 || u4(s, 4) == 0x10000074) && opl::uidCheck(u4(s, 0), u4(s, 4), u4(s, 8)) == u4(s, 12); }
int oplHere(Fat& card, const char* run, bool studio) {
    if (!run) { Desk d(card); return d.run(); }
    std::string path = run, folder, name, s; split(path, folder, name); int then = 0; app::App a; bool packed = false;
    if (!card.read(folder, name, s)) { ask("It can't be read", "The card may have come out, or the file's too big.", "OK"); return 0; }
    app::App h;
    if (app::head(s, h)) {
        if (!app::unpack(s, a) || a.language != 'O') { ask("It can't be run", "The file's damaged, or needs a newer Psiren.", "OK"); return 0; }
        card.makeFolder(FOLDER, now().dos); packed = true; folder = FOLDER; name = a.files[0].first; path = folder + "/" + name; s = a.files[0].second;
    }
    if (!opl::Machine::check(s)) {
        if (!s.compare(0, 13, "OPLObjectFile")) { ask("It's for an older Psion", "Programs for a Series 3 can't be run yet: only a Series 5's.", "OK"); return 0; }
        const std::string l = lower(name);
        if (l.ends_with(".opo") || l.ends_with(".app")) { ask("It can't be run", "It isn't an OPL program for a Series 5. Ones that were written in C++ can't be run here.", "OK"); return 0; }
        fill(0, 0, W, H, 0); ui::text((W - width("Translating\u2026", BOLD)) / 2, 106, "Translating\u2026", BOLD);
        opl::About b; opl::Mistake w; Source from{&card, folder, packed ? &a : nullptr}; std::string m;
        if (!opl::compile(opl::psion(name), opl::psion(shown(s)), m, b, w, find, &from)) { ask("There's a mistake in it", opl::utf(w.file) + ", line " + std::to_string(w.line) + ": " + opl::utf(w.why), "OK"); return 0; }
        s = std::move(m);
        if (packed) {                                    // and next time it won't have to be
            const std::string made = name.substr(0, name.rfind('.')) + ".opo"; std::string in, n; split(run, in, n);
            a.files.insert(a.files.begin(), {made, s}); card.write(in, n, app::pack(a), now().dos); name = made; path = folder + "/" + name;
        }
    }
    forStudio = studio;
    const opl::Ending e = play(card, path, std::move(s), packed ? &a : nullptr, then);
    if (!e.why.empty() && !studio) ask("It stopped", said(e), "OK");
    return then;
}
