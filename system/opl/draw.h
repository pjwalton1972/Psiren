// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// OPL's windows and bitmaps: drawing in them, and putting them together on the screen. Shades are 0 (none) to 3 (black), two bits a dot.
#pragma once
#include "../ui.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace opl {
constexpr int WIDE = 640, TALL = 240, ROW = WIDE / 4;
struct Bits {
    int w = 0, h = 0, row = 0;
    std::vector<uint8_t> d;
    bool make(int wide, int tall);
    int at(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0 : d[size_t(y * row + x / 4)] >> (x & 3) * 2 & 3; }
    void set(int x, int y, int v) { if (x < 0 || y < 0 || x >= w || y >= h) return; uint8_t& b = d[size_t(y * row + x / 4)]; const int s = (x & 3) * 2; b = uint8_t((b & ~(3 << s)) | v << s); }
    void fill(int x, int y, int wide, int tall, int v);
    void invert(int x, int y, int wide, int tall);
};
struct Rect { int x0 = 9999, y0 = 9999, x1 = 0, y1 = 0; bool any() const { return x1 > x0 && y1 > y0; } void add(int x, int y, int w, int h) { if (w <= 0 || h <= 0) return; x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x + w); y1 = std::max(y1, y + h); } };
struct Drawable {
    Bits b;
    bool window = false, visible = false;
    int x = 0, y = 0;                                // where it is on the screen
    int px = 0, py = 0, ink = 3, paper = 0, style = 0, gmode = 0, tmode = 0, pen = 1, colours = 0;
    uint32_t font = 0x9A;
    int clock = 0, clockX = 0, clockY = 0, clockWas = -1;          // a clock that's drawn in it, and which minute it says
    int filter = 0;                                  // what the pen does that it isn't told
};
struct Frame { int bitmap, mask; bool other; int dx, dy; uint32_t ms; };
struct Sprite { bool there = false, drawn = false; int window = 1, x = 0, y = 0; std::vector<Frame> frames; size_t on = 0; uint32_t since = 0; };

class Drawings {
public:
    using Fonts = const Font& (*)(int face, int style, int pixels);
    static constexpr int MOST = 64;
    Fonts fonts = nullptr;
    std::unique_ptr<Drawable> d[MOST + 1];           // from 1. 1's the first window, where PRINT goes
    std::vector<int> order;                          // windows, the front one first
    std::vector<Sprite> sprites;                     // from 1
    int now = 1;

    void begin();
    Drawable* at(int id) { return id >= 1 && id <= MOST ? d[id].get() : nullptr; }
    Drawable& cur() { return *d[now]; }
    int make(int w, int h, bool window);             // its number, or an error
    void close(int id);
    void touch(int x, int y, int w, int h);          // that much of the one that's being drawn in has changed
    void touchAll(int id);                           // and where it is on the screen
    void toFront(int id, int place);
    int windowAt(int x, int y) const;

    void dot(int x, int y, int mode);
    void line(int x0, int y0, int x1, int y1);
    void box(int x, int y, int w, int h, int mode, int shade);          // filled
    void frame(int x, int y, int w, int h);
    void ellipse(int rx, int ry, bool filled);
    void border(int type, int flags, int x, int y, int w, int h);
    void copy(const Bits& from, int sx, int sy, int w, int h, int x, int y, int mode, const Bits* mask = nullptr);
    void scroll(int dx, int dy, int x, int y, int w, int h);
    // y's the top of the letters.
    int words(const std::string& s, int x, int y, int mode, uint32_t font, int style, int shade, int paper);
    int width(const std::string& s, uint32_t font, int style);
    void sizes(uint32_t font, int style, int& up, int& line);
    void button(const std::string& s, int w, int h, int state, int bitmap, int mask, int layout);

    // Puts whatever's different on the screen, which is ROW bytes to a row, and says where.
    Rect show(uint8_t* screen, uint32_t ms);
    bool changed() const { return dirty.any(); }
    bool moving() const;                             // is there a sprite that changes by itself?
    void dirtyAll() { dirty.add(0, 0, WIDE, TALL); }

    // What's over everything.
    std::string message, busy; int messageAt = 3, busyAt = 0; uint32_t messageUntil = 0, busyFrom = 0;
    struct { int window = 0, x = 0, y = 0, w = 0, h = 0; bool lit = true; } cursor;
    void moveCursor(int window, int x, int y, int w, int h);

private:
    Rect dirty;
    std::vector<uint8_t> behind;
    void note(const std::string& s, int corner);
    static void noteAt(int w, int corner, int& x, int& y);
    const Font& face(uint32_t uid, int style);
};
uint32_t wide(uint8_t c);                            // which character one of the Psion's is
std::string utf(const std::string& s);
std::string psion(const std::string& utf8);          // and back again

// The nth picture in an .MBM or an .AIF. mask: its mask instead, from an .AIF.
bool picture(const std::string& file, int n, Bits& b, bool mask = false);
bool bitmap(const std::string& file, size_t at, Bits& b, size_t* next = nullptr);          // one picture's worth, that starts there
std::string saved(const Bits& b);                    // an .MBM
}
