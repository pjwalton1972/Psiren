// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "speccy.h"
#include "alarms.h"
#include "fat.h"
#include "files.h"
#include "forms.h"
#include "hardware.h"
#include "ui.h"
#include "zip.h"
#include "zx/machine.h"
#include <algorithm>
#include <cstring>
#include <memory>

namespace {
using namespace ui;
using zx::Machine;
constexpr const char *FOLDER = "SPECTRUM", *LAST = "_LAST", *SETUP = "_SETUP";
constexpr uint32_t FIELD = hw::TIMER / 50;
constexpr size_t BIGGEST = 1 << 20;
const FileUse USE = {"Spectrum", FOLDER, "No tape, just the Spectrum", {{".tap", "Tape"}, {".tzx", "Tape"}, {".z80", "Snapshot"}, {".sna", "Snapshot"}, {".zip", "Zip"}}, GO_SPECTRUM};

std::string big(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = char(c - 32); return s; }
std::string stem(const std::string& s) { return s.substr(0, s.rfind('.')); }
constexpr int BOTH = 100;                            // CAPS SHIFT and SYMBOL SHIFT at once; and 101 to 104 are the Spectrum's own arrows, with CAPS SHIFT
const int ARROWS[5] = {20 + 4, 25 + 2, 25 + 3, 25 + 4, Machine::ENTER};              // 5, 8, 7 and 6

// Which of the Spectrum's keys a word means: a letter, or a name. -1 if it's none of them.
int keyNamed(const std::string& w) {
    static const struct { const char* name; int key; } NAMED[] = {{"SPACE", Machine::SPACE}, {"ENTER", Machine::ENTER}, {"RETURN", Machine::ENTER}, {"SHIFT", Machine::CAPS}, {"CAPS", Machine::CAPS}, {"SYMBOL", Machine::SYMBOL}};
    const std::string b = big(w);
    for (auto& n : NAMED) if (b == n.name) return n.key;
    size_t i = 0; int k, with;
    if (b.empty()) return -1;
    const uint32_t c = next(b, i);
    return i == b.size() && Machine::keyFor(c >= 'A' && c <= 'Z' ? c + 32 : c, k, with) && with < 0 ? k : -1;
}

class Speccy {
public:
    explicit Speccy(Fat& c) : card(c) {}

    int run(const char* file) {
        m.reset(new Machine);
        card.makeFolder(FOLDER, now().dos);
        setUp();
        const bool capsWas = caps;
        if (file) {
            const std::string s = file; const size_t cut = s.rfind('/');
            open({cut == s.npos ? "" : s.substr(0, cut), s.substr(cut + 1)});
            guest = true;
        } else if (!resume(LAST) && !choose()) return go ? go : GO_HOME;
        begin();
        while (!go) turn();
        hw::beep(0);
        keepSaved();
        if (!guest) keep(LAST);
        caps = capsWas;
        return go;
    }

private:
    Fat& card;
    std::unique_ptr<Machine> m;
    int go = 0;
    bool guest = false, quiet = false;
    FilePlace place;

    // ------------------------------------------------ time

    uint32_t due = 0, heard = 0;
    int undrawn = 0, beats = 0;

    void begin() {
        settle();
        hw::keys(before);
        for (auto& h : held) h = {};
        m->allUp();
        for (int c = 0; c < 8; c++) ignored[c] = before[c];
        memset(hw::screen, 0, size_t(hw::LINE * hw::HEIGHT));
        m->show(hw::screen, true);
        due = hw::ticks();
        heard = 0; hw::beep(0);
        caps = m->capsLock();
    }
    void turn() {
        keys();
        m->field();
        due += FIELD;
        if (const uint32_t h = quiet ? 0 : m->hertz(); h != heard) hw::beep(heard = h);
        // While it's listening to a tape there's no waiting, and it's only drawn now and then.
        if (m->loading()) {
            if (++undrawn >= 25) { undrawn = 0; m->show(hw::screen); }
            due = hw::ticks();
            if (hw::tick()) beat();
            return;
        }
        const int32_t ahead = int32_t(due - hw::ticks());
        // Every other one's drawn, if there's time, and one in six whether there is or not.
        if (++undrawn >= 2 && (ahead > 0 || undrawn >= 6)) { undrawn = 0; m->show(hw::screen); }
        if (ahead < -int32_t(hw::TIMER / 4)) due = hw::ticks();              // it's too far behind to catch up
        for (;;) {
            if (hw::tick()) { beat(); if (go) return; }
            if (int32_t(due - hw::ticks()) <= 0) break;
            hw::rest();
        }
    }
    void beat() {
        const bool capsBefore = caps;
        ui::looked();
        if (caps != capsBefore) { tapFor = 6; due = hw::ticks(); }
        else if (!tapFor) caps = m->capsLock();
        events();
        beats++;
        if (!(beats & 63)) { if (alarms::due()) { hw::beep(0); alarms::attend(); heard = 0; due = hw::ticks(); } keepSaved(); }
        idle(true);
    }

