// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "micro.h"
#include "beeb/machine.h"
#include "beeb/painter.h"
#include "alarms.h"
#include "fat.h"
#include "files.h"
#include "forms.h"
#include "hardware.h"
#include "ui.h"
#include "zip.h"
#include <algorithm>
#include <cstring>
#include <memory>

namespace {
using namespace ui;
using beeb::Machine;
constexpr const char *FOLDER = "BEEB", *LAST = "_LAST", *SETUP = "_SETUP";
constexpr uint32_t FIELD = hw::TIMER / 50;
constexpr size_t BIGGEST = 409600;
const FileUse USE = {"RetroBeeb Mini", FOLDER, "No disc, just the BBC", {{".ssd", "Disc"}, {".dsd", "Two sides"}, {".uef", "Tape"}}, GO_MICRO};

std::string big(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = char(c - 32); return s; }
std::string stem(const std::string& s) { return s.substr(0, s.rfind('.')); }

// Which of the BBC's keys a word means: a letter, or a name. -1 if it's none of them.
int keyNamed(const std::string& w) {
    static const struct { const char* name; int key; } NAMED[] = {{"SPACE", Machine::SPACE}, {"RETURN", Machine::RETURN}, {"ENTER", Machine::RETURN}, {"SHIFT", Machine::SHIFT}, {"CTRL", Machine::CTRL}, {"TAB", Machine::TAB}, {"COPY", Machine::COPY},
        {"DELETE", Machine::DELETE}, {"DEL", Machine::DELETE}, {"ESCAPE", Machine::ESCAPE}, {"LEFT", Machine::LEFT}, {"RIGHT", Machine::RIGHT}, {"UP", Machine::UP}, {"DOWN", Machine::DOWN}, {"CAPS", Machine::CAPS}};
    const std::string b = big(w);
    for (auto& n : NAMED) if (b == n.name) return n.key;
    size_t i = 0;
    int k; bool shift;
    if (b.empty()) return -1;
    const uint32_t c = next(b, i);
    return i == b.size() && Machine::keyFor(c, k, shift) ? k : -1;
}

class Micro {
public:
    explicit Micro(Fat& c) : card(c) {}

    int run(const char* disc) {
        m.reset(new Machine); picture.reset(new beeb::Painter);
        card.makeFolder(FOLDER, now().dos);
        setUp();
        const bool capsWas = caps;
        std::string note;
        if (disc) {
            const std::string s = disc; const size_t cut = s.rfind('/');
            const FilePlace p = {cut == s.npos ? "" : s.substr(0, cut), s.substr(cut + 1)};
            if (isTape(p)) hearTape(p); else if (insert(0, p)) boot();
            guest = true;
        } else if (!resume(LAST) && !choose(0)) { go = go ? go : GO_HOME; return go; }
        begin();
        while (!go) turn();
        hw::beep(0);
        writeBack(true); keepPrinted(true);
        if (!guest) keep(LAST);
        caps = capsWas;
        return go;
    }

private:
    Fat& card;
    std::unique_ptr<Machine> m;
    std::unique_ptr<beeb::Painter> picture;
    int go = 0;
    bool guest = false, quiet = false, trouble = false;
    FilePlace places[2];
    uint32_t sizes[2] = {};                          // of the files that they came from

    // ------------------------------------------------ time

    uint32_t due = 0, heard = 0;
    int undrawn = 0;

