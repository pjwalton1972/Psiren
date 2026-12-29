// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Forms for BASIC programs: the part of bbc.cpp's Machine that's behind LIBRARY "FORMS". The forms are kit.h's, and what BASIC has of
// them is this library, whose calls are the ones from 4B501 on.
#ifndef FORMS_HERE
#define FORMS_HERE
static const char FORMS_LIBRARY[] = R"BAS(REM > FORMS
DEF PROCform(_n$)
LOCAL _h%,_l%
SYS &4B501,_n$ TO _h%,_l%
LIBRARY "@F"
_h%=EVAL("FN_V"+STR$_l%)
CanClose%=TRUE
ENDPROC
DEF PROCrun(_h%)
LOCAL _l%,_w%
SYS &4B502,_h%
REPEAT
SYS &4B503,CanClose% TO _l%,_w%,Key%,PenX%,PenY%,Sender%
CanClose%=TRUE
IF _w% THEN _l%=EVAL("FN_D"+STR$_l%+"("+STR$_w%+")")
UNTIL _w%=0
ENDPROC
DEF FNshow(_h%)
PROCrun(_h%)
SYS &4B504 TO _h%
=_h%
DEF PROCclose(_h%)
SYS &4B510,_h%
ENDPROC
DEF FNtext(_h%)
LOCAL _s$
SYS &4B505,_h% TO _s$
=_s$
DEF PROCtext(_h%,_s$)
SYS &4B506,_h%,_s$
ENDPROC
DEF FNvalue(_h%)
LOCAL _s$
SYS &4B505,_h% TO _s$
=VAL(_s$)
DEF FNget(_h%,_n$)
SYS &4B507,_h%,_n$ TO _h%
=_h%
DEF PROCset(_h%,_n$,_v%)
SYS &4B508,_h%,_n$,_v%
ENDPROC
DEF FNindex(_h%)
SYS &4B507,_h%,"ItemIndex" TO _h%
=_h%
DEF PROCindex(_h%,_v%)
SYS &4B508,_h%,"ItemIndex",_v%
ENDPROC
DEF FNcount(_h%)
SYS &4B507,_h%,"Count" TO _h%
=_h%
DEF PROCadd(_h%,_s$)
SYS &4B509,_h%,_s$
ENDPROC
DEF PROCclear(_h%)
SYS &4B50A,_h%
ENDPROC
DEF PROCdelete(_h%,_i%)
SYS &4B50B,_h%,_i%
ENDPROC
DEF FNitem(_h%,_i%)
LOCAL _s$
SYS &4B50C,_h%,_i% TO _s$
=_s$
DEF PROCitem(_h%,_i%,_s$)
SYS &4B50D,_h%,_i%,_s$
ENDPROC
DEF FNload(_h%,_n$)
SYS &4B514,_h%,_n$ TO _h%
=_h%
DEF FNsave(_h%,_n$)
SYS &4B515,_h%,_n$ TO _h%
=_h%
DEF PROCfocus(_h%)
SYS &4B50E,_h%
ENDPROC
DEF PROCrefresh(_h%)
SYS &4B50F,_h%
ENDPROC
DEF PROCdraw(_h%)
SYS &4B517,_h%
ENDPROC
DEF PROCupdate
SYS &4B516
ENDPROC
DEF PROCmessage(_s$)
SYS &4B511,_s$
ENDPROC
DEF FNconfirm(_t$,_s$)
LOCAL _h%
SYS &4B512,_t$,_s$ TO _h%
=_h%
DEF FNinput(_t$,_s$,_u$)
SYS &4B513,_t$,_s$,_u$ TO _s$
=_s$
DEF FNfixed(_v,_n%)
IF _n%<1 THEN =STR$INT(_v+.5)
LOCAL @%
@%=&1020000+(_n%<<8)
=STR$(_v)
)BAS";
#else
    // ------------------------------------------------ forms

    struct Event_ { int who, what; std::string does; };                      // what's to be done about something: the name of a PROC
    struct Form { int handle; std::string name; std::vector<Event_> all; };
    struct Running { int form, result; int who, what, was; bool over; };     // one that's up, and the last thing that happened on it
    std::unique_ptr<kit::Kit> forms;                 // if the program has any
    std::vector<Form> loaded;
    std::vector<Running> up;
    std::unique_ptr<uint8_t[]> drawn;                // all that BASIC has drawn, of which a PaintBox shows the part that's its own
    std::string newest;                              // the library that PROCform wants next
    std::string wanted;                              // a library that's been asked about, and will be asked for
    std::vector<Event> early;                        // what's been done before the form was ready for it
    bool library = false, others = false;            // BASIC's about to load one; and whether it's had any of the program's own
    int result = 0, told = 0, wants = 0;

    static std::string thin(const std::string& s) {  // Latin 1
        std::string o;
        for (size_t i = 0; i < s.size();) { const uint32_t c = next(s, i); o += c < 256 && (c < 128 || c >= 160) ? char(c) : c == 0x20AC ? char(0x80) : c == 0x2018 || c == 0x2019 ? '\'' : c == 0x201C || c == 0x201D ? '"' : c == 0x2013 || c == 0x2014 ? '-' : c == 0x2026 ? char(0x8C) : '?'; }
        return o;
    }
    static std::string thick(const std::string& s) { std::string o; for (char c : s) o += c == '\r' ? "\n" : uint8_t(c) < 128 ? std::string(1, c) : utf8(uint8_t(c) == 0x80 ? 0x20AC : uint8_t(c) == 0x8C ? 0x2026 : uint8_t(c)); return o; }
    std::string given(uint32_t a) { std::string s; for (; seen(a) && byte(a) && s.size() < 255; a++) s += char(byte(a)); return thick(s); }
    static uint32_t back(const std::string& s) { static char kept[4][256]; static int n = 0; char* k = kept[n++ & 3]; const std::string t = thin(s).substr(0, 255); memcpy(k, t.c_str(), t.size() + 1); return uint32_t(k); }

    // The library that's asked for by that name, if it's one of ours, or if it's plain text.
    bool ours(const std::string& n, std::string& d) {
        if (n == "@F") { d = newest; return true; }
        if (lower(n) != "forms" && lower(n) != "forms.bas") return false;
        d = basic::program(FORMS_LIBRARY);
        return true;
    }
    // Whether the program has a PROC of that name.
    bool has(const std::string& proc) {
        uint32_t at;
        const uint32_t n = program(at);
        if (!n || others) return true;               // (there's no telling)
        for (uint32_t a = at; a + 4 < at + n; a += byte(a + 3)) {
            uint32_t p = a + 4;
            while (byte(p) == ' ') p++;
            if (byte(p++) != 0xDD) continue;
            while (byte(p) == ' ') p++;
            if (byte(p++) == 0xF2 && !memcmp(reinterpret_cast<const void*>(p), proc.data(), proc.size()) && !basic::wordy(byte(p + uint32_t(proc.size())))) return true;
        }
        return false;
    }

    // A form, and the part of a program that goes with it: FN_V gives everything on it a variable, and FN_D does what's to be done.
    void loadForm() {
        Registers& g = basicRegisters;
        std::string n = given(g.r[0]), folder, nm, d, why;
        uint32_t sz = 0; bool isFolder = false;
        static char no[200];
        auto fault = [&](const std::string& s) { snprintf(no, sizeof no, "%s", thin(s).c_str()); fail(0xD6, no); };
        if (!lower(n).ends_with(".frm")) n += ".frm";
        if (const std::string* p = app::file(packed, n)) { d = *p; nm = n; }
        else if (!find(n, folder, nm, sz, isFolder) || isFolder || !card.read(folder, nm, d)) { fault("The form isn't there: " + n); return; }
        d = kept::widened(d);
        if (!forms) { forms = std::make_unique<kit::Kit>(); forming(); }
        if (!drawn) { drawn = std::make_unique<uint8_t[]>(size_t(hw::LINE * hw::HEIGHT)); vdu.show(drawn.get(), true); }
        const int h = forms->load(d, why);
        if (!h) { fault(nm + ": " + why); return; }
        Form f{h, nm, {}};
        const std::string l = std::to_string(loaded.size() + 1);
        std::string s = "REM > " + thin(nm) + "\nDEF FN_V" + l + "\n", row;
        int who = h - 1;
        std::string name;
        for (size_t i = 0; i < d.size();) {
            const size_t e = std::min(d.find('\n', i), d.size());
            const std::string t = trimmed(d.substr(i, e - i));
            i = e + 1;
            if (t.empty() || t[0] == ';') continue;
            const size_t q = t.find('=');
            if (q == t.npos) {
                name = trimmed(t.substr(std::min(t.find(' '), t.size()))); who++;
                if (name.empty()) continue;
                const std::string v = name + "%=" + std::to_string(who);
                if (row.size() + v.size() > 200) { s += row + "\n"; row.clear(); }
                row += (row.empty() ? "" : ":") + v;
                continue;
            }
            const std::string k = lower(trimmed(t.substr(0, q))), does = trimmed(t.substr(q + 1));
            if (k.compare(0, 2, "on") || does.empty()) continue;
            static const struct { const char* n; int what; } EVENTS[] = {{"onclick", kit::CLICKED}, {"onchange", kit::CHANGED}, {"ondblclick", kit::CHOSEN}, {"onpaint", kit::PAINTING}, {"ontimer", kit::TIMED}, {"onshow", kit::SHOWN}, {"onclose", kit::CLOSING}, {"onkey", kit::KEYED}, {"onpendown", kit::DOWN}, {"onpenmove", kit::MOVED}, {"onpenup", kit::UP}};
            int what = 0;
            for (auto& x : EVENTS) if (k == x.n) what = x.what;
            if (!what) { fault(nm + ": there's no such thing as " + t.substr(0, q)); return; }
            if (!has(does)) { fault("There's no DEF PROC" + does + ", for " + name + "'s " + trimmed(t.substr(0, q))); return; }
            f.all.push_back({who, what, does});
        }
        s += row + "\n=0\nDEF FN_D" + l + "(_w%)\nCASE _w% OF\n";
        for (size_t i = 0; i < f.all.size(); i++) s += "WHEN " + std::to_string(i + 1) + ":PROC" + f.all[i].does + "\n";
        s += "ENDCASE\n=0\n";
        newest = basic::program(s);
        loaded.push_back(std::move(f));
        g.r[0] = uint32_t(h); g.r[1] = uint32_t(loaded.size());
    }

    // They have the screen now, and BASIC draws somewhere that only a PaintBox shows.
    void forming() { vdu.mode(27); vdu.square(); vdu.paper(true); vdu.cursorOn = false; }
    // And now they haven't.
    void unformed() {
        early.clear();
        forms.reset(); loaded.clear(); up.clear(); drawn.reset(); newest.clear();
        others = false; told = wants = 0;
        vdu.mode(27); vdu.paper(paperWas); vdu.cursorOn = true;
        memset(hw::screen, vdu.light() ? 0 : 0xFF, size_t(hw::LINE * hw::HEIGHT));
        draw(true);
    }
    bool box(int who, int& x, int& y, int& w, int& h) {
        const int f = forms->top();
        if (!f || !forms->place(who, x, y, w, h)) return false;
        w = std::min(w, W - x); h = std::min(h, H - y);
        return x >= 0 && y >= 0 && w > 0 && h > 0;
    }
    // Drawing goes in this one, from its bottom left corner. fresh: it's cleared first.
    void aim(int who, bool fresh) {
        int x, y, w, h;
        if (!box(who, x, y, w, h)) return;
        auto two = [&](int v) { vdu.write(uint8_t(v)); vdu.write(uint8_t(v >> 8)); };
        const int l = x * 2, b = (H - y - h) * 2;
        vdu.write(29); two(0); two(0);
        vdu.write(24); two(l); two(b); two(l + w * 2 - 1); two(b + h * 2 - 1);
        if (fresh) { vdu.write(18); vdu.write(0); vdu.write(128); vdu.write(16); vdu.write(18); vdu.write(0); vdu.write(7); }
        vdu.write(29); two(l); two(b);
        vdu.plot(4, 0, 0);
    }
    // What's been drawn goes on the screen.
    void showBoxes() {
        if (!forms || !drawn || !vdu.changed()) return;
        vdu.show(drawn.get());
        const int f = forms->top();
        for (int i = f + 1; f && forms->kind(i) != kit::KINDS && forms->kind(i) != kit::FORM; i++) if (forms->kind(i) == kit::PAINT && forms->number(i, kit::VISIBLE)) paste(i);
    }
    void paste(int who) {
        int x, y, w, h;
        if (!box(who, x, y, w, h)) return;
        for (int r = y; r < y + h; r++) {
            const uint8_t* p = drawn.get() + r * hw::LINE; uint8_t* q = hw::screen + r * hw::LINE;
            for (int c = x; c < x + w;) {
                if (!(c & 3) && c + 4 <= x + w) { q[c >> 2] = p[c >> 2]; c += 4; continue; }
                const int k = (c & 3) * 2;
                q[c >> 2] = uint8_t((q[c >> 2] & ~(3 << k)) | (p[c >> 2] & 3 << k)); c++;
            }
        }
    }

    // Waits for something that the program wants to do something about: r0 and r1 say which PROC, or r1 is nothing when the form's gone.
    void waitForms() {
        Registers& g = basicRegisters;
        if (!forms || up.empty()) { fail(0, "PROCform comes first"); return; }
        const bool may = g.r[0];                     // CanClose%
        g.r[0] = g.r[1] = 0;
        showBoxes();
        kit::Kit& k = *forms;
        failed = false;
        // What came of the last thing.
        auto after = [&](Running& r, bool can) {
            if (r.what == kit::CLICKED && r.was) { r.result = r.was; r.over = true; }
            if (r.what == kit::CLOSING && can) r.over = true;
            r.what = 0;
        };
        after(up.back(), may);
        if (wants) { if (k.top() == told) wants = 0; else if (k.top()) k.tell(told = k.top(), kit::CLOSING); }           // (it didn't want to go, or there's another form behind)
        for (;;) {
            if (leaving) return;
            if (up.back().over) {
                k.hide(up.back().form); result = up.back().result ? up.back().result : k.number(up.back().form, kit::RESULT); up.pop_back();
                if (up.empty()) { if (wants) { go = wants; leaving = 1; } k.draw(); }
                return;
            }
            int who = 0, what = 0;
            while (!k.next(who, what)) {
                if (escaped) noEscape();
                if (!early.empty()) { const Event e = early[0]; early.erase(early.begin()); k.take(e); if (isGo(k.key)) { wants = k.key; k.key = 0; k.tell(told = k.top(), kit::CLOSING); } continue; }
                k.draw();
                if (k.next(who, what)) break;
                asked = true;
                ui::watch = [] { return self && self->forms && (self->forms->wantsTime() || self->playing()); };
                const Event e = ui::wait();
                ui::watch = nullptr;
                time();
                if (playing()) { hw::tick(); beats++; music(); }
                if (e.kind == Event::TICK && alarms::due()) alarms::attend();
                if (e.kind == Event::TICK || e.kind == Event::DATA) k.tick(); else if (isGo(e.key)) k.key = e.key; else k.take(e);
                last = hw::ticks();
                if (isGo(k.key)) { wants = k.key; k.key = 0; if (k.top()) k.tell(told = k.top(), kit::CLOSING); else return; }
            }
            Running& r = up.back();
            r.who = who; r.what = what; r.was = what == kit::CLICKED ? k.number(who, kit::RESULT) : 0;
            const Event_* found = nullptr; int at = 0, in = 0;
            for (size_t f = 0; f < loaded.size() && !found; f++) for (int pass = 0; pass < (what == kit::CHOSEN ? 2 : 1) && !found; pass++) for (size_t i = 0; i < loaded[f].all.size(); i++) {
                const Event_& x = loaded[f].all[i];
                if (x.who == who && x.what == (pass ? int(kit::CLICKED) : what)) { found = &x; at = int(i) + 1; in = int(f) + 1; break; }
            }
            if (what == kit::PAINTING || what == kit::DOWN || what == kit::MOVED || what == kit::UP) if (k.kind(who) == kit::PAINT) aim(who, what == kit::PAINTING);
            if (!found) { after(r, true); continue; }
            keys.clear();
            g.r[0] = uint32_t(in); g.r[1] = uint32_t(at); g.r[2] = uint32_t(k.key); g.r[3] = uint32_t(k.penX); g.r[4] = uint32_t(k.penY); g.r[5] = uint32_t(who);
            return;
        }
    }

    void formCall(uint32_t n) {
        Registers& g = basicRegisters;
        uint32_t* r = g.r;
        if (n == 0x4B500) { library = true; return; }
        if (n == 0x4B501) { loadForm(); return; }
        if (n >= 0x4B511 && n <= 0x4B513) {          // these don't need a form
            const std::string a = given(r[0]), b = n == 0x4B511 ? "" : given(r[1]), c = n == 0x4B513 ? given(r[2]) : "";
            if (wrong.why) return;
            if (forms) forms->draw(); else draw();
            if (n == 0x4B511) ask("", a, "OK");
            else if (n == 0x4B512) r[0] = ask(a, b, "Yes", "No") == 0 ? 0xFFFFFFFF : 0;
            else { std::string s = c; if (!askWords(a.c_str(), b.c_str(), s)) s = c; r[0] = back(s); if (forms) for (auto& u : up) forms->again(u.form); }
            settle();
            last = hw::ticks();
            return;
        }
        if (!forms) { fail(0, "PROCform comes first"); return; }
        kit::Kit& k = *forms;
        const int h = int(r[0]);
        if (n != 0x4B503 && n != 0x4B504 && n != 0x4B516 && k.kind(h) == kit::KINDS) { fail(0, "There's nothing like that on a form"); return; }
        auto number = [&] {
            const std::string s = given(r[1]);
            const int w = kit::Kit::numbered(s);
            static char no[80];
            if (!w && !wrong.why) { snprintf(no, sizeof no, "There's no %.30s to look at or change", thin(s).c_str()); fail(0, no); }
            return w;
        };
        switch (n) {
            case 0x4B502: if (k.kind(h) != kit::FORM) { fail(0, "That isn't a form"); return; } k.show(h); up.push_back({h, 0, 0, 0, 0, false}); return;
            case 0x4B503: waitForms(); return;
            case 0x4B504: r[0] = uint32_t(result); return;
            case 0x4B505: r[0] = back(k.text(h)); return;
            case 0x4B506: k.setText(h, given(r[1])); return;
            case 0x4B507: if (const int w = number()) { const int v = k.number(h, w); r[0] = uint32_t(w == kit::VISIBLE || w == kit::ENABLED || w == kit::CHECKED ? -(v != 0) : v); } return;
            case 0x4B508: if (const int w = number()) k.setNumber(h, w, w == kit::VISIBLE || w == kit::ENABLED || w == kit::CHECKED ? r[2] != 0 : int(r[2])); return;
            case 0x4B509: k.add(h, given(r[1])); return;
            case 0x4B50A: k.clear(h); return;
            case 0x4B50B: k.remove(h, int(r[1])); return;
            case 0x4B50C: r[0] = back(k.item(h, int(r[1]))); return;
            case 0x4B50D: k.setItem(h, int(r[1]), given(r[2])); return;
            case 0x4B50E: k.focusOn(h); return;
            case 0x4B50F: k.again(h); return;
            case 0x4B510: k.tell(h, kit::CLOSING); return;
            case 0x4B514: case 0x4B515: {
                std::string folder, nm, d; uint32_t sz = 0; bool isFolder = false;
                const std::string file = given(r[1]);
                const bool there = find(file, folder, nm, sz, isFolder);
                r[0] = 0;
                if (n == 0x4B514) {
                    if (!there || isFolder || !card.read(folder, nm, d)) return;
                    if (!kept::good(d)) d = thick(d);
                    k.clear(h);
                    for (size_t i = 0; i < d.size();) { const size_t e = std::min(d.find('\n', i), d.size()); std::string l = d.substr(i, e - i); while (!l.empty() && l.back() == '\r') l.pop_back(); k.add(h, l); i = e + 1; }
                } else {
                    if (!there) where(file, folder, nm);
                    if (nm.empty() || isFolder) return;
                    for (int i = 0, m = k.number(h, kit::COUNT); i < m; i++) d += k.item(h, i) + "\r\n";
                    if (!card.write(folder, nm, d, now().dos)) return;
                }
                r[0] = 0xFFFFFFFF;
                return;
            }
            case 0x4B516: showBoxes(); k.draw(); return;
            case 0x4B517: if (k.kind(h) != kit::PAINT) { fail(0, "Only a PaintBox can be drawn in"); return; } aim(h, false); return;
            default: fail(0x1E6, "SWI not known");
        }
    }
#endif
