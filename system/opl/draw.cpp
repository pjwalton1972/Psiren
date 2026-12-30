// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "draw.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace opl {
namespace {
const uint16_t WIDE_[32] = {0x20AC, 0, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0, 0x17E, 0x178};
}
uint32_t wide(uint8_t c) { return c < 32 ? c == 6 || c == 7 ? '\n' : c == 16 ? 0xA0 : '.' : c >= 128 && c < 160 && WIDE_[c - 128] ? WIDE_[c - 128] : c; }
std::string utf(const std::string& s) { std::string o; for (char c : s) o += ui::utf8(wide(uint8_t(c))); return o; }
std::string psion(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) { const uint32_t c = ui::next(s, i); int v = c < 256 ? int(c) : '?'; if (c >= 256) for (int k = 0; k < 32; k++) if (WIDE_[k] == c) v = 128 + k; o += char(v); }
    return o;
}

bool Bits::make(int wide, int tall) {
    w = std::max(wide, 1); h = std::max(tall, 1); row = (w + 3) / 4;
    if (w > 2048 || h > 2048 || row * h > 400000) { w = h = row = 0; return false; }
    d.assign(size_t(row * h), 0); return true;
}
void Bits::fill(int x, int y, int wide, int tall, int v) {
    if (x < 0) { wide += x; x = 0; }
    if (y < 0) { tall += y; y = 0; }
    wide = std::min(wide, w - x); tall = std::min(tall, h - y);
    if (wide <= 0 || tall <= 0) return;
    const int a = x / 4, e = (x + wide) / 4; const uint8_t p = uint8_t(v * 0x55), first = uint8_t(0xFF << (x & 3) * 2), last = uint8_t((1 << ((x + wide) & 3) * 2) - 1);
    for (uint8_t* q = d.data() + y * row; tall--; q += row) {
        if (a == e) { const uint8_t m = first & last; q[a] = uint8_t((q[a] & ~m) | (p & m)); continue; }
        q[a] = uint8_t((q[a] & ~first) | (p & first)); memset(q + a + 1, p, size_t(e - a - 1)); if (last) q[e] = uint8_t((q[e] & ~last) | (p & last));
    }
}
void Bits::invert(int x, int y, int wide, int tall) { for (int j = std::max(y, 0); j < std::min(y + tall, h); j++) for (int i = std::max(x, 0); i < std::min(x + wide, w); i++) d[size_t(j * row + i / 4)] ^= uint8_t(3 << (i & 3) * 2); }

void Drawings::begin() {
    for (auto& p : d) p.reset();
    order.clear(); sprites.clear(); sprites.emplace_back(); message.clear(); busy.clear(); cursor.window = 0;
    d[1] = std::make_unique<Drawable>(); d[1]->b.make(WIDE, TALL); d[1]->window = d[1]->visible = true; order.push_back(1); now = 1; dirtyAll();
}
int Drawings::make(int w, int h, bool window) {
    int id = 2; while (id <= MOST && d[id]) id++;
    if (id > MOST) return -117;
    auto p = std::make_unique<Drawable>();
    if (!p->b.make(w, h)) return -10;
    p->window = window; d[id] = std::move(p); if (window) order.insert(order.begin(), id);
    return now = id;
}
void Drawings::close(int id) {
    touchAll(id); order.erase(std::remove(order.begin(), order.end(), id), order.end()); d[id].reset();
    if (cursor.window == id) cursor.window = 0;
    for (Sprite& s : sprites) if (s.window == id) s = {};
    if (now == id) now = 1;
}
void Drawings::touch(int x, int y, int w, int h) {
    const Drawable& c = cur(); if (!c.window || !c.visible) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    w = std::min(w, c.b.w - x); h = std::min(h, c.b.h - y); if (w > 0 && h > 0) dirty.add(x + c.x, y + c.y, w, h);
}
void Drawings::touchAll(int id) { const Drawable* p = at(id); if (p && p->window) dirty.add(p->x - 2, p->y - 2, p->b.w + 4, p->b.h + 4); }
void Drawings::toFront(int id, int place) { auto i = std::find(order.begin(), order.end(), id); if (i == order.end()) return; order.erase(i); place = std::clamp(place - 1, 0, int(order.size())); order.insert(order.begin() + place, id); touchAll(id); }
int Drawings::windowAt(int x, int y) const { for (int id : order) { const Drawable& w = *d[id]; if (w.visible && x >= w.x && y >= w.y && x < w.x + w.b.w && y < w.y + w.b.h) return id; } return 0; }