    void begin() {
        settle();
        hw::keys(before);
        for (auto& h : held) h = {};
        m->allUp();
        for (int c = 0; c < 8; c++) ignored[c] = before[c];
        memset(hw::screen, 0, size_t(hw::LINE * hw::HEIGHT));
        picture->show(*m, hw::screen, true);
        due = hw::ticks();
        heard = 0; hw::beep(0);
        caps = m->lights(0);
    }
    void turn() {
        keys();
        m->field();
        // Flat out, or while there's a tape, there's no waiting for the time.
        if (m->tapeRunning()) flat = 25; else if (flat) flat--;
        due += flat || hurry ? 0 : FIELD;
        if (const uint32_t h = quiet ? 0 : m->hertz(); h != heard) hw::beep(heard = h);
        const int32_t ahead = int32_t(due - hw::ticks());
        // Every other one's drawn, if there's time, and one in six whether there is or not.
        if (++undrawn >= 2 && ((ahead > 0 && !flat && !hurry) || undrawn >= (flat || hurry ? 25 : 6))) { undrawn = 0; picture->show(*m, hw::screen); }
        if (flat || hurry || ahead < -int32_t(hw::TIMER / 4)) due = hw::ticks();              // it's too far behind to catch up
        for (;;) {
            if (hw::tick()) { beat(); if (go) return; }
            if (int32_t(due - hw::ticks()) <= 0) break;
            hw::rest();
        }
    }
    int beats = 0, flat = 0;
    bool hurry = false;
    void beat() {
        const bool capsBefore = caps;
        ui::looked();
        if (caps != capsBefore) { tapping = Machine::CAPS; tapFor = 4; due = hw::ticks(); }
        else if (!tapFor) caps = m->lights(0);
        events();
        beats++;
        if (!(beats & 63)) { if (alarms::due()) { hw::beep(0); alarms::attend(); heard = 0; due = hw::ticks(); } writeBack(false); keepPrinted(false); }
        idle(true);
    }

    // ------------------------------------------------ keys

    struct Held { int key = -1, shift = -1; bool function = false, gone = false; int fields = 0; };       // shift: whether the BBC needs it, or -1 for as it is
    Held held[64];
    uint8_t before[8] = {}, ignored[8] = {};
    bool stick = false;                              // the arrows are a joystick, and so's the pen
    int arrows[5] = {Machine::LEFT, Machine::RIGHT, Machine::UP, Machine::DOWN, Machine::RETURN};
    std::string arrowWords;                          // the same, as they were asked for
    int tapping = -1, tapFor = 0;
    int atX = 0, atY = 0; bool isDown = false;       // where the pen is
    bool penWas = false; int penX = 0, penY = 0, moved = 0, press = 0, which = 1; uint32_t penAt = 0;
    std::string typing; size_t typed_ = 0; int typePause = 0; bool typeShift = false;      // what's being pasted

