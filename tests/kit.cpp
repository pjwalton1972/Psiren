// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The components that people's programs are made of: that they do what's done to them, and that nothing anyone does breaks them.
#include "../system/kit.h"
#include "../system/hardware.h"
#include <cstdio>
#include <cstring>

static uint32_t ticks_ = 0;
namespace hw {
static uint8_t dots[LINE * HEIGHT + 64];
uint8_t* screen = dots;
void rest() {}
bool tick() { return true; }
uint32_t clock() { return 851537200 + ticks_ / TIMER; }
void setClock(uint32_t) {}
// Esc over and over, for lists and menus that wait for keys themselves.
void keys(uint8_t c[8]) { static uint32_t n; memset(c, 0, 8); if (n++ & 2) c[2] = 1 << 6; }
bool off(uint32_t) { return false; }
void beep(uint32_t) {}
uint32_t ticks() { return ticks_ += TIMER / 64; }
bool charging() { return true; }
bool penDown() { return false; }
bool pen(int&, int&) { return false; }
}
static uint32_t seed = 7;
static uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static int wrong = 0;
static void need(bool ok, const char* what) { if (!ok) { printf("wrong: %s\n", what); wrong++; } }

static const char FORM[] = R"(Form Main
  Text=A form
Label Words
  Left=10
  Text=One\nTwo and a long line that has to go over more than one of them
  Height=60
Edit Name
  Left=200
  Top=5
Edit Sum
  Left=200
  Top=35
  Numbers=1
  OnChange=SumChange
CheckBox Tick
  Left=400
  Top=5
  Text=A tick
RadioButton R1
  Left=400
  Top=35
  Checked=1
RadioButton R2
  Left=400
  Top=60
ListBox List
  Left=10
  Top=90
  Items=Ann|Bob|Cat|Dan|Eve|Fay|Guy
Memo Lines
  Left=220
  Top=90
  Text=Some words
Button Ok
  Left=530
  Top=90
  Text=OK
  Default=1
Button No
  Left=530
  Top=130
  Cancel=1
ProgressBar Bar
  Left=10
  Top=190
  Position=40
PaintBox Box
  Left=530
  Top=165
  Width=100
  Height=50
GroupBox Group
  Left=395
  Top=0
  Text=Group
Timer Clock
  Interval=100
MenuItem Go
  Text=Go
  Key=G
)";
enum { MAIN = 1, WORDS, NAME, SUM, TICK, R1, R2, LIST_, LINES, OK, NO, BAR, BOX, GROUP_, CLOCK_, GO_, SMALL_ };

