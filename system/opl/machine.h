// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Runs OPL programs: an .OPO, made here or on any Series 5. What each code does was checked against OpoLua
// (https://github.com/inseven/opolua), copyright (c) 2021-2026 Jason Morley and Tom Sutcliffe, MIT licence.
#pragma once
#include "base.h"
#include "draw.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace opl {
struct Input { enum Kind { NOTHING, KEY, DOWN, MOVE, UP, WOKE, STOP } kind = NOTHING; int key = 0, scan = 0, mods = 0, x = 0, y = 0; bool again = false; };          // key: as GETEVENT32 has it. mods: 2 Shift, 4 Ctrl, 16 Caps Lock, 32 Fn
struct Time { int year, month, day, hour, minute, second, weekday; };          // weekday: 0 Monday
struct Found { std::string name; uint32_t size = 0; bool folder = false; };
struct MenuItem { std::string text; int key = 0; std::vector<MenuItem> more; };          // key: with what's added to it for a line, a tick and so on
struct Dialog {
    enum Kind { TEXT, CHOICE, LONG, FLOAT, TIME, DATE, EDIT, SECRET, FILE, CHECK, MANY, LINE };
    struct Item { Kind kind = TEXT; std::string prompt, text; int flags = 0, most = 0, lines = 0; double n = 0, least = 0, top = 0; std::vector<std::string> names; bool going = false; uint32_t at = 0, room = 0; };
    std::string title; int flags = 0, x = 0, y = 0; std::vector<Item> items; std::vector<std::pair<std::string, int>> buttons;
};
// What's outside it all. Paths are from the top of the card, with / between folders. Words are in the Psion's own letters (code page 1252).
struct Host {
    virtual ~Host() = default;
    virtual uint8_t* screen() = 0;                   // ROW bytes to a row, two bits a dot
    virtual void shown(const Rect&) {}
    virtual const Font& font(int face, int style, int pixels) = 0;
    virtual bool wait(Input& in, int ms) = 0;        // false if nothing's happened by then. ms below 0: for ever
    virtual uint32_t ms() = 0;
    virtual Time now() = 0;
    virtual void beep(int hertz, int ms) = 0;
    virtual bool read(const std::string& path, std::string& d) = 0;
    virtual bool write(const std::string& path, const std::string& d) = 0;
    virtual bool remove(const std::string& path) = 0;
    virtual bool rename(const std::string& from, const std::string& to) = 0;
    virtual bool folder(const std::string& path, bool make) = 0;
    virtual bool list(const std::string& folder, std::vector<Found>& l) = 0;
    virtual uint32_t freeKB() { return 16384; }
    virtual int dialog(Dialog& d) = 0;               // the key of the button that was pressed, or 0. Leaves what was chosen in d
    virtual int menu(const std::vector<MenuItem>& cards, int& on) = 0;       // the key of what's chosen, or 0. on: the card and the choice, as card * 256 + choice
    virtual int popup(int x, int y, int corner, const std::vector<MenuItem>& items) = 0;
    virtual void off() {}
    virtual void said(const char*, size_t) {}        // what PRINT writes
};
struct Ending { bool stopped = false; int error = 0; std::string why, procedure, file; int line = 0; };          // line: where the procedure begins
const char* meaning(int error);
bool included(const std::string& name, std::string& text);          // const.oph, system.oxh and so on: name's in small letters

class Machine {
public:
    Machine(Host& h, uint32_t memory);
    // path: where it is, which is also where its files are.
    Ending run(const std::string& path, const std::string& opo, const std::string& document = "");
    static bool check(const std::string& opo);       // is it a program for a Series 5?

private:
    struct Global { std::string name; int type; uint32_t at; };
    struct Proc;
    struct Sub { std::string name; int count; uint32_t at; Proc* to = nullptr; int when = -1; };
    struct Module;
    struct Proc { std::string name; Module* in; uint32_t head, code = 0, size = 0, data = 0, table = 0; int line = 0; bool ready = false; std::vector<uint8_t> takes; std::vector<Global> globals, others; std::vector<Sub> subs; std::vector<std::pair<uint32_t, int>> words, arrays; };
    struct Opx { std::string name; uint32_t uid; };
    struct Module { std::string path, d, source; std::vector<std::unique_ptr<Proc>> procs; std::vector<Opx> opxs; };
    struct Frame_ { Proc* p; uint32_t at, end, ip; int trap; int sp, tp; size_t outer; };
    union V { struct { int32_t i, more; }; double d; };
    enum Asked { EVENT, KEYS, TIMER, SOUND };
    struct Request { Asked what; uint32_t stat, out, due; int handle; };
    struct Open { bool timer = false, words = false, changes = false, dirty = false; std::string path, d; size_t at = 0; };

