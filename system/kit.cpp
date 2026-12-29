// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "kit.h"
#include "hardware.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace kit {
using namespace ui;
const char* const NAMES[KINDS] = {"Form", "Label", "Button", "Edit", "Memo", "CheckBox", "RadioButton", "ListBox", "ComboBox", "ProgressBar", "GroupBox", "PaintBox", "Timer", "MenuItem"};
namespace {
constexpr int BAR = 24, ROW = 22, MOST_PARTS = 400;
const struct { const char* name; Number n; } KEYS[] = {{"left", LEFT}, {"top", TOP}, {"width", WIDTH}, {"height", HEIGHT}, {"visible", VISIBLE}, {"enabled", ENABLED}, {"checked", CHECKED}, {"itemindex", INDEX}, {"position", POSITION}, {"min", LEAST}, {"max", MOST}, {"font", FONT}, {"align", ALIGN},
    {"interval", INTERVAL}, {"modalresult", RESULT}, {"password", SECRET}, {"numbers", NUMBERS}, {"readonly", READ_ONLY}, {"default", IS_DEFAULT}, {"cancel", IS_CANCEL}, {"group", GROUP_NUMBER}};
// The clock's has only numbers in it.
const Font& font(int n, const std::string& s) { const Font* const F[] = {&TEXT, &SMALL, &BOLD, &BIG, &HUGE_, &CLOCK}; if (n == 5 && s.find_first_not_of("0123456789:") != s.npos) n = 4; return *F[n >= 0 && n < 6 ? n : 0]; }
std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
std::string trimmed(const std::string& s) { size_t a = 0, b = s.size(); while (a < b && uint8_t(s[a]) <= ' ') a++; while (b > a && uint8_t(s[b - 1]) <= ' ') b--; return s.substr(a, b - a); }
std::string unescaped(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) if (s[i] == '\\' && i + 1 < s.size()) { i++; o += s[i] == 'n' ? '\n' : s[i]; } else o += s[i]; return o; }
void size(Part& p) {                                 // what each is, if it doesn't say
    static const uint16_t S[KINDS][2] = {{W, H - BAR}, {160, 24}, {110, 28}, {180, 26}, {300, 80}, {180, 24}, {180, 24}, {200, 92}, {180, 26}, {200, 18}, {240, 100}, {200, 100}, {0, 0}, {0, 0}};
    p.n[WIDTH] = S[p.kind][0]; p.n[HEIGHT] = S[p.kind][1];
    p.n[VISIBLE] = p.n[ENABLED] = 1; p.n[INDEX] = -1; p.n[MOST] = 100; p.n[INTERVAL] = 1000;
}
bool digitOrSo(char c) { return (c >= '0' && c <= '9') || c == '.' || c == '-'; }
// Lines of it that are no wider than that.
std::vector<std::string_view> lines(std::string_view s, int wide, const Font& f) {
    std::vector<std::string_view> l;
    for (size_t i = 0; i <= s.size();) {
        size_t e = std::min(s.find('\n', i), s.size());
        std::string_view r = s.substr(i, e - i);
        for (;;) {
            size_t cut = r.size();
            while (cut && width(r.substr(0, cut), f) > wide) { const size_t b = r.rfind(' ', cut - 1); if (b == r.npos || !b) break; cut = b; }
            l.push_back(r.substr(0, cut));
            if (cut >= r.size() || l.size() > 12) break;
            r.remove_prefix(cut + 1);
        }
        i = e + 1;
        if (l.size() > 12) break;
    }
    return l;
}
void arrow(int x, int y, bool down, int shade) { for (int i = 0; i < 5; i++) fill(x + i, y + (down ? i : 4 - i), 10 - i * 2, 1, shade); }
const char* const ROUND[] = {"....######....", "..##......##..", ".#..........#.", ".#..........#.", "#............#", "#............#", "#............#", "#............#", "#............#", "#............#", ".#..........#.", ".#..........#.", "..##......##..", "....######...."};
}