    // ------------------------------------------------ keys

    struct Held { int key = -1, with = -1; bool gone = false; int fields = 0; uint32_t order = 0; };        // with: a shift that it needs
    Held held[64];
    uint32_t presses = 0, rose[Machine::KEYS] = {};             // when each of the Spectrum's was last let go
    uint8_t before[8] = {}, ignored[8] = {};
    int arrows[5] = {101, 102, 103, 104, Machine::ENTER};
    std::string arrowWords;                          // the same, as they were asked for
    int tapFor = 0;

    Held means(int code, bool shift, bool fn, bool ctrl) const {
        Held h;
        auto is = [&](int k, int with = -1) { h.key = k; h.with = with; return h; };
        const int c = ui::typed(code, shift && !ctrl, fn, false);
        auto arrow = [&](int i) { return arrows[i] > BOTH ? is(ARROWS[arrows[i] - 101], Machine::CAPS) : is(arrows[i]); };
        switch (c) {
            case 0: return h;
            case ui::LEFT: return arrow(0);
            case ui::RIGHT: return arrow(1);
            case ui::UP: return arrow(2);
            case ui::DOWN: return arrow(3);
            case ENTER: return is(arrows[4]);
            case ESC: return is(Machine::SPACE, Machine::CAPS);
            case TAB: return is(Machine::CAPS, Machine::SYMBOL);
            case BACK: case FORWARD: return is(25, Machine::CAPS);
            case ' ': return is(Machine::SPACE);
        }
        int k, with;
        if (c > ' ' && c < 0x10000 && Machine::keyFor(uint32_t(c), k, with)) return is(k, with == Machine::SYMBOL ? with : -1);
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
                if (now_ >> b & 1) { if (fn && c == 4 && b == 5) continue; h = means(c << 4 | b, shift, fn, ctrl); h.order = ++presses; }
                else h.gone = true;
            }
        }
        // Each stays down for long enough to be seen.
        m->allUp();
        bool special = false;
        for (auto& h : held) {
            if (h.key < 0) continue;
            if (h.gone && h.fields >= 4) { rose[h.key] = m->fields; h = {}; continue; }
            // One that's been let go is seen to be before what came after it.
            if (!h.fields && std::any_of(held, held + 64, [&](const Held& o) { return o.key >= 0 && o.order < h.order && (o.gone || o.key == h.key); })) continue;
            // BASIC takes the same key again, too soon, for the one that was there before.
            if (!h.fields && m->inRom() && m->fields - rose[h.key] < 7) continue;
            h.fields++;
            m->key(h.key, true);
            if (h.with >= 0) { m->key(h.with, true); special = true; }
        }
        if (!special) { if (shift) m->key(Machine::CAPS, true); if (ctrl) m->key(Machine::SYMBOL, true); }
        if (tapFor && --tapFor > 1) { m->key(Machine::CAPS, true); m->key(16, true); }          // CAPS LOCK
    }

    void events() {
        ui::watch = [] { return true; };
        for (;;) {
            const Event e = ui::wait();
            if (e.kind == Event::DATA) break;
            if (e.kind != Event::KEY) continue;
            if (e.key == DO_MENU) { ui::watch = nullptr; menuHere(); return; }
            if (isGo(e.key) && e.key != GO_SPECTRUM) { go = e.key; break; }
        }
        ui::watch = nullptr;
    }

    // ------------------------------------------------ the menu

    enum { OPEN = 0x150000, AGAIN, KEYS, KEEP, BACK_TO, SHAPE, TURN, HUSH, PLAY, REWIND };
    void menuHere() {
        hw::beep(0);
        const bool tape = m->tape.there();
        const Item I[] = {{"Open a tape or snapshot\u2026", OPEN}, {"Start again", AGAIN}, {"What the arrows press\u2026", KEYS}, {"Keep this moment", KEEP}, {"Go back to the one kept", BACK_TO},
                          {m->narrow ? "As wide as it's clearest" : "Its proper shape", SHAPE}, {m->light ? "As it was on a television" : "Dark and light the other way", TURN}, {quiet ? "Sound on" : "Sound off", HUSH}, {"Home", GO_HOME},
                          {m->tape.playing ? "Stop the tape" : "Play the tape", PLAY}, {"Wind the tape back", REWIND}};
        const int k = ui::menu(I, tape ? 11 : 9).key;
        switch (k) {
            case OPEN: choose(); break;
            case AGAIN: if (place.name.empty()) m->powerOn(); else open(FilePlace(place)); break;
            case KEYS: chooseKeys(); break;
            case KEEP: if (!keep(kept())) ask("It couldn't be kept", "The card may be full, locked or out of its slot.", "OK"); break;
            case BACK_TO: if (!resume(kept())) ask("There isn't one", "Keep this moment makes one for each tape.", "OK"); break;
            case SHAPE: m->narrow = !m->narrow; keepSetUp(); break;
            case TURN: m->light = !m->light; keepSetUp(); break;
            case HUSH: quiet = !quiet; keepSetUp(); break;
            case PLAY: m->tape.playing = !m->tape.playing && !m->tape.atEnd(); break;
            case REWIND: m->tape.rewind(); break;
            default: if (isGo(k) && k != GO_SPECTRUM) go = k;
        }
        begin();
    }

    void chooseKeys() {
        static const char* const SETS[][2] = {{"The Spectrum's own arrows", ""}, {"A Kempston joystick, with Enter to fire", "KEMPSTON"}, {"O P Q A, and Space for Enter", "O P Q A SPACE"}, {"A Sinclair joystick: 6 7 9 8, and 0 for Enter", "6 7 9 8 0"}, {"A Cursor joystick: 5 8 7 6, and 0 for Enter", "5 8 7 6 0"}};
        std::vector<std::string> names;
        int on = -1;
        for (auto& s : SETS) { if (arrowWords == s[1]) on = int(names.size()); names.push_back(s[0]); }
        names.push_back(on < 0 ? "Something else: " + arrowWords : "Something else\u2026");
        const int k = pick("What the arrows press", names, on < 0 ? int(names.size()) - 1 : on);
        if (k < 0) return;
        std::string w = k < 5 ? SETS[k][1] : on > 0 && on != 1 ? SETS[on][1] : arrowWords;
        if (k == 5) for (;;) {
            if (!askWords("What the arrows press", "Left, right, up, down and Enter", w, false, "Such as: Z X K M SPACE. Others are ENTER, SHIFT and SYMBOL.")) return;
            if (useKeys(w)) break;
            ask("There's one of those that isn't a key", "Put a space between them, and four or five in all.", "OK");
        }
        useKeys(w);
        keepSetUp();
    }
    bool useKeys(const std::string& words) {
        int k[5] = {101, 102, 103, 104, Machine::ENTER}, n = 0;
        if (big(words) == "KEMPSTON") { const int J[5] = {Machine::LEFT, Machine::RIGHT, Machine::UP, Machine::DOWN, Machine::FIRE}; std::copy(J, J + 5, arrows); arrowWords = "KEMPSTON"; return true; }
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

    // ------------------------------------------------ what's been chosen, for each tape

    std::string known() const { return place.name.empty() ? "-" : big(place.name); }
    void setUp() {
        std::string s;
        useKeys("");
        if (!card.read(FOLDER, SETUP, s, 65536)) return;
        for (size_t at = 0; at < s.size();) {
            const size_t e = std::min(s.find('\n', at), s.size()), t = s.find('\t', at);
            if (t < e) {
                const std::string name = s.substr(at, t - at), v = s.substr(t + 1, e - t - 1);
                if (name == "*LIGHT") m->light = v == "1";
                else if (name == "*QUIET") quiet = v == "1";
                else if (name == "*NARROW") m->narrow = v == "1";
                else if (name == known()) useKeys(v);
            }
            at = e + 1;
        }
    }
    void keepSetUp() {
        std::string s, out = std::string("*LIGHT\t") + (m->light ? "1" : "0") + "\n*QUIET\t" + (quiet ? "1" : "0") + "\n*NARROW\t" + (m->narrow ? "1" : "0") + "\n";
        card.read(FOLDER, SETUP, s, 65536);
        for (size_t at = 0; at < s.size();) {
            const size_t e = std::min(s.find('\n', at), s.size()), t = s.find('\t', at);
            if (t < e && s[at] != '*' && s.substr(at, t - at) != known()) out += s.substr(at, e - at) + "\n";
            at = e + 1;
        }
        if (!arrowWords.empty()) out += known() + "\t" + arrowWords + "\n";
        card.write(FOLDER, SETUP, out, now().dos);
    }

    // ------------------------------------------------ tapes and snapshots

    void say(const char* s) { fill(0, 0, W, H, 0); ui::text((W - width(s, BOLD)) / 2, 106, s, BOLD); }

    // One off the card, or out of a zip. start: from the beginning, rather than only putting its tape in.
    bool open(const FilePlace& p, bool start = true) {
        keepSaved();
        std::string s, name = big(p.name), why;
        say("Opening it\u2026");
        if (!card.read(p.folder, p.name, s, BIGGEST)) { ask("It couldn't be opened", p.name + " has gone, or it's bigger than a megabyte.", "OK"); return false; }
        if (name.ends_with(".ZIP")) {
            Unzip z; std::string in, out;
            if (z.open(s)) for (const char* e : {".TZX", ".TAP", ".Z80", ".SNA"}) if (in.empty()) for (size_t i = 0; i < z.count(); i++) if (std::string n(z.name(i)); big(n).ends_with(e)) { in = n; break; }
            if (in.empty() || !z.get(in, out, BIGGEST)) { ask("It couldn't be opened", "There's no tape or snapshot in that zip, or it's damaged.", "OK"); return false; }
            s = std::move(out); name = big(in);
        }
        const bool tzx = name.ends_with(".TZX");
        if (tzx || name.ends_with(".TAP")) {
            if (!m->tape.open(std::move(s), tzx, why)) { ask("It couldn't be opened", why, "OK"); return false; }
            if (start) { m->powerOn(); m->loadTape(); if (!why.empty()) ask("This may not load", why, "OK"); }
        } else {
            m->tape.close();
            if (start && !(name.ends_with(".SNA") ? m->openSna(s, why) : m->openZ80(s, why))) { ask("It couldn't be opened", why, "OK"); m->powerOn(); place = {}; return false; }
        }
        place = p;
        setUp();
        return true;
    }
    // False if there's nothing to go on with, and then go says where to.
    bool choose() {
        FilePlace p = place;
        std::string note;
        for (;;) {
            int to = 0;
            switch (chooseFile(card, USE, p, to, note)) {
                case Chosen::LEAVE: if (to != GO_HOME) go = to; return false;
                case Chosen::FRESH: keepSaved(); m->tape.close(); place = {}; setUp(); m->powerOn(); guest = false; return true;
                case Chosen::OPEN: if (open(p)) { guest = false; return true; }
            }
        }
    }
    // What the Spectrum's SAVEd goes on the end of its tape, if that's a .TAP, or on one of its own.
    void keepSaved() {
        if (m->saved.empty()) return;
        std::string s;
        const std::string more = std::move(m->saved); m->saved.clear();
        if (!big(place.name).ends_with(".TAP")) { place = {FOLDER, freshName(card, FOLDER, place.name.empty() ? "Saved" : stem(place.name), ".tap")}; m->tape.close(); keepSetUp(); }
        else card.read(place.folder, place.name, s, BIGGEST);
        if (!card.write(place.folder, place.name, s + more, now().dos)) { hw::beep(0); m->saved = more; ask("It hasn't been saved", "What the Spectrum saved couldn't be put on the card, which may be full, locked or out of its slot. It'll be tried again.", "OK"); begin(); return; }
        for (size_t at = 0; at + 2 < more.size();) { const size_t n = uint8_t(more[at]) | size_t(uint8_t(more[at + 1])) << 8; m->tape.add(more.substr(at + 2, n)); at += 2 + n; }
    }

    // ------------------------------------------------ carrying on from later

    std::string kept() const { return place.name.empty() ? "Kept.kep" : stem(place.name) + ".kep"; }
    bool keep(const std::string& as) {
        keepSaved();
        return card.write(FOLDER, as, place.folder + "\t" + place.name + "\n" + std::to_string(m->tape.place()) + "\n" + m->save(), now().dos);
    }
    bool resume(const std::string& as) {
        std::string s, why;
        if (!card.read(FOLDER, as, s, 65536)) return false;
        const size_t t = s.find('\t'), e = s.find('\n'), f = e == s.npos ? e : s.find('\n', e + 1);
        if (f == s.npos || t > e) return false;
        const FilePlace p = {s.substr(0, t), s.substr(t + 1, e - t - 1)};
        Fat::Whole w;
        if (p.name.empty()) { m->tape.close(); place = {}; setUp(); }
        else if (!card.open(p.folder, p.name, w) || !open(p, false)) return false;
        if (!m->openZ80(s.substr(f + 1), why)) { m->powerOn(); return false; }
        m->tape.goTo(size_t(strtoul(s.c_str() + e + 1, nullptr, 10)));
        return true;
    }
};
}

int speccy(Fat& card, const char* file) {
    std::unique_ptr<Speccy> x(new Speccy(card));
    return x->run(file);
}