void Drawings::dot(int x, int y, int mode) {
    Drawable& c = cur(); const int p = c.pen;
    if (p > 1) { const int k = p / 2; if (mode == 2) c.b.invert(x - k, y - k, p, p); else c.b.fill(x - k, y - k, p, p, mode ? c.paper : c.ink); return; }
    c.b.set(x, y, mode == 2 ? 3 - c.b.at(x, y) : mode ? c.paper : c.ink);
}
// The end isn't drawn, as OPL has it: and going straight along or down, it's the right or the bottom one that isn't, whichever way it goes. Going nowhere draws one dot.
void Drawings::line(int x0, int y0, int x1, int y1) {
    Drawable& c = cur(); const int p = c.pen + 1;
    touch(std::min(x0, x1) - p, std::min(y0, y1) - p, abs(x1 - x0) + p * 2 + 1, abs(y1 - y0) + p * 2 + 1);
    if (x0 == x1 && y0 == y1) { dot(x0, y0, c.gmode); return; }
    if ((x0 == x1 || y0 == y1) && c.pen == 1) { const int x = std::min(x0, x1), y = std::min(y0, y1), w = std::max(abs(x1 - x0), 1), h = std::max(abs(y1 - y0), 1); if (c.gmode == 2) c.b.invert(x, y, w, h); else c.b.fill(x, y, w, h, c.gmode ? c.paper : c.ink); return; }
    const int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    if (dx > 20000 || dy < -20000) return;
    for (int e = dx + dy; x0 != x1 || y0 != y1;) { dot(x0, y0, c.gmode); const int f = e * 2; if (f >= dy) { e += dy; x0 += sx; } if (f <= dx) { e += dx; y0 += sy; } }
}
void Drawings::box(int x, int y, int w, int h, int mode, int shade) { Drawable& c = cur(); if (mode == 2) c.b.invert(x, y, w, h); else c.b.fill(x, y, w, h, mode ? c.paper : shade); touch(x, y, w, h); }
void Drawings::frame(int x, int y, int w, int h) { const int m = cur().gmode, k = cur().ink; box(x, y, w, 1, m, k); box(x, y + h - 1, w, 1, m, k); box(x, y + 1, 1, h - 2, m, k); box(x + w - 1, y + 1, 1, h - 2, m, k); }
void Drawings::ellipse(int rx, int ry, bool filled) {
    Drawable& c = cur(); rx = abs(rx); ry = abs(ry); if (rx > 2000 || ry > 2000) return;
    int was = -1;
    for (int j = -ry; j <= ry; j++) {
        const int w = ry ? int(std::sqrt(1.0 - double(j) * j / (double(ry) * ry)) * rx + .5) : rx;
        if (filled) box(c.px - w, c.py + j, w * 2 + 1, 1, c.gmode, c.ink);
        else {
            const int in = j < ry ? int(std::sqrt(std::max(0.0, 1.0 - double(j + 1) * (j + 1) / (double(ry) * ry))) * rx + .5) : 0;
            const int least = j == -ry || j == ry ? 0 : std::min(w, (j < 0 ? was : in) + 1);
            for (int i = std::min(least, w); i <= w; i++) { dot(c.px + i, c.py + j, c.gmode); if (i) dot(c.px - i, c.py + j, c.gmode); }
        }
        was = w;
    }
    touch(c.px - rx - c.pen, c.py - ry - c.pen, rx * 2 + c.pen * 2 + 2, ry * 2 + c.pen * 2 + 2);
}
void Drawings::border(int type, int flags, int x, int y, int w, int h) {
    auto one = [&](int in, int tl, int br, bool round) {          // a line all round, one shade for the top and left and another for the rest
        const int X = x + in, Y = y + in, W = w - in * 2, H = h - in * 2; if (W < 1 || H < 1) return;
        const int r = round ? in ? 1 : 2 : 0;
        box(X + r, Y, W - r * 2, 1, 0, tl); box(X, Y + r, 1, H - r * 2, 0, tl); box(X + r, Y + H - 1, W - r * 2, 1, 0, br); box(X + W - 1, Y + r, 1, H - r * 2, 0, br);
        if (round && !in) for (int k = 0; k < 4; k++) { Drawable& c = cur(); c.b.set(k & 1 ? X + W - 2 : X + 1, k & 2 ? Y + H - 2 : Y + 1, k ? br : tl); }
    };
    if (type == 2) {
        const bool round = flags & 0x200; const int f = flags & 0xFF;
        if (f == 0x42 || f == 0x54) { one(0, 3, 3, round); one(1, 2, 0, false); if (f == 0x54) one(2, 1, 0, false); }          // pressed in
        else if (f == 0x84) { one(0, 3, 3, round); one(1, 0, 2, false); one(2, 0, 1, false); }          // standing out
        else if (f == 0x44 || f == 0x48) { one(0, 3, 3, round); one(1, 0, 2, false); }
        else if (f == 0x5C) { one(0, 2, 0, round); }
        else if (f == 0x9C) { one(0, 0, 2, round); }
        else if (f == 0x22) { one(0, 2, 2, round); one(1, 0, 0, false); }
        else one(0, 3, 3, round);
        return;
    }
    const bool round = flags & (type ? 0x200 : 0x200); int in = 0;
    if (flags & 0x100) in = 1;
    const int shadow = flags & 7;
    const int back = shadow == 1 ? 1 : shadow == 3 ? 2 : 0, gap = shadow == 2 || shadow == 4;          // how thick the shadow is, along the bottom and right
    if (gap) { const int k = shadow == 4 ? 2 : 1; box(x + in, y + h - in - k, w - in * 2, k, 1, 0); box(x + w - in - k, y + in, k, h - in * 2, 1, 0); w -= k; h -= k; }
    if (back) { box(x + in + back, y + h - in - back, w - in * 2 - back, back, 0, 3); box(x + w - in - back, y + in + back, back, h - in * 2 - back, 0, 3); w -= back; h -= back; }
    if (type || shadow || !(flags & 7)) one(in, 3, 3, round);
}
void Drawings::copy(const Bits& from, int sx, int sy, int w, int h, int x, int y, int mode, const Bits* mask) {
    if (sx < 0) { w += sx; x -= sx; sx = 0; }
    if (sy < 0) { h += sy; y -= sy; sy = 0; }
    Bits& o = cur().b; w = std::min({w, from.w - sx, o.w - x}); h = std::min({h, from.h - sy, o.h - y});
    if (x < 0) { w += x; sx -= x; x = 0; }
    if (y < 0) { h += y; sy -= y; y = 0; }
    if (w <= 0 || h <= 0) return;
    const bool self = &from == &o, up = self && y > sy, left = self && y == sy && x > sx;
    for (int k = 0; k < h; k++) {
        const int j = up ? h - 1 - k : k;
        if (mode == 3 && !mask && !((sx | x | w) & 3)) { memmove(&o.d[size_t((y + j) * o.row + x / 4)], &from.d[size_t((sy + j) * from.row + sx / 4)], size_t(w / 4)); continue; }
        for (int q = 0; q < w; q++) {
            const int i = left ? w - 1 - q : q, v = from.at(sx + i, sy + j);
            if (mask) { if (mask->at(sx + i, sy + j)) o.set(x + i, y + j, v); continue; }
            switch (mode) { case 3: o.set(x + i, y + j, v); break; case 0: if (v) o.set(x + i, y + j, v); break; case 1: if (v) o.set(x + i, y + j, 0); break; default: if (v) o.set(x + i, y + j, 3 - o.at(x + i, y + j)); }
        }
    }
    touch(x, y, w, h);
}
void Drawings::scroll(int dx, int dy, int x, int y, int w, int h) {
    Bits& b = cur().b; const int X = x, Y = y, W = w, H = h;
    // Only what stays inside moves, and what it leaves is paper.
    int sx = x, sy = y;
    if (dx < 0) { sx -= dx; w += dx; } else { x += dx; w -= dx; }
    if (dy < 0) { sy -= dy; h += dy; } else { y += dy; h -= dy; }
    if (w > 0 && h > 0) copy(b, sx, sy, w, h, x, y, 3); else w = h = 0;
    const int p = cur().paper;
    if (dy) b.fill(X, dy < 0 ? Y + h : Y, W, H - h, p);
    if (dx) b.fill(dx < 0 ? X + w : X, Y, W - w, H, p);
    touch(X, Y, W, H);
}