int main() {
    kit::Kit k;
    std::string why;
    need(k.load(FORM, why) == MAIN, why.c_str());
    need(k.load("Form Small\nWidth=300\nHeight=100\nButton B\nLeft=20\nTop=20\nModalResult=1\nComboBox C\nTop=60\nItems=x|y", why) == SMALL_, why.c_str());
    for (const char* bad : {"", "Button B", "Form A\nForm B", "Form A\nSpoon S", "Form A\nColour=red"}) { need(!k.load(bad, why) && !why.empty(), "a form that's wrong"); }
    auto said = [&] { std::string s; int w, a; while (k.next(w, a)) s += std::to_string(w) + ":" + std::to_string(a) + " "; return s; };
    auto key = [&](int c, bool shift = false, bool ctrl = false) { ui::Event e{ui::Event::KEY}; e.key = c; e.shift = shift; e.ctrl = ctrl; k.take(e); };
    auto pen = [&](ui::Event::Kind kind, int x, int y) { ui::Event e{kind}; e.x = x; e.y = y + 24; k.take(e); };
    auto tap = [&](int x, int y) { pen(ui::Event::PEN, x, y); pen(ui::Event::UP, x, y); };
    k.show(MAIN); k.draw();
    need(said() == "1:6 13:4 ", "showing it, and the PaintBox to be painted");
    for (char c : std::string("Pete")) key(c);
    need(k.text(NAME) == "Pete" && said() == "3:2 ", "typing");
    key(ui::TAB); for (char c : std::string("1x2.5")) key(c);
    need(k.text(SUM) == "12.5", "only numbers"); said();
    key(ui::ENTER); need(said() == "10:1 ", "Enter is the usual button");
    key(ui::ESC); need(said() == "11:1 ", "Esc is the other");
    tap(410, 15); need(k.number(TICK, kit::CHECKED) == 1 && said() == "5:1 5:2 ", "ticking"); key(' '); need(!k.number(TICK, kit::CHECKED), "and unticking"); said();
    tap(410, 70); need(!k.number(R1, kit::CHECKED) && k.number(R2, kit::CHECKED), "one or the other"); key(ui::UP); need(k.number(R1, kit::CHECKED) && !k.number(R2, kit::CHECKED), "with the arrows"); said();
    tap(50, 90 + 2 + 22 * 2 + 5); need(k.text(LIST_) == "Cat" && said() == "8:1 8:2 ", "choosing"); tap(50, 90 + 2 + 22 * 2 + 5); need(said() == "8:3 ", "twice");
    key('f'); need(k.text(LIST_) == "Fay", "by its letter"); key(ui::HOME); key(ui::DOWN); need(k.number(LIST_, kit::INDEX) == 1, "with the arrows"); said();
    k.remove(LIST_, 0); need(k.text(LIST_) == "Bob" && k.number(LIST_, kit::COUNT) == 6, "taking one off"); k.setItem(LIST_, 0, "Rob"); need(k.item(LIST_, 0) == "Rob", "changing one");
    k.add(LIST_, "Zoe"); k.setText(LIST_, "Zoe"); need(k.number(LIST_, kit::INDEX) == 6, "choosing it by name"); k.clear(LIST_); need(k.text(LIST_).empty() && k.number(LIST_, kit::INDEX) == -1, "emptying it");
    k.setText(LINES, "one\ntwo\nthree"); need(k.number(LINES, kit::COUNT) == 3 && k.item(LINES, 1) == "two", "a memo's lines"); k.remove(LINES, 1); need(k.text(LINES) == "one\nthree", "without one"); k.add(LINES, "four"); k.add(LINES, "teen", true); need(k.item(LINES, 2) == "fourteen", "and more"); k.setItem(LINES, 0, "first"); need(k.text(LINES) == "first\nthree\nfourteen", "and another");
    pen(ui::Event::PEN, 540, 100); need(said().empty(), "a button waits"); pen(ui::Event::MOVE, 300, 20); pen(ui::Event::UP, 300, 20); need(said().empty(), "and can be got away from"); tap(540, 100); need(said() == "10:1 ", "a button");
    k.setNumber(OK, kit::ENABLED, 0); tap(540, 100); need(said().empty(), "one that's off"); k.setNumber(OK, kit::ENABLED, 1);
    pen(ui::Event::PEN, 540, 175); need(k.penX == 10 && k.penY == 10 && said() == "13:9 ", "the pen in a PaintBox"); pen(ui::Event::UP, 545, 175); said();
    key('g', false, true); need(said() == "16:1 ", "a menu's key");
    while (!k.wantsTime()) {} k.tick(); need(said() == "15:5 ", "a timer");
    k.show(SMALL_); k.draw(); said(); need(k.top() == SMALL_, "one in front"); key(' '); need(said() == "18:1 ", "its button"); k.hide(SMALL_); k.draw(); need(k.top() == MAIN && said() == "13:4 ", "and back");
    need(ui::H == 240 && !hw::dots[hw::LINE * hw::HEIGHT], "the edges");
    // And then anything at all, over and over.
    static const int KEYS[] = {ui::UP, ui::DOWN, ui::LEFT, ui::RIGHT, ui::HOME, ui::END, ui::PAGEUP, ui::PAGEDOWN, ui::BACK, ui::FORWARD, 'x', '7', ' ', ui::ENTER, ui::TAB, 0xE9};
    for (int i = 0; i < 200000; i++) {
        const int who = 1 + int(rnd() % 20), n = int(rnd() % 24);
        switch (rnd() % 12) {
            case 0: case 1: case 2: { const int c = KEYS[rnd() % 16]; if ((c == ui::ENTER || c == ' ') && k.top() == SMALL_) break; key(c, rnd() % 4 == 0, rnd() % 9 == 0); break; }
            case 3: case 4: { const int x = int(rnd() % 660) - 10, y = int(rnd() % 250) - 10; if (k.top() == SMALL_ && y > 90) break; pen(ui::Event::PEN, x, y); if (rnd() % 2) pen(ui::Event::MOVE, int(rnd() % 640), int(rnd() % 240)); if (rnd() % 5) pen(ui::Event::UP, x, y); break; }
            case 5: k.setNumber(who, n, n == kit::FONT ? int(rnd() % 8) - 1 : n >= kit::LEFT && n <= kit::HEIGHT ? int(rnd() % 700) - 30 : int(rnd() % 40) - 5); break;
            case 6: k.setText(who, rnd() % 3 ? "caf\xC3\xA9 and some more words" : rnd() % 2 ? "" : std::string(rnd() % 400, 'w')); break;
            case 7: k.add(who, rnd() % 3 ? "another" : "a\nb", rnd() % 2); break;
            case 8: k.remove(who, int(rnd() % 12) - 1); break;
            case 9: if (rnd() % 8) k.setItem(who, int(rnd() % 12) - 1, "new"); else k.clear(who); break;
            case 10: k.focusOn(who); k.again(who); break;
            case 11: if (rnd() % 20 == 0) { if (k.top() == SMALL_) k.hide(SMALL_); else k.show(SMALL_); } else if (!k.any()) k.show(MAIN); k.tick(); break;
        }
        if (rnd() % 3 == 0) k.draw();
        if (rnd() % 7 == 0) said();
        if (!k.any()) k.show(MAIN);
    }
    for (int i = 0; i < 64; i++) if (hw::dots[hw::LINE * hw::HEIGHT + i]) { puts("it drew off the screen"); return 1; }
    if (wrong) return 1;
    puts("the components do as they're told");
}