int Kit::load(const std::string& t, std::string& wrong) {
    const size_t was = parts.size();
    int line = 0;
    auto bad = [&](const std::string& s) { wrong = s + ", at line " + std::to_string(line) + " of the form"; parts.resize(was); return 0; };
    const int form = int(was) + 1;
    for (size_t i = 0; i < t.size();) {
        const size_t e = std::min(t.find('\n', i), t.size());
        const std::string raw = t.substr(i, e - i), s = trimmed(raw);
        i = e + 1; line++;
        if (s.empty() || s[0] == ';') continue;
        const size_t q = s.find('=');
        if (q == s.npos) {                           // a new one
            const size_t g = std::min(s.find(' '), s.size());
            const std::string kind = low(s.substr(0, g));
            Part p;
            int k = 0;
            while (k < KINDS && low(NAMES[k]) != kind) k++;
            if (k == KINDS) return bad("There's no such thing as a " + s.substr(0, g));
            if ((k == FORM) != (parts.size() == was)) return bad(k == FORM ? "Only one form can be in here" : "The form has to come first");
            if (int(parts.size()) >= MOST_PARTS) return bad("That's too many");
            p.kind = Kind(k); p.name = trimmed(s.substr(g)); p.form = form;
            size(p);
            if (k == MEMO) p.editor = std::make_unique<Editor>();
            parts.push_back(std::move(p));
            continue;
        }
        if (parts.size() == was) return bad("The form has to come first");
        Part& p = parts.back();
        const std::string key = low(trimmed(s.substr(0, q))), v = trimmed(s.substr(q + 1));
        if (key == "text" || key == "caption") { p.text = unescaped(v); continue; }
        if (key == "items") { p.items.clear(); for (size_t a = 0; a <= v.size() && !v.empty();) { const size_t b = std::min(v.find('|', a), v.size()); p.items.push_back(unescaped(v.substr(a, b - a))); a = b + 1; } continue; }
        if (key.compare(0, 2, "on") == 0) continue;  // that's for the language
        if (key == "key") { p.key = v.empty() ? 0 : v[0] | 32; continue; }
        bool found = false;
        for (auto& x : KEYS) if (key == x.name) { found = true; const std::string w = low(v); p.n[x.n] = w == "true" || w == "yes" ? 1 : w == "false" || w == "no" ? 0 : x.n == ALIGN && w == "centre" ? 1 : x.n == ALIGN && w == "right" ? 2 : atoi(v.c_str()); }
        if (!found) return bad("There's nothing called " + trimmed(s.substr(0, q)) + " to set");
    }
    if (parts.size() == was) { line = 1; return bad("There's no form in here"); }
    Part& f = parts[was];
    f.parts = int(parts.size() - was) - 1;
    for (size_t i = was; i < parts.size(); i++) { Part& p = parts[i]; if (p.kind == EDIT) p.field.set(p.text); else if (p.kind == MEMO) p.editor->set(p.text); if (p.kind == EDIT) p.field.secret = p.n[SECRET]; }
    // Of some to choose one from, one's always chosen.
    if (f.n[WIDTH] >= W) { f.n[WIDTH] = W; f.n[HEIGHT] = H - BAR; }
    return form;
}

void Kit::corner(const Part& p, int& x, int& y) const {
    const Part& f = *at(p.form);
    if (whole(f)) { x = 0; y = BAR; } else { x = (W - f.n[WIDTH]) / 2; y = (H - f.n[HEIGHT] - BAR) / 2 + BAR; }
    if (p.kind != FORM) { x += p.n[LEFT]; y += p.n[TOP]; }
}

void Kit::show(int who) {
    Part* f = at(who);
    if (!f || f->kind != FORM) return;
    shown.erase(std::remove(shown.begin(), shown.end(), who), shown.end());
    shown.push_back(who);
    f->dirty = true; held = 0;
    if (!f->focus) for (int i = who + 1; i <= who + f->parts; i++) if (canFocus(*at(i))) { f->focus = i; break; }
    for (int i = who + 1; i <= who + f->parts; i++) if (Part& p = *at(i); p.kind == TIMER) p.due = hw::ticks() + uint32_t(p.n[INTERVAL]) * (hw::TIMER / 1000);
    tell(who, SHOWN);
}
void Kit::hide(int who) {
    shown.erase(std::remove(shown.begin(), shown.end(), who), shown.end());
    said.erase(std::remove_if(said.begin(), said.end(), [&](const Said& s) { return at(s.who)->form == who; }), said.end());
    held = 0; drawIn(0);
    for (int i : shown) at(i)->dirty = true;
}
void Kit::tell(int who, What what) {
    // Something that's only the latest of a lot needn't be said twice.
    if (what == MOVED || what == TIMED || what == PAINTING || what == CHANGED) for (auto& s : said) if (s.who == who && s.what == what) return;
    if (said.size() < 200) said.push_back({who, what});
}
bool Kit::next(int& who, int& what) {
    if (said.empty()) return false;
    who = said[0].who; what = said[0].what;
    said.erase(said.begin());
    return true;
}

// ------------------------------------------------ drawing

void Kit::drawIn(int who) {
    const Part* p = at(who);
    if (!p || p->kind != PAINT || !top() || p->form != top()) { x0 = y0 = 0; x1 = W; y1 = H; return; }
    corner(*p, x0, y0);
    x1 = std::min(W, x0 + p->n[WIDTH]); y1 = std::min(H, y0 + p->n[HEIGHT]);
}
void Kit::again(int who) { if (Part* p = at(who)) p->dirty = true; }