    Held means(int code, bool shift, bool fn, bool ctrl) const {
        static const uint8_t F[10] = {0x20, 0x71, 0x72, 0x73, 0x14, 0x74, 0x75, 0x16, 0x76, 0x77};
        Held h;
        const int plain = ui::typed(code, false, false, true);
        if (ctrl && !fn && plain >= '0' && plain <= '9') { h.key = F[plain - '0']; h.function = true; return h; }
        const int c = ui::typed(code, shift, fn, false);
        if (stick && c >= ui::UP && c <= ui::RIGHT) return h;
        if (stick && c == ENTER) { h.key = Machine::RETURN; return h; }           // and the button too
        switch (c) {
            case 0: return h;
            case ui::LEFT: h.key = arrows[0]; return h;
            case ui::RIGHT: h.key = arrows[1]; return h;
            case ui::UP: h.key = arrows[2]; return h;
            case ui::DOWN: h.key = arrows[3]; return h;
            case ENTER: h.key = arrows[4]; return h;
            case ESC: h.key = Machine::ESCAPE; return h;
            case TAB: h.key = Machine::TAB; return h;
            case BACK: case FORWARD: h.key = Machine::DELETE; return h;
            case END: h.key = Machine::COPY; h.shift = -1; return h;
        }
        bool s;
        if (c > ' ' && c < 0x10000 && Machine::keyFor(uint32_t(c), h.key, s)) { if ((c | 32) < 'a' || (c | 32) > 'z') h.shift = s; }
        else if (c == ' ') h.key = Machine::SPACE;
        return h;
    }
    void keys() {
        uint8_t k[8];
        hw::keys(k);
        const bool shift = (k[7] | k[6]) & 0x40, ctrl = k[4] & 0x40, fn = k[5] & 0x40;
        for (int c = 0; c < 8; c++) {
            ignored[c] &= k[c];
            const uint8_t now_ = k[c] & ~ignored[c], changed = now_ ^ before[c];
            before[c] = now_;
            for (int b = 0; b < 6 + (c == 2); b++) if (changed >> b & 1) {
                Held& h = held[c * 8 + b];
                if (now_ >> b & 1) { if (fn && c == 4 && b == 5) continue; const Held n = means(c << 4 | b, shift, fn, ctrl); if (h.key >= 0 && h.key != n.key) m->key(h.key, false); h = n; }
                else h.gone = true;
            }
        }
        // A symbol that needs Shift, or needs it not, has its way while it's down. Each stays down for long enough to be seen.
        int need = -1; bool function = false;
        for (auto& h : held) {
            if (h.key < 0) continue;
            if (h.gone && h.fields >= 3) { const int was = h.key; h = {}; if (std::none_of(held, held + 64, [&](const Held& o) { return o.key == was; })) m->key(was, false); continue; }
            if (h.shift >= 0) need = h.shift;
            function |= h.function;
        }
        const bool arrowShift = std::any_of(held, held + 64, [](const Held& h) { return h.key == Machine::SHIFT; }), arrowCtrl = std::any_of(held, held + 64, [](const Held& h) { return h.key == Machine::CTRL; });
        paste();
        m->key(Machine::SHIFT, typeShift || arrowShift || (need < 0 ? shift : need > 0));
        m->key(Machine::CTRL, arrowCtrl || (ctrl && !function));
        for (auto& h : held) if (h.key >= 0) { m->key(h.key, true); h.fields++; }
        if (stick) {                                 // left, right, up, down and Enter, as the Psion has them
            auto on = [&](int code) { return before[code >> 4] >> (code & 15) & 1; };
            m->joystick(0, on(0x71) ? 0xFFFF : on(0x70) ? 0 : 0x8000); m->joystick(1, on(0x73) ? 0xFFFF : on(0x50) ? 0 : 0x8000);
            m->fire(0, on(0x30));
            const int x = atX, y = atY;
            if (isDown) { m->joystick(0, uint16_t(65535 - std::clamp(x, 0, W - 1) * 65535 / (W - 1))); m->joystick(1, uint16_t(65535 - std::clamp(y, 0, H - 1) * 65535 / (H - 1))); }
        }
        if (m->mouse) {                              // moving the pen moves it. A tap's the left button, and Ctrl or Shift with one the others
            const int x = atX, y = atY;
            const bool down = isDown;
            if (down && penWas) { m->mouseMoved(x - penX, penY - y); moved += std::abs(x - penX) + std::abs(y - penY); }
            if (down && !penWas) { moved = 0; penAt = m->fields; }
            if (!down && penWas && moved < 5 && m->fields - penAt < 20) { press = 5; which = ctrl ? 2 : shift ? 4 : 1; }
            if (press) press--;
            m->mouseButtons(press ? which : 0);
            penWas = down; penX = x; penY = y;
        }
        if (tapFor) { tapFor--; m->key(tapping, tapFor > 1); }
    }
    // Two fields down, and two up.
    void paste() {
        if (typing.empty()) return;
        int k; bool s;
        const uint32_t c = uint8_t(typing[typed_]);
        const bool there = c == '\n' ? (k = Machine::RETURN, s = false, true) : Machine::keyFor(c, k, s);
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) s = m->lights(0) == (c >= 'a') ;
        if (there && m->lights(0) && c >= 'A' && c <= 'Z') s = false;
        if (typePause == 0 && there) { m->key(k, true); typeShift = s; }
        if (typePause == 2 && there) { m->key(k, false); typeShift = false; }
        if (!there || ++typePause == (c == '\n' ? 12 : 4)) { typePause = 0; if (++typed_ == typing.size()) { typing.clear(); typed_ = 0; typeShift = false; } }
    }

