// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// What people's own programs are made of: forms, with buttons, boxes, lists and so on, that look and work as Psiren's own do.
// Each form comes from some text, which Psiren Studio writes or anyone can:
//
//   Button Work
//     Left=300
//     Top=150
//     Text=Work it out
//     OnClick=WorkClick
//
// Pascal's Forms unit is on top of this. Everything has a number, from 1, and a form's own things come straight after it.
#pragma once
#include "editor.h"
#include "ui.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace kit {
enum Kind : uint8_t { FORM, LABEL, BUTTON, EDIT, MEMO, CHECKBOX, RADIO, LIST, COMBO, PROGRESS, GROUP, PAINT, TIMER, MENUITEM, KINDS };
extern const char* const NAMES[KINDS];
// What's happened to one of them.
enum What : uint8_t { NOTHING, CLICKED, CHANGED, CHOSEN, PAINTING, TIMED, SHOWN, CLOSING, KEYED, DOWN, MOVED, UP };
// What can be looked at or changed, as a number.
enum Number : uint8_t { NONE, LEFT, TOP, WIDTH, HEIGHT, VISIBLE, ENABLED, CHECKED, INDEX, COUNT, POSITION, LEAST, MOST, FONT, ALIGN, INTERVAL, RESULT, SECRET, NUMBERS, READ_ONLY, IS_DEFAULT, IS_CANCEL, GROUP_NUMBER, NUMBERS_END };

struct Part {
    Kind kind = LABEL;
    std::string name, text;
    int n[NUMBERS_END] = {};
    int key = 0;                                     // a MenuItem's, with Ctrl
    int form = 0, parts = 0;                         // which it's on; and for a form, how many it has
    std::vector<std::string> items;
    ui::Field field;                                 // an Edit's
    std::unique_ptr<Editor> editor;                  // a Memo's
    int first = 0;                                   // the first that's showing, of a list's
    uint32_t due = 0;                                // when a timer next goes off
    bool dirty = true, pressed = false;
    int focus = 0;                                   // a form's
};

class Kit {
public:
    // Its number, or 0 and what's wrong with the text.
    int load(const std::string& text, std::string& wrong);
    void show(int form);
    void hide(int form);
    bool any() const { return !shown.empty(); }
    int top() const { return shown.empty() ? 0 : shown.back(); }
    int focused() const { return at(top()) ? at(top())->focus : 0; }

    void take(const ui::Event& e);                   // something that someone's done
    void tick();                                     // the time's gone by
    bool wantsTime() const;                          // whether there's a timer going, on the form in front
    bool next(int& who, int& what);                  // what's happened, one at a time
    void tell(int who, What what);
    void draw();                                     // whatever's different

    std::string text(int who) const;
    void setText(int who, const std::string& s);
    int number(int who, int which) const;
    static int numbered(const std::string& name);    // which of them is called that, or 0
    int kind(int who) const { return at(who) ? at(who)->kind : KINDS; }
    bool place(int who, int& x, int& y, int& w, int& h) const;         // where it is on the screen
    void setNumber(int who, int which, int v);
    void add(int who, const std::string& s, bool sameLine = false);          // sameLine: more of a Memo's last line
    void clear(int who);
    void remove(int who, int i);
    std::string item(int who, int i) const;
    void setItem(int who, int i, const std::string& s);
    void focusOn(int who);
    void again(int who);                             // it needs drawing
    // Drawing goes in this one, and not outside it. 0: anywhere.
    void drawIn(int who);
    int x0 = 0, y0 = 0, x1 = ui::W, y1 = ui::H;      // where that is
    int key = 0, penX = 0, penY = 0;                 // the last
    bool still = false;                              // it's only a picture, for Psiren Studio: nothing's chosen on it
    static void usual(Kind k, int& w, int& h);       // how big one is, if it doesn't say

private:
    std::vector<Part> parts;
    std::vector<int> shown;                          // forms, the one in front last
    struct Said { int who; What what; };
    std::vector<Said> said;
    int held = 0;                                    // what the pen went down on
    int minute = -1;

    Part* at(int who) { return who > 0 && who <= int(parts.size()) ? &parts[size_t(who - 1)] : nullptr; }
    const Part* at(int who) const { return who > 0 && who <= int(parts.size()) ? &parts[size_t(who - 1)] : nullptr; }
    void corner(const Part& p, int& x, int& y) const;            // where it is on the screen
    bool whole(const Part& f) const { return f.n[WIDTH] >= ui::W; }
    void drawForm(int who);
    void drawPart(Part& p, bool on);
    bool canFocus(const Part& p) const;
    void move(int by);
    void press(int who);
    void choose(Part& p, int who, int i);
    void turn(Part& p, int who);
    void list(Part& p, bool on);
    void open(int who);
    void menu();
    void show(Part& p, int i);
    int rows(const Part& p) const;
};
}