void Kit::draw() {
    if (shown.empty()) return;
    // A small one's in front of others, which are drawn first if they need it.
    size_t from = shown.size();
    for (size_t i = 0; i < shown.size(); i++) if (at(shown[i])->dirty) { from = i; break; }
    for (size_t i = from; i < shown.size(); i++) drawForm(shown[i]);
    const int f = top();
    for (int i = f + 1; i <= f + at(f)->parts; i++) if (Part& p = *at(i); p.dirty) { p.dirty = false; if (p.n[VISIBLE]) drawPart(p, at(f)->focus == i); }
}
void Kit::drawForm(int who) {
    Part& f = *at(who);
    f.dirty = false;
    int x, y;
    corner(f, x, y);
    const int w = f.n[WIDTH], h = f.n[HEIGHT];
    if (whole(f)) {
        const Now t = now();
        minute = t.minute;
        const char c[6] = {char('0' + t.hour / 10), char('0' + t.hour % 10), ':', char('0' + t.minute / 10), char('0' + t.minute % 10), 0};
        fill(0, 0, W, H, 0);
        ui::text(10, 0, fitted(f.text, W - 100, BOLD), BOLD); ui::text(W - 14 - width(c), 0, c); invert(0, 0, W, BAR - 1);
    } else {
        const int bar = f.n[READ_ONLY] ? 4 : BAR;     // (one with no title has no bar for it)
        fill(x + 4, y - bar + 4, w, h + bar, 2); fill(x, y - bar, w, h + bar, 0); frame(x, y - bar, w, h + bar, 3); frame(x + 1, y - bar + 1, w - 2, h + bar - 2, 3);
        if (bar == BAR) ui::text(x + 10, y - BAR, fitted(f.text, w - 20, BOLD), BOLD), invert(x + 2, y - BAR + 2, w - 4, BAR - 4);
    }
    for (int i = who + 1; i <= who + f.parts; i++) { Part& p = *at(i); p.dirty = false; if (p.editor) p.editor->again(); if (p.n[VISIBLE] || still) drawPart(p, f.focus == i && who == top() && !still); }
}
void Kit::usual(Kind k, int& w, int& h) { Part p; p.kind = k; size(p); w = p.n[WIDTH]; h = p.n[HEIGHT]; }