    Host& host; Drawings g;
    std::vector<uint8_t> m; uint32_t top = 16, heap;                 // memory: frames from the bottom, and what ALLOC gives from heap up
    std::vector<V> s; std::vector<char> text; int sp = 0, tp = 0;    // what's being worked out
    std::vector<Frame_> frames; std::vector<uint32_t> outer; std::vector<std::unique_ptr<Module>> modules; int generation = 0;
    const uint8_t* c = nullptr; uint32_t ip = 0, size = 0;           // the code that's going
    int err = 0, last = 0; bool trap = false, over = false; std::string lastWhere;
    std::string folder, program, document, dirWas; std::vector<std::string> dir; size_t dirAt = 0;
    std::vector<Input> inputs; std::vector<Request> asked; int signals = 0, penWindow = 0, mods = 0; uint32_t shownAt = 0; bool update = true;
    std::map<int, Open> files; std::unique_ptr<View> views[26]; int base = 0;
    std::vector<MenuItem> cards, cascades; std::unique_ptr<Dialog> box_;
    struct { int x = 0, y = 0, w = 80, h = 16, cx = 0, cy = 0, cw = 8, ch = 15, style = 0; uint32_t font = 0x10000262; bool cursor = false; } con;
    std::vector<Time> dates; std::vector<bool> dateThere; uint32_t seed = 1; int sprite = 0, printer = 0;

    // Memory
    bool ok(uint32_t a, uint32_t n) { if (a >= 16 && a < m.size() && n <= m.size() - a) return true; fail(-7); return false; }
    int rd2(uint32_t a) { return ok(a, 2) ? int16_t(m[a] | m[a + 1] << 8) : 0; }
    int32_t rd4(uint32_t a) { return ok(a, 4) ? int32_t(uint32_t(m[a] | m[a + 1] << 8 | m[a + 2] << 16) | uint32_t(m[a + 3]) << 24) : 0; }
    double rd8(uint32_t a);
    void wr2(uint32_t a, int v) { if (ok(a, 2)) { m[a] = uint8_t(v); m[a + 1] = uint8_t(v >> 8); } }
    void wr4(uint32_t a, int32_t v) { if (ok(a, 4)) for (int i = 0; i < 4; i++) m[a + uint32_t(i)] = uint8_t(uint32_t(v) >> i * 8); }
    void wr8(uint32_t a, double d);
    uint32_t alloc(uint32_t was, uint32_t n);
    uint32_t allocated(uint32_t a) { return uint32_t(rd4(a - 4)) & ~1u; }
    // The stack
    [[gnu::always_inline]] void push(int32_t i) { if (sp < int(s.size())) { s[size_t(sp)].i = i; s[size_t(sp++)].more = 0; } else fail(-10); }
    [[gnu::always_inline]] void pushF(double d) { if (sp < int(s.size())) s[size_t(sp++)].d = d; else fail(-10); }
    void pushS(const char* p, size_t n);
    void pushS(const std::string& x) { pushS(x.data(), x.size()); }
    void ref(uint32_t a, int most) { push(int32_t(a)); s[size_t(sp - 1)].more = most; }
    [[gnu::always_inline]] int32_t pop() { return sp > 0 ? s[size_t(--sp)].i : (fail(-10), 0); }
    int pop2() { return int16_t(pop()); }
    double popF() { return sp > 0 ? s[size_t(--sp)].d : (fail(-10), 0.0); }
    std::string popS();
    void pushSubstring(size_t from, size_t n);       // of the words on top
    V popV() { V v{}; return sp > 0 ? s[size_t(--sp)] : v; }

    void fail(int e) { if (!err) err = e; }
    [[gnu::always_inline]] int b1() { return ip < size ? c[ip++] : (fail(-96), 0); }
    [[gnu::always_inline]] int b2() { const int v = b1(); return v | b1() << 8; }
    std::string codeS() { std::string x; for (int n = b1(); n-- && !err;) x += char(b1()); return x; }

    int load(const std::string& path, const std::string& opo, Module*& out);
    void ready(Proc& p);
    Proc* findProc(const std::string& name);
    void call(Proc* p, int count);
    void leave(int type);
    void store(const V& to, int type);
    void fetch(uint32_t a, int type);
    uint32_t indirect(int at);
    bool caught();
    void step();
    void function(int f);
    void opx(int which, int fn);
    std::string number(double d) const;
    std::string fixed(double d, int places, int wide, char how);
    void eval();

    std::string path(const std::string& p) const;    // as OPL has it, whole: C:\\Documents\\x
    static std::string card(const std::string& p);   // and as the card does
    std::string there(const std::string& p) { return card(path(p)); }
    int exists(const std::string& p);
    std::string module(const std::string& n) const;

    void flush(bool now = true);
    bool pump(int ms);                               // false: it's to stop
    void serve();
    void done(const Request& r, int code);
    bool take(Input& in, bool keys);
    void fill(uint32_t at, const Input& in);
    void event(uint32_t at);
    void waitStat(uint32_t at);
    int key(bool wait);
    static int small(int key);
    void clocks();

    void print(const std::string& x);
    void scrollCon();
    void showCursor(bool on);
    bool line(std::string& x, size_t most, bool numbers);
    void input(int type, bool edit);
    void setFont(uint32_t uid, int style);

    Drawable* drawable(int id) { Drawable* p = g.at(id); if (!p) fail(-118); return p; }
    int loadBit(const std::string& name, int n, bool mask = false);
    int shade(int r, int gr, int b) const { return 3 - (r * 77 + gr * 151 + b * 28 + 10880) / 21760; }

    int openFile(const std::string& name, int mode, std::string* unique);
    int io(int h, int fn, uint32_t stat, uint32_t a, uint32_t b);
    View* view() { View* v = views[base].get(); if (!v) fail(-102); return v; }
    void openBase(int op);
    void keep(View& v);
    void item();
    void menuDone(int r, uint32_t remember, int on);
};
}