const Font& Drawings::face(uint32_t uid, int style) {
    struct Known { uint16_t from; uint8_t n, face, bold; uint8_t size[8]; };
    static const Known K[] = {{0x1EF, 3, 1, 1, {8, 11, 13}}, {0x1F2, 8, 1, 0, {8, 11, 13, 15, 18, 22, 27, 32}}, {0x1FA, 3, 2, 1, {8, 11, 13}}, {0x1FD, 8, 2, 0, {8, 11, 13, 15, 18, 22, 27, 32}},
        {0x25E, 3, 3, 1, {8, 11, 13}}, {0x261, 8, 3, 0, {8, 11, 13, 15, 18, 22, 27, 32}}, {0x25, 3, 1, 0, {13, 18, 24}}, {0x29, 2, 1, 0, {18, 18}}, {0x2B, 2, 1, 0, {9, 9}}, {0x30, 1, 1, 0, {8}}, {0xCD, 1, 1, 0, {15}}, {0xF5, 1, 1, 0, {11}}, {0x128, 1, 1, 0, {35}}};
    int f = 1, size = 15, bold = style & 1; const uint32_t k = uid & 0xFFF;
    if (uid >= 0x10000000) { for (const Known& n : K) if (k >= n.from && k < uint32_t(n.from + n.n)) { f = n.face; bold |= n.bold; size = n.size[k - n.from]; } }
    else if (uid >= 4 && uid <= 13) { static const uint8_t S[10][2] = {{3, 8}, {2, 8}, {2, 11}, {2, 13}, {2, 16}, {1, 8}, {1, 11}, {1, 13}, {1, 16}, {3, 8}}; f = S[uid - 4][0]; size = S[uid - 4][1]; }
    if (style & 16) f = 3;
    if (style & 8) size *= 2;
    return fonts(f, (bold ? 1 : 0) | (style & 32 ? 2 : 0), size);
}
void Drawings::sizes(uint32_t uid, int style, int& up, int& line) { const Font& f = face(uid, style); up = f.up; line = f.line; }
int Drawings::width(const std::string& s, uint32_t uid, int style) { const Font& f = face(uid, style); int w = 0; for (char c : s) w += ui::glyph(wide(uint8_t(c)), f).advance; return w; }
int Drawings::words(const std::string& s, int x, int y, int mode, uint32_t uid, int style, int shade, int paper) {
    const Font& f = face(uid, style); Bits& b = cur().b; const int from = x, w = width(s, uid, style);
    if (style & 4) { std::swap(shade, paper); if (mode == 0) mode = 3; }
    if (mode == 3) b.fill(x, y, w, f.line, paper);
    if (mode == 1) shade = paper;
    for (char c : s) {
        const Glyph& g = ui::glyph(wide(uint8_t(c)), f); if (f.wanted) f.wanted(f, g);
        const uint8_t* p = f.bits + g.at; const int row = (g.width + 3) / 4;
        if (x + g.left + g.width > 0 && x + g.left < b.w) for (int j = 0; j < g.height; j++) {
            const int Y = y + g.top + j; if (Y < 0 || Y >= b.h) { p += row; continue; }
            for (int i = 0; i < g.width; i++) {
                const int v = p[i / 4] >> (i & 3) * 2 & 3; if (!v) continue;
                const int X = x + g.left + i;
                if (mode == 2) { if (v > 1) b.set(X, Y, 3 - b.at(X, Y)); } else if (v == 3) b.set(X, Y, shade); else { const int under = b.at(X, Y); b.set(X, Y, (under * (3 - v) + shade * v + (shade > under ? 1 : 2)) / 3); }
            }
            p += row;
        }
        x += g.advance;
    }
    if (style & 2) { if (mode == 2) b.invert(from, y + f.up + 1, w, 1); else b.fill(from, y + f.up + 1, w, 1, shade); }
    touch(from - 2, y, w + 4, f.line);
    return w;
}
void Drawings::button(const std::string& s, int w, int h, int state, int bitmap, int mask, int layout) {
    Drawable& c = cur(); const int x = c.px, y = c.py;
    if (state == 0) { border(2, 0x84, x, y, w, h); box(x + 3, y + 3, w - 6, h - 6, 0, 1); }
    else if (state == 1) { border(2, 0x42, x, y, w, h); box(x + 2, y + 2, w - 4, h - 4, 0, 0); }
    else { border(2, 0x54, x, y, w, h); box(x + 3, y + 3, w - 5, h - 5, 0, 1); }
    std::vector<std::string> l(1); for (char ch : s) if (ch == '\n' || ch == 6 || ch == 7) l.emplace_back(); else l.back() += ch;
    int up, line; sizes(c.font, c.style, up, line);
    int tw = 0; for (auto& t : l) tw = std::max(tw, width(t, c.font, c.style));
    const Drawable* p = at(bitmap); const Drawable* m = at(mask);
    const int pos = p ? layout & 15 : 2, in = std::min(state, 1), th = line * int(l.size());          // where the words are: 0 right, 1 bottom, 2 top, 3 left
    int tx = x + 4 + in, ty = y + (h - th) / 2 + in; bool middle = pos == 1 || pos == 2;
    if (p) {
        const int pw = p->b.w, ph = p->b.h; int X = tx, Y = y + (h - ph) / 2 + in;
        if (middle) { X = x + (w - pw) / 2 + in; Y = pos == 1 ? y + (h - ph - th) / 2 + in : y + (h - ph - th) / 2 + th + in; ty = pos == 1 ? Y + ph : Y - th; }
        else if (pos == 3) X = x + w - pw - 4 + in; else tx += pw + 1;
        copy(p->b, 0, 0, pw, ph, X, Y, m ? 3 : 0, m ? &m->b : nullptr);
    }
    for (auto& t : l) { words(t, middle ? x + in + (w - width(t, c.font, c.style)) / 2 : tx, ty, 0, c.font, c.style, 3, 0); ty += line; }
}