int Kit::rows(const Part& p) const { return std::max(1, (p.n[HEIGHT] - 4) / ROW); }
void Kit::list(Part& p, bool on) {
    int x, y;
    corner(p, x, y);
    const int w = p.n[WIDTH], h = p.n[HEIGHT], n = int(p.items.size()), r = rows(p);
    p.first = std::clamp(p.first, 0, std::max(0, n - r));
    fill(x, y, w, h, 0); frame(x, y, w, h, on ? 3 : 2); if (on) frame(x + 1, y + 1, w - 2, h - 2, 3);
    const int right = x + w - (n > r ? 12 : 4);
    for (int i = 0; i < r && p.first + i < n; i++) {
        const int k = p.first + i, yy = y + 2 + i * ROW;
        const bool it = k == p.n[INDEX];
        if (it && !on) fill(x + 3, yy, right - x - 4, ROW, 1);
        ui::text(x + 9, yy - 1, fitted(p.items[size_t(k)], right - x - 14), TEXT, p.n[ENABLED] ? 3 : 2);
        if (it && on) invert(x + 3, yy, right - x - 4, ROW);
    }
    if (n > r) { const int all = h - 8, t = std::max(12, all * r / n); fill(x + w - 8, y + 4 + (all - t) * p.first / std::max(1, n - r), 4, t, 2); }
}
void Kit::drawPart(Part& p, bool on) {
    int x, y;
    corner(p, x, y);
    const int w = p.n[WIDTH], h = p.n[HEIGHT], ink = p.n[ENABLED] ? 3 : 2;
    const Font& f = font(p.n[FONT], p.text);
    switch (p.kind) {
        case LABEL: {
            fill(x, y, w, h, 0);
            above = std::max(0, y - 2); below = std::min(H, y + h + 2);
            int yy = y;
            for (auto s : lines(p.text, w, f)) { const int at = p.n[ALIGN] == 1 ? (w - width(s, f)) / 2 : p.n[ALIGN] == 2 ? w - width(s, f) : 0; ui::text(x + std::max(0, at), yy, s, f, ink, x + w); yy += f.line; }
            above = 0; below = H;
            break;
        }
        case BUTTON: {
            const Font& g = p.n[IS_DEFAULT] && !p.n[FONT] ? BOLD : f;
            fill(x, y, w, h, 0); frame(x, y, w, h, ink); if (ink == 3) frame(x + 1, y + 1, w - 2, h - 2, 3);
            const std::string s = fitted(p.text, w - 10, g);
            ui::text(x + (w - width(s, g)) / 2, y + (h - g.line) / 2, s, g, ink);
            if (on != p.pressed) invert(x + 3, y + 3, w - 6, h - 6);
            break;
        }
        case EDIT:
            p.field.draw(x, y, w, on, "", h);
            if (!p.n[ENABLED]) { fill(x + 1, y + 1, w - 2, h - 2, 1); ui::text(x + 7, y + (h - 24) / 2, fitted(p.field.text, w - 14), TEXT, 2); }
            break;
        case MEMO: {
            fill(x, y, w, 3, 0); fill(x, y + h - 3, w, 3, 0); fill(x, y, 6, h, 0); fill(x + w - 6, y, 6, h, 0);
            frame(x, y, w, h, on ? 3 : 2); frame(x + 1, y + 1, w - 2, h - 2, on ? 3 : 0);
            p.editor->place(x + 6, y + 3, w - 12, h - 6);
            p.editor->draw(on);
            break;
        }
        case CHECKBOX: case RADIO: {
            const int b = y + (h - 16) / 2;
            fill(x, y, w, h, 0);
            if (p.kind == RADIO) { icon(x + 1, b + 1, ROUND, 14, ink); if (p.n[CHECKED]) { fill(x + 5, b + 5, 6, 6, ink); fill(x + 6, b + 4, 4, 8, ink); fill(x + 4, b + 6, 8, 4, ink); } }
            else { frame(x, b, 16, 16, ink); frame(x + 1, b + 1, 14, 14, ink); if (p.n[CHECKED]) for (int i = 0; i < 9; i++) { const int d = i < 3 ? i : 5 - i; fill(x + 3 + i, b + 7 + d, 2, 3, ink); } }
            const std::string s = fitted(p.text, w - 26, f);
            ui::text(x + 23, y + (h - f.line) / 2, s, f, ink);
            if (on) invert(x + 20, y + (h - 22) / 2, std::min(w - 20, width(s, f) + 6), 22);
            break;
        }
        case LIST: list(p, on); break;
        case COMBO:
            fill(x, y, w, h, 0); frame(x, y, w, h, on ? 3 : 2); if (on) frame(x + 1, y + 1, w - 2, h - 2, 3);
            ui::text(x + 8, y + (h - 24) / 2, fitted(p.n[INDEX] >= 0 && p.n[INDEX] < int(p.items.size()) ? p.items[size_t(p.n[INDEX])] : p.text, w - 34), TEXT, ink);
            fill(x + w - 24, y + 3, 1, h - 6, 2); arrow(x + w - 17, y + h / 2 - 2, true, ink);
            break;
        case PROGRESS: {
            const int all = std::max(1, p.n[MOST] - p.n[LEAST]), done = std::clamp(p.n[POSITION] - p.n[LEAST], 0, all);
            fill(x, y, w, h, 0); frame(x, y, w, h, 3); fill(x + 2, y + 2, int(int64_t(w - 4) * done / all), h - 4, 3);
            break;
        }
        case GROUP: {
            const int t = p.text.empty() ? 0 : 10;
            fill(x, y + t, w, 1, 2); fill(x, y + h - 1, w, 1, 2); fill(x, y + t, 1, h - t, 2); fill(x + w - 1, y + t, 1, h - t, 2);
            if (t) { const std::string s = fitted(p.text, w - 24, SMALL); fill(x + 8, y, width(s, SMALL) + 8, 20, 0); ui::text(x + 12, y, s, SMALL, ink); }
            break;
        }
        case PAINT: fill(x, y, w, h, 0); tell(int(&p - parts.data()) + 1, PAINTING); break;
        default: break;
    }
}

// ------------------------------------------------ what people do to them

bool Kit::canFocus(const Part& p) const { return p.n[VISIBLE] && p.n[ENABLED] && p.kind != FORM && p.kind != LABEL && p.kind != PROGRESS && p.kind != GROUP && p.kind != PAINT && p.kind != TIMER && p.kind != MENUITEM; }
void Kit::focusOn(int who) {
    Part* p = at(who);
    if (!p || !canFocus(*p)) return;
    Part& f = *at(p->form);
    if (f.focus == who) return;
    again(f.focus); again(who);
    f.focus = who;
}
void Kit::move(int by) {
    Part& f = *at(top());
    const int t = top(), n = f.parts, from = f.focus ? f.focus - t - 1 : by > 0 ? n - 1 : 0;
    for (int i = 1; i <= n; i++) { const int k = t + 1 + ((from + by * i) % n + n) % n; const Part& p = *at(k); if (canFocus(p) && !(p.kind == RADIO && !p.n[CHECKED] && at(f.focus) && at(f.focus)->kind == RADIO && at(f.focus)->n[GROUP_NUMBER] == p.n[GROUP_NUMBER])) { focusOn(k); return; } }
}
void Kit::press(int who) { if (Part* p = at(who); p && p->n[ENABLED] && p->n[VISIBLE]) tell(who, CLICKED); }
void Kit::turn(Part& p, int who) {
    if (p.kind == RADIO) {
        if (p.n[CHECKED]) return;
        setNumber(who, CHECKED, 1);
    } else p.n[CHECKED] = !p.n[CHECKED];
    p.dirty = true;
    tell(who, CLICKED); tell(who, CHANGED);
}
void Kit::show(Part& p, int i) { const int r = rows(p); if (i < p.first) p.first = i; else if (i >= p.first + r) p.first = i - r + 1; }
void Kit::choose(Part& p, int who, int i) {
    const int n = int(p.items.size());
    if (!n) return;
    i = std::clamp(i, 0, n - 1);
    if (p.kind == LIST) show(p, i);
    p.dirty = true;
    if (i == p.n[INDEX]) return;
    p.n[INDEX] = i;
    tell(who, CHANGED);
}