    void events() {
        ui::watch = [] { return true; };
        for (;;) {
            const Event e = ui::wait();
            if (e.kind == Event::DATA) break;
            if (e.kind == Event::PEN || e.kind == Event::MOVE || e.kind == Event::UP) { isDown = e.kind != Event::UP; atX = e.x; atY = e.y; continue; }
            if (e.kind != Event::KEY) continue;
            if (e.key == DO_MENU) { ui::watch = nullptr; menuHere(); return; }
            if (e.key == DO_CLIP) { if (typing.empty()) { typing = ui::clip.substr(0, 20000); typed_ = 0; typePause = 0; } continue; }
            if (isGo(e.key) && e.key != GO_MICRO) { go = e.key; break; }
        }
        ui::watch = nullptr;
    }

    // ------------------------------------------------ the menu

    enum { OPEN = 0x150000, BOOT, BREAK, KEYS, KEEP, BACK_TO, TURN, HUSH, SECOND, BLANK, MORE, ROMS, HURRY, MOUSE, REWIND };
    void menuHere() {
        hw::beep(0);
        const Item I[] = {{"Open a disc or tape\u2026", OPEN}, {"Start the disc (Shift and Break)", BOOT}, {"Break", BREAK}, {"What the arrows press\u2026", KEYS}, {"Keep this moment", KEEP}, {"Go back to the one kept", BACK_TO},
                          {picture->light ? "White on black" : "Black on white", TURN}, {quiet ? "Sound on" : "Sound off", HUSH}, {"More\u2026", MORE}, {"Home", GO_HOME}};
        int k = ui::menu(I, 10).key;
        if (k == MORE) {
            const Item J[] = {{"A disc for drive 1\u2026", SECOND}, {"New empty disc\u2026", BLANK}, {"ROMs and more memory\u2026", ROMS}, {hurry ? "At its proper speed" : "Flat out", HURRY}, {m->mouse ? "Unplug the mouse" : "An AMX mouse, moved by the pen", MOUSE}, {"Wind the tape back", REWIND}};
            k = ui::menu(J, m->tape.events.empty() ? 5 : 6).key;
        }
        switch (k) {
            case OPEN: choose(0); break;
            case SECOND: choose(1); break;
            case BOOT: if (m->discs[0].data.empty()) ask("There's no disc in", "Open one first.", "OK"); else boot(); break;
            case BREAK: m->allUp(); m->breakKey(); break;
            case KEYS: chooseKeys(); break;
            case KEEP: if (!keep(kept())) ask("It couldn't be kept", "The card may be full, locked or out of its slot.", "OK"); break;
            case BACK_TO: if (!resume(kept())) ask("There isn't one", "Keep this moment makes one for each disc.", "OK"); break;
            case TURN: picture->light = !picture->light; keepSetUp(); break;
            case HUSH: quiet = !quiet; keepSetUp(); break;
            case BLANK: blank(); break;
            case ROMS: chooseRoms(); break;
            case HURRY: hurry = !hurry; break;
            case MOUSE: m->mouse = !m->mouse; if (!m->mouse) m->mouseButtons(0); break;
            case REWIND: m->tape.at = 0; break;
            default: if (isGo(k) && k != GO_MICRO) go = k;
        }
        if (go && go != GO_HOME) {}
        begin();
    }