void Drawings::moveCursor(int window, int x, int y, int w, int h) {
    auto was = [&] { if (const Drawable* p = at(cursor.window)) dirty.add(p->x + cursor.x, p->y + cursor.y, cursor.w, cursor.h); };
    was(); cursor.window = window; cursor.x = x; cursor.y = y; cursor.w = w; cursor.h = h; cursor.lit = true; was();
}
bool Drawings::moving() const { for (const Sprite& s : sprites) if (s.drawn && s.frames.size() > 1) return true; return false; }
void Drawings::noteAt(int w, int corner, int& x, int& y) { x = corner & 2 ? WIDE - w - 2 : 2; y = corner & 1 ? TALL - 22 : 2; }
void Drawings::note(const std::string& s, int corner) {
    const Font& f = fonts(1, 1, 13); int w = 12; for (char c : s) w += ui::glyph(wide(uint8_t(c)), f).advance;
    int x, y; noteAt(w, corner, x, y);
    auto t = std::make_unique<Drawable>(); std::swap(t, d[0]); d[0] = std::make_unique<Drawable>(); d[0]->b.make(w, 20); const int was = now; now = 0;
    d[0]->b.fill(0, 0, w, 20, 3); words(s, 6, (20 - f.line) / 2, 0, 0x100001F1, 1, 0, 3);
    const Bits& b = d[0]->b;
    for (int j = 0; j < 20; j++) for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < WIDE) { uint8_t& o = behind[size_t((y + j) * ROW + (x + i) / 4)]; const int k = ((x + i) & 3) * 2; o = uint8_t((o & ~(3 << k)) | b.at(i, j) << k); }
    now = was; d[0].reset();
}
Rect Drawings::show(uint8_t* screen, uint32_t ms) {
    if (!message.empty() && int32_t(ms - messageUntil) >= 0) { message.clear(); dirty.add(0, 0, WIDE, 24); dirty.add(0, TALL - 24, WIDE, 24); }
    for (Sprite& s : sprites) if (s.drawn && s.frames.size() > 1 && ms - s.since >= s.frames[s.on].ms) { s.on = (s.on + 1) % s.frames.size(); s.since = ms; if (const Drawable* w = at(s.window)) for (const Frame& f : s.frames) if (const Drawable* p = at(f.bitmap)) dirty.add(w->x + s.x + f.dx, w->y + s.y + f.dy, p->b.w, p->b.h); }
    const bool over = !message.empty() || (!busy.empty() && ms - busyFrom < 0x80000000u);
    if (over && dirty.any()) { dirty.add(0, 0, WIDE, 24); dirty.add(0, TALL - 24, WIDE, 24); }
    if (!dirty.any()) return {};
    behind.resize(size_t(ROW * TALL));
    Rect r = dirty; dirty = {}; r.x0 = std::max(r.x0, 0) & ~3; r.y0 = std::max(r.y0, 0); r.x1 = std::min((r.x1 + 3) & ~3, WIDE); r.y1 = std::min(r.y1, TALL); if (!r.any()) return {};
    for (int y = r.y0; y < r.y1; y++) memset(&behind[size_t(y * ROW + r.x0 / 4)], 0, size_t((r.x1 - r.x0) / 4));
    auto put = [&](int x, int y, int v) { if (x < r.x0 || y < r.y0 || x >= r.x1 || y >= r.y1) return; uint8_t& o = behind[size_t(y * ROW + x / 4)]; const int k = (x & 3) * 2; o = uint8_t((o & ~(3 << k)) | v << k); };
    for (size_t k = order.size(); k--;) {
        const Drawable& w = *d[order[k]]; if (!w.visible) continue;
        const int x0 = std::max(r.x0, w.x), x1 = std::min(r.x1, w.x + w.b.w), y0 = std::max(r.y0, w.y), y1 = std::min(r.y1, w.y + w.b.h);
        if (x1 > x0 && y1 > y0) for (int y = y0; y < y1; y++) {
            const uint8_t* s = &w.b.d[size_t((y - w.y) * w.b.row)]; uint8_t* o = &behind[size_t(y * ROW)]; int x = x0;
            const int by = ((x0 - w.x) & 3) * 2;          // whole bytes where it can be
            while (x < x1 && (x & 3)) { put(x, y, s[(x - w.x) / 4] >> ((x - w.x) & 3) * 2 & 3); x++; }
            const int shift = ((x - w.x) & 3) * 2; (void)by;
            for (; x + 4 <= x1; x += 4) { const int i = (x - w.x) / 4; o[x / 4] = shift ? uint8_t(s[i] >> shift | (i + 1 < w.b.row ? s[i + 1] << (8 - shift) : 0)) : s[i]; }
            for (; x < x1; x++) put(x, y, s[(x - w.x) / 4] >> ((x - w.x) & 3) * 2 & 3);
        }
        for (const Sprite& s : sprites) if (s.drawn && s.window == order[k] && s.on < s.frames.size()) {
            const Frame& f = s.frames[s.on]; const Drawable *p = at(f.bitmap), *m = at(f.mask); if (!p) continue;
            for (int j = 0; j < p->b.h; j++) for (int i = 0; i < p->b.w; i++) { const int X = s.x + f.dx + i, Y = s.y + f.dy + j; if (X < 0 || Y < 0 || X >= w.b.w || Y >= w.b.h || (m && !(m->b.at(i, j) != 0) != f.other)) continue; put(X + w.x, Y + w.y, p->b.at(i, j)); }
        }
        if (cursor.window == order[k] && cursor.lit) for (int j = 0; j < cursor.h; j++) for (int i = 0; i < cursor.w; i++) { const int X = w.x + cursor.x + i, Y = w.y + cursor.y + j; if (X >= r.x0 && Y >= r.y0 && X < r.x1 && Y < r.y1) put(X, Y, 3 - (behind[size_t(Y * ROW + X / 4)] >> (X & 3) * 2 & 3)); }
    }
    if (!busy.empty() && ms - busyFrom < 0x80000000u) note(busy, busyAt);
    if (!message.empty()) note(message, messageAt);
    for (int y = r.y0; y < r.y1; y++) memcpy(screen + y * ROW + r.x0 / 4, &behind[size_t(y * ROW + r.x0 / 4)], size_t((r.x1 - r.x0) / 4));
    return r;
}