// A ComboBox's list, over whatever's there.
void Kit::open(int who) {
    Part& p = *at(who);
    const int n = int(p.items.size());
    if (!n) return;
    std::unique_ptr<uint8_t[]> kept(new (std::nothrow) uint8_t[hw::LINE * hw::HEIGHT]);
    if (!kept) return;
    draw();
    memcpy(kept.get(), hw::screen, hw::LINE * hw::HEIGHT);
    int x, y;
    corner(p, x, y);
    Part l;
    l.kind = LIST; l.form = p.form; l.items = p.items;
    size(l);
    l.n[INDEX] = std::max(0, p.n[INDEX]);
    const int under = H - (y + p.n[HEIGHT]) - 2, over = y - 2;
    int r = std::min(n, 9);
    const bool down = under >= r * ROW + 4 || under >= over;
    r = std::max(1, std::min(r, ((down ? under : over) - 4) / ROW));
    const int h = r * ROW + 4;
    l.n[LEFT] = p.n[LEFT]; l.n[WIDTH] = p.n[WIDTH]; l.n[HEIGHT] = h;
    l.n[TOP] = p.n[TOP] + (down ? p.n[HEIGHT] - 1 : 1 - h);
    const int ly = down ? y + p.n[HEIGHT] - 1 : y + 1 - h, w = p.n[WIDTH];
    l.first = std::max(0, l.n[INDEX] - r / 2);
    list(l, true);
    int done = -2;
    while (done == -2) {
        const Event e = wait();
        const int was = l.n[INDEX];
        int k = was;
        if (e.kind == Event::KEY) {
            if (e.key == ENTER || e.key == ' ') done = k;
            else if (e.key == ESC || e.key == TAB || isGo(e.key)) done = -1;
            else if (e.key == ui::UP) k--; else if (e.key == ui::DOWN) k++; else if (e.key == PAGEUP) k -= r; else if (e.key == PAGEDOWN) k += r; else if (e.key == HOME) k = 0; else if (e.key == END) k = n - 1;
            else for (int i = 1; i <= n; i++) if (const std::string& s = l.items[size_t((k + i) % n)]; !s.empty() && (s[0] | 32) == (e.key | 32)) { k = (k + i) % n; break; }
            if (isGo(e.key)) { key = e.key; }
        } else if (e.kind == Event::PEN || e.kind == Event::MOVE || e.kind == Event::UP) {
            const bool in = e.x >= x && e.x < x + w && e.y >= ly && e.y < ly + h;
            const int row = l.first + (e.y - ly - 2) / ROW;
            if (e.kind == Event::PEN && !in) done = -1;
            else if (n > r && e.x >= x + w - 14 && e.kind != Event::UP) { l.first = std::clamp((e.y - ly) * n / h - r / 2, 0, n - r); list(l, true); continue; }
            else if (in && row < n && row >= 0 && e.x < x + w - 14) { k = row; if (e.kind == Event::UP && held != who) done = k; }
            if (e.kind == Event::UP) held = 0;       // (letting go of what opened it isn't choosing)
        }
        k = std::clamp(k, 0, n - 1);
        if (k != was && done == -2) { l.n[INDEX] = k; show(l, k); list(l, true); }
    }
    memcpy(hw::screen, kept.get(), hw::LINE * hw::HEIGHT);
    held = 0;
    if (done >= 0) choose(p, who, done);
}

void Kit::menu() {
    const int t = top();
    std::vector<ui::Item> l;
    for (int i = t + 1; i <= t + at(t)->parts; i++) if (const Part& p = *at(i); p.kind == MENUITEM && p.n[VISIBLE] && p.n[ENABLED] && l.size() < 13) l.push_back({p.text.c_str(), i});
    if (l.empty()) l.push_back({"Close", -1});
    draw();
    const Event e = ui::menu(l.data(), int(l.size()));
    if (isGo(e.key)) { key = e.key; return; }
    if (e.key == -1) tell(t, CLOSING); else if (e.key) press(e.key);
}