    void chooseKeys() {
        static const char* const SETS[][2] = {{"The BBC's own arrows", ""}, {"Z X : /   as most games have", "Z X : /"}, {"Z X : / and Space for Enter", "Z X : / SPACE"}, {", . X S   for Elite", ", . X S"}, {"A D W S", "A D W S"}, {"A joystick, which the pen is as well", "JOYSTICK"}};
        std::vector<std::string> names;
        int on = -1;
        for (auto& s : SETS) { if (arrowWords == s[1]) on = int(names.size()); names.push_back(s[0]); }
        names.push_back(on < 0 ? "Something else: " + arrowWords : "Something else\u2026");
        const int k = pick("What the arrows press", names, on < 0 ? int(names.size()) - 1 : on);
        if (k < 0) return;
        std::string w = k < 6 ? SETS[k][1] : stick ? "" : arrowWords;
        if (k == 6) for (;;) {
            if (!askWords("What the arrows press", "Left, right, up, down and Enter", w, false, "Such as: Z X : / RETURN. Others are SPACE, SHIFT, CTRL, TAB, COPY and DELETE.")) return;
            if (useKeys(w)) break;
            ask("There's one of those that isn't a key", "Put a space between them, and four or five in all.", "OK");
        }
        useKeys(w);
        keepSetUp();
    }
    bool useKeys(const std::string& words) {
        int k[5] = {Machine::LEFT, Machine::RIGHT, Machine::UP, Machine::DOWN, Machine::RETURN}, n = 0;
        stick = big(words) == "JOYSTICK";
        if (stick) { arrowWords = "JOYSTICK"; return true; }
        m->joystick(0, 0x8000); m->joystick(1, 0x8000); m->fire(0, false);
        std::string w;
        for (size_t i = 0; i <= words.size(); i++) {
            if (i < words.size() && words[i] != ' ') { w += words[i]; continue; }
            if (w.empty()) continue;
            if (n == 5 || (k[n] = keyNamed(w)) < 0) return false;
            n++; w.clear();
        }
        if (n && n < 4) return false;
        std::copy(k, k + 5, arrows);
        arrowWords = n ? words : "";
        return true;
    }

    // ------------------------------------------------ what's been chosen, for each disc

    std::string discName() const { return !tapePlace.name.empty() ? big(tapePlace.name) : places[0].name.empty() ? "-" : big(places[0].name); }
    void setUp() {
        std::string s;
        arrowWords.clear(); useKeys("");
        if (!card.read(FOLDER, SETUP, s, 65536)) return;
        for (size_t at = 0; at < s.size();) {
            const size_t e = std::min(s.find('\n', at), s.size()), t = s.find('\t', at);
            if (t < e) {
                const std::string name = s.substr(at, t - at), v = s.substr(t + 1, e - t - 1);
                if (name == "*LIGHT") picture->light = v == "1";
                else if (name == "*QUIET") quiet = v == "1";
                else if (name == "*ROMS") romWords = v;
                else if (name == discName()) useKeys(v);
            }
            at = e + 1;
        }
    }
    void keepSetUp() {
        std::string s, out = std::string("*LIGHT\t") + (picture->light ? "1" : "0") + "\n*QUIET\t" + (quiet ? "1" : "0") + "\n" + (romWords.empty() ? "" : "*ROMS\t" + romWords + "\n");
        card.read(FOLDER, SETUP, s, 65536);
        for (size_t at = 0; at < s.size();) {
            const size_t e = std::min(s.find('\n', at), s.size()), t = s.find('\t', at);
            if (t < e && s[at] != '*' && s.substr(at, t - at) != discName()) out += s.substr(at, e - at) + "\n";
            at = e + 1;
        }
        if (!arrowWords.empty()) out += discName() + "\t" + arrowWords + "\n";
        card.write(FOLDER, SETUP, out, now().dos);
    }

    // ------------------------------------------------ ROMs, tapes and the printer