// ---- .MBM files
namespace {
uint32_t u4(const std::string& s, size_t i) { return i + 4 <= s.size() ? uint32_t(uint8_t(s[i]) | uint8_t(s[i + 1]) << 8 | uint8_t(s[i + 2]) << 16) | uint32_t(uint8_t(s[i + 3])) << 24 : 0; }
int shadeOf(int r, int g, int b) { return 3 - (r * 77 + g * 151 + b * 28 + 128 * 85) / 21760; }
int colour(int bpp, bool colours, int v) {
    switch (bpp) {
    case 1: return v ? 0 : 3;
    case 2: return 3 - v;
    case 4: { if (!colours) return 3 - v / 4; static const uint8_t C[16] = {3, 2, 3, 2, 3, 2, 0, 1, 2, 3, 1, 3, 3, 3, 1, 0}; return C[v]; }
    case 8: { if (!colours) return 3 - v / 64; if (v >= 108 && v < 148) { static const uint8_t G[10] = {0x11, 0x22, 0x44, 0x55, 0x77, 0x88, 0xAA, 0xBB, 0xDD, 0xEE}; const int k = v - 108; const int l = G[k % 10]; return k < 10 ? shadeOf(l, l, l) : k < 20 ? shadeOf(l, 0, 0) : k < 30 ? shadeOf(0, l, 0) : shadeOf(0, 0, l); } if (v >= 148) v -= 40; return shadeOf(v % 6 * 51, v / 6 % 6 * 51, v / 36 * 51); }
    case 12: return shadeOf((v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17);
    case 16: return shadeOf((v >> 11 & 31) * 255 / 31, (v >> 5 & 63) * 255 / 63, (v & 31) * 255 / 31);
    default: return shadeOf(v >> 16 & 255, v >> 8 & 255, v & 255);
    }
}
}
bool bitmap(const std::string& f, size_t at, Bits& b, size_t* next) {
    const uint32_t len = u4(f, at), head = u4(f, at + 4), w = u4(f, at + 8), h = u4(f, at + 12), bpp = u4(f, at + 24), col = u4(f, at + 28), pal = u4(f, at + 32), how = u4(f, at + 36);
    if (len < 40 || head < 40 || at + 40 > f.size() || !w || !h || w > 2048 || h > 2048 || !bpp || bpp > 24 || how > 4 || !b.make(int(w), int(h))) return false;
    if (next) *next = at + len;
    size_t p = at + head + pal * 4; const size_t end = std::min(f.size(), at + size_t(len)), row = bpp == 24 ? (w * 3 + 3) / 4 * 4 : bpp == 12 ? (w * 2 + 3) / 4 * 4 : (w * bpp + 31) / 32 * 4;
    std::vector<uint8_t> line(row); size_t x = 0, y = 0;
    auto done = [&] {
        for (size_t i = 0; i < w; i++) { int v; if (bpp == 24) v = line[i * 3 + 2] << 16 | line[i * 3 + 1] << 8 | line[i * 3]; else if (bpp >= 12) v = line[i * 2] | line[i * 2 + 1] << 8; else if (bpp == 8) v = line[i]; else v = line[i * bpp / 8] >> (i * bpp & 7) & ((1 << bpp) - 1); if (const int s = colour(int(bpp), col, v)) b.set(int(i), int(y), s); }
        x = 0; y++;
    };
    auto out = [&](uint8_t v) { if (y < h) { line[x++] = v; if (x == row) done(); } };
    if (!how) { while (p < end && y < h) out(uint8_t(f[p++])); return true; }
    const size_t z = how == 1 ? 1 : how == 4 ? 3 : 2;
    while (p < end && y < h) {
        if (how == 2) { const int v = uint8_t(f[p]) | (p + 1 < end ? uint8_t(f[p + 1]) : 0) << 8; p += 2; for (int n = (v >> 12) + 1; n--;) { out(uint8_t(v)); out(uint8_t(v >> 8 & 15)); } continue; }
        const int n = uint8_t(f[p++]);
        if (n < 128) { for (int k = 0; k <= n; k++) for (size_t j = 0; j < z; j++) out(p + j < end ? uint8_t(f[p + j]) : 0); p += z; }
        else for (size_t k = size_t(256 - n) * z; k-- && p < end;) out(uint8_t(f[p++]));
    }
    return true;
}
bool picture(const std::string& f, int n, Bits& b, bool mask) {
    if (n < 0 || u4(f, 0) != 0x10000037) return false;
    const size_t t = u4(f, 16);
    if (u4(f, 4) == 0x1000006A || u4(f, 4) == 0x10000038) {          // .AIF: names, and then each icon with its mask straight after it
        if (t >= f.size()) return false;
        const size_t c = uint8_t(f[t]) / 2, q = t + 1 + c * 6; if (q >= f.size() || n >= uint8_t(f[q]) / 2) return false;
        size_t next = 0; return bitmap(f, u4(f, q + 1 + size_t(n) * 6), b, &next) && (!mask || bitmap(f, next, b));
    }
    return !mask && uint32_t(n) < u4(f, t) && bitmap(f, u4(f, t + 4 + size_t(n) * 4), b);
}
// Whether the three things that say what a file is go together.
uint32_t uidCheck(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t w[3] = {a, b, c}; uint8_t d[12]; memcpy(d, w, 12);
    auto crc = [&](int from) { uint32_t r = 0; for (int i = from; i < 12; i += 2) { r ^= uint32_t(d[i]) << 8; for (int k = 0; k < 8; k++) r = r & 0x8000 ? r << 1 ^ 0x1021 : r << 1; r &= 0xFFFF; } return r; };
    return crc(1) << 16 | crc(0);
}
std::string saved(const Bits& b) {
    std::string o; auto L = [&](uint32_t v) { for (int i = 0; i < 4; i++) o += char(v >> i * 8); };
    const int row = (b.w * 2 + 31) / 32 * 4;
    L(0x10000037); L(0x10000042); L(0); L(uidCheck(0x10000037, 0x10000042, 0)); L(uint32_t(20 + 40 + row * b.h));
    L(uint32_t(40 + row * b.h)); L(40); L(uint32_t(b.w)); L(uint32_t(b.h)); L(uint32_t(b.w * 15)); L(uint32_t(b.h * 15)); L(2); L(0); L(0); L(0);
    for (int y = 0; y < b.h; y++) for (int i = 0; i < row; i++) o += char(i < b.row ? ~b.d[size_t(y * b.row + i)] : 0xFF);
    L(1); L(20); return o;
}
}