void Kit::take(const Event& e) {
    if (shown.empty()) return;
    const int t = top();
    Part& form = *at(t);
    if (e.kind == Event::PEN || e.kind == Event::MOVE || e.kind == Event::UP) {
        if (e.kind == Event::PEN) {
            held = 0;
            for (int i = t + form.parts; i > t && !held; i--) {
                const Part& p = *at(i);
                if (!p.n[VISIBLE] || !p.n[ENABLED] || p.kind == LABEL || p.kind == GROUP || p.kind == PROGRESS || p.kind == TIMER || p.kind == MENUITEM) continue;
                int x, y;
                corner(p, x, y);
                const int spare = p.kind == PAINT ? 0 : 3;         // a pen isn't that exact
                if (e.x >= x - spare && e.x < x + p.n[WIDTH] + spare && e.y >= y - spare && e.y < y + p.n[HEIGHT] + spare) held = i;
            }
        }
        if (!held) return;
        const int who = held;
        Part& p = *at(who);
        int x, y;
        corner(p, x, y);
        const bool in = e.x >= x - 6 && e.x < x + p.n[WIDTH] + 6 && e.y >= y - 6 && e.y < y + p.n[HEIGHT] + 6;
        penX = e.x - x; penY = e.y - y;
        if (e.kind == Event::PEN) focusOn(who);
        if (e.kind == Event::UP) held = 0;
        switch (p.kind) {
            case BUTTON:
                if (e.kind == Event::UP) { if (p.pressed) { p.pressed = false; p.dirty = true; press(who); } }
                else if (p.pressed != in) { p.pressed = in; p.dirty = true; }
                break;
            case CHECKBOX: case RADIO: if (e.kind == Event::PEN) turn(p, who); break;
            case COMBO: if (e.kind == Event::PEN) { held = who; open(who); } break;
            case LIST: {
                const int n = int(p.items.size()), r = rows(p);
                if (n > r && penX >= p.n[WIDTH] - 16) { p.first = std::clamp(penY * n / std::max(1, p.n[HEIGHT]) - r / 2, 0, n - r); p.dirty = true; break; }
                const int k = p.first + (penY - 2) / ROW;
                if (e.kind == Event::UP || k >= n || penY < 0) break;
                if (e.kind == Event::PEN && k == p.n[INDEX]) tell(who, CHOSEN);
                else { if (e.kind == Event::PEN) tell(who, CLICKED); if (in) choose(p, who, k); }
                break;
            }
            case EDIT: {
                if (e.kind == Event::UP) break;
                size_t i = 0;
                while (i < p.field.text.size()) { size_t j = i; ui::next(p.field.text, j); if (width(std::string_view(p.field.text).substr(0, i)) + width(std::string_view(p.field.text).substr(i, j - i)) / 2 > penX - 7) break; i = j; }
                p.field.at = i; p.dirty = true;
                break;
            }
            case MEMO: p.editor->pen(e); p.dirty = true; break;
            case PAINT: tell(who, e.kind == Event::PEN ? DOWN : e.kind == Event::MOVE ? MOVED : UP); break;
            default: break;
        }
        return;
    }
    if (e.kind != Event::KEY || !e.key) return;
    if (e.key == DO_MENU) { menu(); return; }
    if (e.key >= DO_MENU && e.key != DO_CLIP) return;
    const int who = form.focus;
    Part* p = at(who);
    if (p && !canFocus(*p)) p = nullptr;
    // What it's typed into has first go.
    if (p && p->kind == EDIT) {
        const std::string was = p->field.text;
        Event k = e;
        if (k.key == DO_CLIP) k = clipMenu();
        if (k.key == ENTER || k.key == TAB || k.key == ESC || (k.ctrl && !strchr("cxv", k.key | 32))) {}
        else if (!p->n[READ_ONLY] || k.key >= ui::UP || k.ctrl) {
            if (p->n[NUMBERS] && !k.ctrl && k.key >= ' ' && k.key < ui::UP && !(k.key < 128 && digitOrSo(char(k.key)))) return;
            const bool used = p->field.key(k);
            if (p->n[READ_ONLY]) p->field.set(was);
            if (used) { p->dirty = true; if (p->field.text != was) tell(who, CHANGED); return; }
        }
    } else if (p && p->kind == MEMO) {
        if (e.key != TAB && e.key != ESC && !(e.ctrl && !strchr("cxva", e.key | 32))) {
            const std::string was = p->editor->text;
            if (p->editor->key(e)) { p->dirty = true; if (p->n[READ_ONLY] && p->editor->text != was) p->editor->set(was); else if (p->editor->text != was) tell(who, CHANGED); return; }
        }
    }
    if (e.ctrl) { for (int i = t + 1; i <= t + form.parts; i++) if (const Part& m = *at(i); m.kind == MENUITEM && m.key && m.key == (e.key | 32)) { press(i); return; } }
    if (p && p->kind == LIST) {
        const int n = int(p->items.size()), i = p->n[INDEX];
        switch (e.key) {
            case ui::UP: if (i > 0) { choose(*p, who, i - 1); return; } break;
            case ui::DOWN: if (i < n - 1) { choose(*p, who, i + 1); return; } break;
            case PAGEUP: choose(*p, who, i - rows(*p)); return;
            case PAGEDOWN: choose(*p, who, i + rows(*p)); return;
            case HOME: choose(*p, who, 0); return;
            case END: choose(*p, who, n - 1); return;
            case ENTER: case ' ': if (i >= 0) { tell(who, CHOSEN); return; } break;
            default: if (!e.ctrl && e.key > ' ' && e.key < ui::UP) for (int k = 1; k <= n; k++) if (const std::string& s = p->items[size_t((i + k + n) % n)]; !s.empty() && (s[0] | 32) == (e.key | 32)) { choose(*p, who, (i + k + n) % n); return; }
        }
    } else if (p && p->kind == COMBO) {
        if (e.key == ENTER || e.key == ' ') { open(who); return; }
        if (e.key == ui::LEFT || e.key == ui::RIGHT) { choose(*p, who, p->n[INDEX] + (e.key == ui::RIGHT ? 1 : -1)); return; }
    } else if (p && p->kind == BUTTON) { if (e.key == ENTER || e.key == ' ') { press(who); return; } }
    else if (p && (p->kind == CHECKBOX || p->kind == RADIO)) {
        if (e.key == ' ' || (e.key == ENTER && p->kind == CHECKBOX)) { turn(*p, who); return; }
        if (p->kind == RADIO && (e.key == ui::UP || e.key == ui::DOWN || e.key == ui::LEFT || e.key == ui::RIGHT)) {
            const int by = e.key == ui::DOWN || e.key == ui::RIGHT ? 1 : -1;
            for (int i = who + by; i > t && i <= t + form.parts; i += by) if (Part& q = *at(i); q.kind == RADIO && q.n[GROUP_NUMBER] == p->n[GROUP_NUMBER] && canFocus(q)) { focusOn(i); turn(q, i); return; }
        }
    }
    switch (e.key) {
        case TAB: move(e.shift ? -1 : 1); return;
        case ui::DOWN: case ui::RIGHT: if (p) { move(1); return; } break;
        case ui::UP: case ui::LEFT: if (p) { move(-1); return; } break;
        case ENTER: for (int i = t + 1; i <= t + form.parts; i++) if (at(i)->kind == BUTTON && at(i)->n[IS_DEFAULT]) { press(i); return; } if (p && p->kind == EDIT) { move(1); return; } break;
        case ESC: for (int i = t + 1; i <= t + form.parts; i++) if (at(i)->kind == BUTTON && at(i)->n[IS_CANCEL]) { press(i); return; } tell(t, CLOSING); return;
    }
    key = e.key;
    tell(t, KEYED);
}