    std::string romWords = "RAM";                    // what's in the sockets: RAM, for four of that, and the names of .ROM files
    static constexpr int MOST_ROMS = 8;
    std::vector<std::string> romNames() const { std::vector<std::string> l; for (size_t at = 0; at < romWords.size();) { const size_t e = std::min(romWords.find('|', at), romWords.size()); if (e > at) l.push_back(romWords.substr(at, e - at)); at = e + 1; } return l; }
    void fitRoms() {
        for (int i = 0; i < 14; i++) m->empty(i);
        int n = 13;                                  // from the top down, as the OS asks them in that order
        for (const std::string& r : romNames()) {
            if (r == "RAM") { for (int i = 4; i < 8; i++) m->fitRam(i); continue; }
            std::string s;
            if (n == 7) n = 3;
            if (n >= 0 && card.read(FOLDER, r, s, 0x4000)) m->fit(n--, s);
        }
    }
    // They're in or out by a tap, and it starts again when that's done.
    void chooseRoms() {
        const std::string was = romWords;
        for (int on = 0;;) {
            std::vector<Fat::Entry> l;
            card.list(FOLDER, l);
            std::erase_if(l, [](const Fat::Entry& e) { return e.folder || !big(e.name).ends_with(".ROM"); });
            std::sort(l.begin(), l.end(), [](const Fat::Entry& a, const Fat::Entry& b) { return big(a.name) < big(b.name); });
            std::vector<std::string> in = romNames(), names = {"That's right: start with these"};
            auto has = [&](const std::string& n) { return std::find(in.begin(), in.end(), n) != in.end(); };
            names.push_back((has("RAM") ? "In:   " : "Out: ") + std::string("64 KB of sideways RAM"));
            for (auto& e : l) names.push_back((has(e.name) ? "In:   " : "Out: ") + stem(e.name));
            if (l.empty()) names.push_back("Put .ROM files in the card's BEEB folder for more");
            const int k = pick("ROMs and more memory", names, on);
            if (k < 0) { romWords = was; return; }
            on = k;
            if (!k) break;
            if (k - 2 >= int(l.size())) continue;
            const std::string n = k == 1 ? "RAM" : l[size_t(k - 2)].name;
            if (has(n)) std::erase(in, n); else if (n != "RAM" && int(in.size()) >= MOST_ROMS + has("RAM")) { ask("There's no room for another", "Eight ROMs is the most. Take one out first.", "OK"); continue; } else in.push_back(n);
            romWords.clear(); for (auto& x : in) romWords += (romWords.empty() ? "" : "|") + x;
            if (romWords.empty()) romWords = "-";
        }
        keepSetUp(); fitRoms(); m->powerOn();
    }

    static bool isTape(const FilePlace& p) { return big(p.name).ends_with(".UEF"); }
    FilePlace tapePlace;
    // Puts one in. start: with no disc system, as there'd be no room for much with one, and starting whatever's on it.
    bool hearTape(const FilePlace& p, bool start = true) {
        writeBack(true);
        std::string s, why;
        say("Opening the tape\u2026");
        if (!card.read(p.folder, p.name, s, 1 << 20)) { ask("It couldn't be opened", p.name + " has gone, or it's bigger than a megabyte.", "OK"); return false; }
        if (s.size() > 18 && uint8_t(s[0]) == 0x1F && uint8_t(s[1]) == 0x8B) {          // most of them are squashed
            size_t at = 10; const int f = uint8_t(s[3]);
            if (f & 4) at += 2 + (uint8_t(s[10]) | size_t(uint8_t(s[11])) << 8);
            for (int bit : {8, 16}) if (f & bit) { while (at < s.size() && s[at]) at++; at++; }
            if (f & 2) at += 2;
            uint32_t n = 0; for (int i = 0; i < 4; i++) n |= uint32_t(uint8_t(s[s.size() - 4 + size_t(i)])) << i * 8;
            std::string o;
            if (at + 8 < s.size() && n < (2u << 20)) { o.resize(n); if (!inflate(reinterpret_cast<const uint8_t*>(s.data()) + at, s.size() - at - 8, reinterpret_cast<uint8_t*>(o.data()), n)) o.clear(); }
            s = std::move(o);
        }
        eject(0);
        if (!m->tape.open(s, why)) { ask("It couldn't be opened", why, "OK"); return false; }
        tapePlace = p; setUp();
        if (start) {
            fitRoms(); m->fitDiscs(false); m->powerOn();
            typing = m->tape.basic() ? "*TAPE\nCHAIN\"\"\n" : "*TAPE\n*RUN\n"; typed_ = 0; typePause = -60;
        }
        return true;
    }
    // Both of these go on the card when they've been quiet for a bit.
    size_t printedWas = 0;
    void keepPrinted(bool now_) {
        if (!m->printed.empty() && (now_ || m->printed.size() == printedWas)) {
            std::string s, t;
            for (char c : m->printed) { if (c == '\n' && !t.empty() && t.back() == '\r') { t += '\n'; continue; } t += c; }
            m->printed.clear();
            card.read(FOLDER, "Printed.txt", s, 1 << 20);
            if (!card.write(FOLDER, "Printed.txt", s + t, now().dos)) { hw::beep(0); ask("It hasn't been printed", "What the BBC printed goes in Printed.txt on the card, which may be full, locked or out of its slot.", "OK"); begin(); }
        }
        printedWas = m->printed.size();
        if (m->tape.changed && (now_ || !m->tapeRunning())) {
            if (tapePlace.name.empty()) tapePlace = {FOLDER, freshName(card, FOLDER, "Saved", ".uef")};
            m->tape.changed = false;
            if (!card.write(tapePlace.folder, tapePlace.name, m->tape.file(), now().dos)) { hw::beep(0); ask("The tape hasn't been saved", "It couldn't be put on the card, which may be full, locked or out of its slot.", "OK"); begin(); }
        }
    }

    // ------------------------------------------------ discs

    void say(const char* s) { fill(0, 0, W, H, 0); ui::text((W - width(s, BOLD)) / 2, 106, s, BOLD); }

    bool insert(int drive, const FilePlace& p) {
        Machine::Disc& d = m->discs[drive];
        writeBack(true);
        std::string s;
        say("Opening the disc\u2026");
        if (!card.read(p.folder, p.name, s, BIGGEST)) { ask("It couldn't be opened", p.name + " has gone, or it's bigger than a BBC disc can be.", "OK"); return false; }
        d = {};
        d.data.assign(s.begin(), s.end());
        d.both = big(p.name).ends_with(".DSD");
        // There's always the whole of a sector, whatever the file was like.
        if (const size_t n = (d.data.size() + 255) & ~size_t(255); n != d.data.size()) d.data.resize(n);
        places[drive] = p; sizes[drive] = uint32_t(s.size());
        trouble = false;
        if (!drive) { tapePlace = {}; m->tape = {}; setUp(); fitRoms(); m->fitDiscs(true); }
        return true;
    }
    void eject(int drive) { writeBack(true); if (!drive) { keepPrinted(true); m->tape = {}; tapePlace = {}; } m->discs[drive] = {}; places[drive] = {}; if (!drive) setUp(); }
    void boot() {                                    // as if from switching on, with Shift held
        m->powerOn();
        for (int i = 0; i < 40; i++) { m->key(Machine::SHIFT, true); m->field(); }
        m->key(Machine::SHIFT, false);
        typing.clear(); typed_ = 0; typeShift = false;
    }
    // False if there's nothing to go on with, and then go says where to.
    bool choose(int drive) {
        FilePlace p = places[drive];
        std::string note;
        for (;;) {
            int to = 0;
            switch (chooseFile(card, USE, p, to, note)) {
                case Chosen::LEAVE: if (to != GO_HOME) go = to; return false;
                case Chosen::FRESH: eject(drive); if (!drive) { fitRoms(); m->fitDiscs(true); m->powerOn(); guest = false; } return true;
                case Chosen::OPEN: if (isTape(p)) { if (hearTape(p)) { guest = false; return true; } break; } if (insert(drive, p)) { if (!drive) { boot(); guest = false; } return true; }
            }
        }
    }
    void blank() {
        std::string w = "New disc";
        if (!askWords("New empty disc", "What to call it", w) || w.empty()) return;
        std::string s(204800, char(0));
        s[262] = 3; s[263] = 0x20;                   // eight hundred sectors, and nothing on it
        const std::string name = freshName(card, FOLDER, w, ".ssd");
        if (!card.write(FOLDER, name, s, now().dos)) { ask("It couldn't be made", "A disc takes 200 KB of the card, which may be full or locked.", "OK"); return; }
        if (insert(0, {FOLDER, name})) ask("It's in drive 0", "SAVE and *CAT use it. Break isn't needed.", "OK");
    }
    // Puts what's been written to a disc on the card, once the BBC's finished with it.
    void writeBack(bool now_) {
        for (int i = 0; i < 2; i++) {
            Machine::Disc& d = m->discs[i];
            if (!d.changed || (!now_ && m->discRunning())) continue;
            bool fine = true;
            Fat::Whole w;
            if (d.data.size() <= sizes[i] && card.open(places[i].folder, places[i].name, w) && w.size == sizes[i]) {
                for (uint32_t k = 0; k * 512 < d.data.size() && fine; k++) if (d.which[k >> 3] >> (k & 7) & 1) {
                    uint8_t b[512];
                    const uint32_t at = w.at(k);
                    fine = at && card.raw(at, b, false);
                    memcpy(b, d.data.data() + k * 512, std::min<size_t>(512, d.data.size() - k * 512));
                    fine = fine && card.raw(at, b, true);
                }
                if (fine) card.touch(places[i].folder, places[i].name, now().dos);
            } else {
                fine = card.write(places[i].folder, places[i].name, std::string(d.data.begin(), d.data.end()), now().dos);
                if (fine) sizes[i] = uint32_t(d.data.size());
            }
            if (fine) { d.changed = false; memset(d.which, 0, sizeof d.which); trouble = false; }
            else if (!trouble) { trouble = true; hw::beep(0); ask("The disc hasn't been saved", "What the BBC wrote to it couldn't be put on the card, which may be full, locked or out of its slot. It'll be tried again.", "OK"); begin(); }
        }
    }