bool Kit::wantsTime() const {
    if (shown.empty()) return false;
    const int t = top();
    for (int i = t + 1; i <= t + at(t)->parts; i++) if (const Part& p = *at(i); p.kind == TIMER && p.n[ENABLED] && int32_t(hw::ticks() - p.due) >= 0) return true;
    return false;
}
void Kit::tick() {
    if (shown.empty()) return;
    const int t = top();
    for (int i = t + 1; i <= t + at(t)->parts; i++) if (Part& p = *at(i); p.kind == TIMER && p.n[ENABLED] && int32_t(hw::ticks() - p.due) >= 0) { p.due = hw::ticks() + uint32_t(std::max(20, p.n[INTERVAL])) * (hw::TIMER / 1000); tell(i, TIMED); }
    // The clock, which is only drawn when it's different.
    if (const Now n = now(); whole(*at(t)) && n.minute != minute) {
        minute = n.minute;
        const char c[6] = {char('0' + n.hour / 10), char('0' + n.hour % 10), ':', char('0' + n.minute / 10), char('0' + n.minute % 10), 0};
        fill(W - 84, 0, 84, BAR - 1, 0); ui::text(W - 14 - width(c), 0, c); invert(W - 84, 0, 84, BAR - 1);
    }
}

// ------------------------------------------------ what programs do to them