    // ------------------------------------------------ carrying on from later

    std::string kept() const { return !tapePlace.name.empty() ? stem(tapePlace.name) + ".kep" : places[0].name.empty() ? "Kept.kep" : stem(places[0].name) + ".kep"; }
    bool keep(const std::string& as) {
        writeBack(true);
        keepPrinted(true);
        std::string s = tapePlace.name.empty() ? "" : "TAPE\t" + tapePlace.folder + "\t" + tapePlace.name + "\n";
        for (auto& p : places) s += p.folder + "\t" + p.name + "\n";
        return card.write(FOLDER, as, s + m->save(), now().dos);
    }
    bool resume(const std::string& as) {
        std::string s;
        if (!card.read(FOLDER, as, s, 150000)) return false;
        size_t at = 0;
        if (!s.compare(0, 5, "TAPE\t")) {
            const size_t t = s.find('\t', 5), e = s.find('\n');
            if (t > e || e == s.npos) return false;
            const FilePlace p = {s.substr(5, t - 5), s.substr(t + 1, e - t - 1)};
            if ((p.name != tapePlace.name || p.folder != tapePlace.folder) && !hearTape(p, false)) return false;
            fitRoms(); m->fitDiscs(false);
            at = e + 1;
        } else if (!tapePlace.name.empty()) { eject(0); }
        const bool tape = at;
        if (!tape) { fitRoms(); m->fitDiscs(true); }
        FilePlace p[2];
        for (auto& x : p) {
            const size_t e = s.find('\n', at), t = s.find('\t', at);
            if (e == s.npos || t > e) return false;
            x = {s.substr(at, t - at), s.substr(t + 1, e - t - 1)};
            at = e + 1;
        }
        for (int i = 0; i < 2; i++) {
            if (p[i].name == places[i].name && p[i].folder == places[i].folder) continue;
            if (p[i].name.empty()) { if (!tape) eject(i); continue; }
            Fat::Whole w;
            if (!card.open(p[i].folder, p[i].name, w) || !insert(i, p[i])) return false;
        }
        if (!m->load(s.substr(at))) return false;
        typing.clear(); typed_ = 0; typeShift = false;
        return true;
    }
};
}

int micro(Fat& card, const char* disc) {
    std::unique_ptr<Micro> x(new Micro(card));
    return x->run(disc);
}