std::string Kit::text(int who) const {
    const Part* p = at(who);
    if (!p) return "";
    if (p->kind == EDIT) return p->field.text;
    if (p->kind == MEMO) return p->editor->text;
    if ((p->kind == COMBO || p->kind == LIST) && p->n[INDEX] >= 0 && p->n[INDEX] < int(p->items.size())) return p->items[size_t(p->n[INDEX])];
    return p->text;
}
void Kit::setText(int who, const std::string& s) {
    Part* p = at(who);
    if (!p) return;
    if (text(who) == s) return;
    p->dirty = true;
    if (p->kind == EDIT) p->field.set(s);
    else if (p->kind == MEMO) { p->editor->set(s); p->editor->again(); }
    else if (p->kind == COMBO || p->kind == LIST) { p->n[INDEX] = -1; for (size_t i = 0; i < p->items.size(); i++) if (p->items[i] == s) { p->n[INDEX] = int(i); if (p->kind == LIST) show(*p, int(i)); break; } }
    else p->text = s;
}
int Kit::number(int who, int which) const {
    if (!who) return which == 1 ? key : which == 2 ? penX : which == 3 ? penY : 0;
    const Part* p = at(who);
    if (!p || which <= NONE || which >= NUMBERS_END) return 0;
    if (which == COUNT) { if (p->kind != MEMO) return int(p->items.size()); return p->editor->text.empty() ? 0 : int(std::count(p->editor->text.begin(), p->editor->text.end(), '\n')) + 1; }
    return p->n[which];
}
int Kit::numbered(const std::string& name) { const std::string l = low(name); if (l == "count") return COUNT; for (auto& k : KEYS) if (l == k.name) return k.n; return 0; }
bool Kit::place(int who, int& x, int& y, int& w, int& h) const { const Part* p = at(who); if (!p) return false; corner(*p, x, y); w = p->n[WIDTH]; h = p->n[HEIGHT]; return true; }
void Kit::setNumber(int who, int which, int v) {
    Part* p = at(who);
    if (!p || which <= NONE || which >= NUMBERS_END || which == COUNT || p->n[which] == v) return;
    if (which == INDEX) v = std::clamp(v, -1, int(p->items.size()) - 1);
    if (which == CHECKED && p->kind == RADIO && v) for (int i = p->form + 1; i <= p->form + at(p->form)->parts; i++) if (Part& q = *at(i); q.kind == RADIO && q.n[GROUP_NUMBER] == p->n[GROUP_NUMBER] && q.n[CHECKED]) { q.n[CHECKED] = 0; q.dirty = true; }
    p->n[which] = v;
    p->dirty = true;
    if (which == INDEX && p->kind == LIST && v >= 0) show(*p, v);
    if (which == SECRET) p->field.secret = v;
    if (which == INTERVAL || (which == ENABLED && p->kind == TIMER)) { p->due = hw::ticks() + uint32_t(std::max(20, p->n[INTERVAL])) * (hw::TIMER / 1000); p->dirty = false; }
    // These can leave something behind, so everything's drawn.
    if ((which >= LEFT && which <= HEIGHT) || (which == VISIBLE && !v)) at(p->form)->dirty = true;
    Part& f = *at(p->form);
    if (f.focus == who && !canFocus(*p)) { f.focus = 0; for (int i = p->form + 1; i <= p->form + f.parts; i++) if (canFocus(*at(i))) { f.focus = i; at(i)->dirty = true; break; } }
    else if (!f.focus && canFocus(*p)) f.focus = who;
}
void Kit::add(int who, const std::string& s, bool sameLine) {
    Part* p = at(who);
    if (!p) return;
    p->dirty = true;
    if (p->kind == MEMO) { std::string t = p->editor->text; if (!t.empty() && !sameLine) t += '\n'; p->editor->set(t + s); p->editor->again(); return; }
    if (sameLine && !p->items.empty()) p->items.back() += s; else if (p->items.size() < 5000) p->items.push_back(s);
}
void Kit::clear(int who) { if (Part* p = at(who)) { p->items.clear(); p->n[INDEX] = -1; p->first = 0; p->dirty = true; if (p->kind == MEMO) { p->editor->set(""); p->editor->again(); } } }
namespace { bool lineAt(const std::string& s, int i, size_t& a, size_t& b) { a = 0; while (i-- > 0) { a = s.find('\n', a); if (a == s.npos) return false; a++; } b = std::min(s.find('\n', a), s.size()); return true; } }
void Kit::remove(int who, int i) {
    Part* p = at(who);
    if (!p || i < 0) return;
    if (p->kind == MEMO) { size_t a, b; std::string t = p->editor->text; if (lineAt(t, i, a, b)) { t.erase(a, b - a + 1); p->editor->set(t); p->editor->again(); p->dirty = true; } return; }
    if (i >= int(p->items.size())) return;
    p->items.erase(p->items.begin() + i);
    if (p->n[INDEX] > i || p->n[INDEX] >= int(p->items.size())) p->n[INDEX]--;
    p->dirty = true;
}
std::string Kit::item(int who, int i) const {
    const Part* p = at(who);
    if (!p || i < 0) return "";
    if (p->kind == MEMO) { size_t a, b; return lineAt(p->editor->text, i, a, b) ? p->editor->text.substr(a, b - a) : ""; }
    return i < int(p->items.size()) ? p->items[size_t(i)] : "";
}
void Kit::setItem(int who, int i, const std::string& s) {
    Part* p = at(who);
    if (!p || i < 0) return;
    if (p->kind == MEMO) { size_t a, b; std::string t = p->editor->text; if (lineAt(t, i, a, b)) { t.replace(a, b - a, s); p->editor->set(t); p->editor->again(); p->dirty = true; } return; }
    if (i < int(p->items.size()) && p->items[size_t(i)] != s) { p->items[size_t(i)] = s; p->dirty = true; }
}
}
