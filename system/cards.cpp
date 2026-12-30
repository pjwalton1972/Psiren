// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Cards: lists of anything, with whatever's wanted on each card. They're .csv files in CARDS; what kind each part is, which a
// .csv can't say, is beside them in _KINDS.
#include "cards.h"
#include "theirs.h"
#include "cardfile.h"
#include "editor.h"
#include "fat.h"
#include "files.h"
#include "finder.h"
#include "forms.h"
#include "psionfile.h"
#include "ui.h"
#include <algorithm>

namespace {
using namespace ui;
using namespace cardfile;
constexpr const char *FOLDER = "CARDS", *SAYS = "_KINDS";
constexpr int TOP = 24, FOOT = 220, HEADS = TOP + 30, FIRST = HEADS + 20, ROW = 21, ROWS = (FOOT - FIRST) / ROW, ACROSS = 5;
constexpr uint32_t MOST = 600000;
const FileUse USE = {"Cards", FOLDER, "New set of cards", {{".csv", "Cards"}}, GO_CARDS, nullptr, nullptr, {"DOCUMENTS", "DOWNLOAD"}, psion::DATA};
const char* const KIND[KINDS] = {"Words", "Several lines", "Number", "Date", "Yes or no"};
struct Start { const char* name; std::vector<Column> columns; };
const Start STARTS[] = {{"Just a name and some notes", {{"Name", WORDS}, {"Notes", LONG}}}, {"Books", {{"Title", WORDS}, {"Author", WORDS}, {"Read", TICK}, {"Notes", LONG}}}, {"Music or films", {{"Title", WORDS}, {"By", WORDS}, {"Year", NUMBER}, {"Kind", WORDS}, {"Notes", LONG}}},
    {"Things I own", {{"What", WORDS}, {"Where", WORDS}, {"Bought", DATE}, {"Cost", NUMBER}, {"Serial number", WORDS}, {"Notes", LONG}}}, {"Things I've lent", {{"What", WORDS}, {"Who to", WORDS}, {"When", DATE}, {"Back", TICK}}}, {"Recipes", {{"Name", WORDS}, {"Serves", NUMBER}, {"What's in it", LONG}, {"What to do", LONG}}}};

std::string flat(std::string s) { for (char& c : s) if (uint8_t(c) < 32) c = ' '; return s; }

class Cards {
public:
    explicit Cards(Fat& c) : card(c) {}
    int run() {
        FilePlace place; std::string say_;
        while (!go) {
            const Opening o = taken();
            toFind = o.words;
            Chosen c = Chosen::OPEN;
            if (!o.name.empty()) place = {o.folder, o.name}; else c = chooseFile(card, USE, place, go, say_);
            if (c == Chosen::LEAVE) break;
            say_.clear();
            if (c == Chosen::FRESH ? fresh(place) : open(place, say_)) view();
            index = {}; list.clear();
        }
        return go;
    }

private:
    Fat& card;
    int go = 0;
    FilePlace where;
    Index index;
    Field find;
    std::vector<uint32_t> list;                      // the ones that have been found
    int chosen = 0, first = 0;
    std::string note, head, toFind;
    int lefts[ACROSS] = {}, wides[ACROSS] = {}, across = 0;                 // the columns that there's room for

    // ------------------------------------------------ the card

    std::string mine() const { return where.folder + "/" + where.name + "\t"; }
    bool open(const FilePlace& p, std::string& why) {
        where = p; note.clear();
        std::string s;
        if (p.name.size() < 5 || low(p.name.substr(p.name.size() - 4)) != ".csv") {     // one of the Psion's own, which stays as it is
            if (const char* no = readData(card, p.folder, p.name, index)) { why = no; return false; }
            where = {FOLDER, freshName(card, FOLDER, p.name, ".csv")};
            if (!save(true)) return false;
            note = "It's in \u201C" + where.name.substr(0, where.name.size() - 4) + "\u201D now, and the Psion's own is as it was";
            return true;
        }
        if (!card.read(p.folder, p.name, s, MOST)) { why = "It's too big, or it can't be read from the card"; return false; }
        if (!index.parse(s)) { why = "There aren't any cards in it"; return false; }
        s.clear();
        card.read(FOLDER, SAYS, s, 60000);
        bool said = false;
        for (size_t a = 0; a < s.size();) {
            const size_t e = std::min(s.find('\n', a), s.size()); const std::string l = s.substr(a, e - a); a = e + 1;
            if (l.compare(0, mine().size(), mine())) continue;
            const size_t k = mine().size();
            said = true;
            if (l.size() > k + 1 && l[k] >= '0' && l[k] < '0' + KINDS) for (auto& c : index.columns) if (flat(c.name) == l.substr(k + 1)) c.kind = uint8_t(l[k] - '0');
        }
        if (!said) guess();
        return true;
    }
    // From somewhere else: what each part seems to be.
    void guess() {
        for (size_t i = 0; i < index.columns.size(); i++) {
            size_t any = 0, dates = 0, numbers = 0, ticks = 0, lines = 0;
            for (auto& c : index.cards) {
                const std::string& v = c[i]; std::string t; int d;
                if (v.empty()) continue;
                any++; dates += date(v, t, d); numbers += v.find_first_not_of("0123456789.,-") == v.npos && (v[0] != '0' || v.size() < 2 || v[1] == '.'); ticks += low(v) == "yes" || low(v) == "no"; lines += v.find('\n') != v.npos || v.size() > 90;
            }
            if (any) index.columns[i].kind = dates == any ? DATE : numbers == any ? NUMBER : ticks == any ? TICK : lines ? LONG : WORDS;
        }
    }
    bool save(bool kinds = false) {
        card.makeFolder(FOLDER, now().dos);
        bool good = card.write(where.folder, where.name, index.format(), now().dos);
        if (good && kinds) {
            std::string s, o;
            for (auto& c : index.columns) o += mine() + char('0' + c.kind) + flat(c.name) + "\n";
            card.read(FOLDER, SAYS, s, 60000);
            for (size_t a = 0; a < s.size();) { const size_t e = std::min(s.find('\n', a), s.size()); const std::string l = s.substr(a, e - a); a = e + 1; if (l.compare(0, mine().size(), mine()) && !l.empty() && o.size() < 50000) o += l + "\n"; }
            good = card.write(FOLDER, SAYS, o, now().dos);
        }
        if (!good) ask("It couldn't be saved", "The card may be full, locked or out of its slot.", "OK");
        return good;
    }
    bool fresh(FilePlace& p) {
        std::string name;
        if (!askWords("New set of cards", "What's it to be called?", name) || name.empty()) return false;
        std::vector<std::string> l; for (auto& s : STARTS) l.push_back(s.name);
        const int k = pick("What goes on each one? You can change it later", l);
        if (k < 0) return false;
        p = where = {FOLDER, freshName(card, FOLDER, name, ".csv")};
        index = {}; index.columns = STARTS[k].columns;
        return save(true);
    }

    // ------------------------------------------------ all of them

    void look() {
        std::vector<std::string> all; std::string w;
        for (char c : low(find.text) + " ") if (c == ' ') { if (!w.empty()) all.push_back(w); w.clear(); } else w += c;
        list.clear();
        for (uint32_t i = 0; i < index.cards.size(); i++) if (all.empty() || index.has(i, all)) list.push_back(i);
        chosen = std::clamp(chosen, 0, std::max(0, int(list.size()) - 1));
    }
    void measure() {
        // Each gets what it needs, up to a fair share if there's not enough.
        across = std::min<int>(ACROSS, int(index.columns.size()));
        int need[ACROSS] = {}, sum = 0;
        for (int i = 0; i < across; i++) {
            need[i] = width(index.columns[size_t(i)].name, SMALL) + 6;
            for (size_t c = 0; c < std::min<size_t>(index.cards.size(), 60); c++) need[i] = std::max(need[i], width(flat(index.cards[c][size_t(i)].substr(0, 60)), TEXT) + 4);
            need[i] = std::min(need[i] + 14, 340); sum += need[i];
        }
        const int room = W - 28;
        while (across > 2 && sum > room * 5 / 4) sum -= need[--across];
        int x = 12;
        for (int i = 0; i < across; i++) { wides[i] = sum > room ? need[i] * room / sum : i == across - 1 ? room - (x - 12) : need[i]; lefts[i] = x; x += wides[i]; }
    }
    void header() {
        const Now t = now();
        char c[8]; snprintf(c, sizeof c, "%02d:%02d", t.hour, t.minute);
        const std::string n = where.name.substr(0, where.name.rfind('.'));
        if (head == c + n) return;
        head = c + n;
        fill(0, 0, W, TOP - 1, 0);
        ui::text(10, 0, fitted(n, 500, BOLD), BOLD); ui::text(W - 14 - width(c), 0, c);
        invert(0, 0, W, TOP - 1);
    }
    void foot() {
        fill(0, FOOT, W, H - FOOT, 0); fill(0, FOOT, W, 1, 2);
        if (!note.empty()) { ui::text(10, FOOT + 1, note, SMALL); ui::text(11, FOOT + 1, note, SMALL); return; }
        ui::text(10, FOOT + 1, "+ New card", SMALL);
        const char* f = "Type to find    Enter opens    Ctrl+N new    Ctrl+D deletes    Menu for the rest    Esc";
        ui::text(W - 14 - width(f, SMALL), FOOT + 1, f, SMALL, 2);
    }
    void rows() {
        if (chosen < first) first = chosen;
        if (chosen >= first + ROWS) first = chosen - ROWS + 1;
        find.draw(8, TOP + 2, 260, !find.text.empty(), "Find");
        const std::string n = list.size() == index.cards.size() ? std::to_string(list.size()) + (list.size() == 1 ? " card" : " cards") : std::to_string(list.size()) + " of " + std::to_string(index.cards.size());
        fill(280, TOP + 2, W - 280, 26, 0); ui::text(W - 14 - width(n, SMALL), TOP + 6, n, SMALL, 2);
        fill(0, HEADS, W, 19, 0);
        for (int i = 0; i < across; i++) { const std::string v = fitted(index.columns[size_t(i)].name, wides[i] - 8, SMALL); ui::text(index.columns[size_t(i)].kind == NUMBER ? lefts[i] + wides[i] - 14 - width(v, SMALL) : lefts[i], HEADS, v, SMALL, 2); }
        fill(8, HEADS + 18, W - 16, 1, 1);
        for (int r = 0; r < ROWS; r++) {
            const int y = FIRST + r * ROW, k = first + r;
            fill(0, y, W, ROW, 0);
            if (k >= int(list.size())) { if (!r && list.empty()) ui::text(12, y + 8, index.cards.empty() ? "Nothing on a card yet. Enter makes the first one." : "None of them has that. Enter makes one that does.", TEXT, 2); continue; }
            const auto& c = index.cards[list[size_t(k)]];
            for (int i = 0; i < across; i++) {
                const std::string v = fitted(flat(c[size_t(i)].substr(0, 200)), wides[i] - 10, i ? TEXT : BOLD);
                ui::text(index.columns[size_t(i)].kind == NUMBER ? lefts[i] + wides[i] - 14 - width(v, i ? TEXT : BOLD) : lefts[i], y - 1, v, i ? TEXT : BOLD);
            }
            if (k == chosen) invert(4, y, W - 14, ROW);
        }
        const int all = int(list.size()), tall = ROWS * ROW;
        fill(W - 7, FIRST, 7, tall, 0);
        if (all > ROWS) { const int h = std::max(16, tall * ROWS / all); fill(W - 4, FIRST, 1, tall, 1); fill(W - 6, FIRST + (tall - h) * first / (all - ROWS), 5, h, 2); }
    }
    void draw() { head.clear(); fill(0, 0, W, H, 0); header(); measure(); rows(); foot(); }

    void bin() {
        if (list.empty()) return;
        const uint32_t i = list[size_t(chosen)];
        const auto was = index.cards;
        if (ask("Delete this card?", fitted("\u201C" + flat(index.cards[i][0]) + "\u201D goes for good.", 420), "Delete", "Keep it") == 0) { index.cards.erase(index.cards.begin() + i); if (!save()) index.cards = was; look(); }
        draw();
    }
    void sortBy() {
        std::vector<std::string> l; for (auto& c : index.columns) l.push_back(c.name);
        const int k = pick("Sort by", l);
        if (k >= 0) {
            const uint8_t kind = index.columns[size_t(k)].kind;
            const int d = pick("Which way?", kind == NUMBER ? std::vector<std::string>{"Smallest first", "Biggest first"} : kind == DATE ? std::vector<std::string>{"Oldest first", "Newest first"} : std::vector<std::string>{"A to Z", "Z to A"});
            if (d >= 0) { index.sort(size_t(k), d == 1); save(); chosen = 0; look(); }
        }
        draw();
    }
    // What's on each card.
    void design() {
        bool changed = false;
        const Index was = index;
        for (int on = 0;;) {
            std::vector<std::string> l;
            for (auto& c : index.columns) l.push_back(c.name + "    (" + KIND[c.kind] + ")");
            l.push_back("+ Add something");
            on = pick("What's on each card. The first few are in the list", l, on);
            if (on < 0) break;
            const size_t k = size_t(on);
            if (k == index.columns.size()) {
                std::string n;
                if (index.columns.size() >= 60 || !askWords("Add something", "What's it called?", n) || n.empty()) continue;
                const int kind = pick("What kind of thing is it?", {KIND, KIND + KINDS});
                if (kind < 0) continue;
                index.columns.push_back({n, uint8_t(kind)}); for (auto& c : index.cards) c.emplace_back();
                changed = true;
                continue;
            }
            const std::string title = "\u201C" + index.columns[k].name + "\u201D";
            const int does = pick(fitted(title, 500, BOLD).c_str(), {"Call it something else", "Change what kind it is", "Move it up", "Move it down", "Delete it"});
            const bool pickedUp = does == 2;
            switch (does) {
                case 0: { std::string n = index.columns[k].name; if (askWords("Call it something else", "Its name", n) && !n.empty()) { index.columns[k].name = n; changed = true; } break; }
                case 1: { const int kind = pick("What kind of thing is it?", {KIND, KIND + KINDS}, index.columns[k].kind); if (kind >= 0) { index.columns[k].kind = uint8_t(kind); changed = true; } break; }
                case 2: case 3: {                    // it stays chosen, so that it can go on moving
                    const size_t to = (pickedUp ? k - 1 : k + 1);
                    if (to >= index.columns.size()) break;
                    std::swap(index.columns[k], index.columns[to]); for (auto& c : index.cards) std::swap(c[k], c[to]);
                    on = int(to); changed = true;
                    break;
                }
                case 4: {
                    if (index.columns.size() < 2) { ask("There has to be something on them", "This is all that there is.", "OK"); break; }
                    size_t n = 0; for (auto& c : index.cards) n += !c[k].empty();
                    if (n && ask("Delete it from every card?", std::to_string(n) + (n == 1 ? " card has" : " cards have") + " something there, which goes for good.", "Delete", "Keep it") != 0) break;
                    index.columns.erase(index.columns.begin() + on); for (auto& c : index.cards) c.erase(c.begin() + on);
                    changed = true;
                    break;
                }
            }
        }
        if (changed && !save(true)) index = was;
        look(); draw();
    }
    void view() {
        find.set(toFind); toFind.clear(); chosen = first = 0;
        look(); draw();
        for (;;) {
            Event e = wait();
            if (e.kind == Event::TICK) { header(); continue; }
            if (e.kind == Event::PEN) {
                if (e.y >= FOOT) { if (e.x < 110) one(-1); }
                else if (e.y >= FIRST) { const int k = first + (e.y - FIRST) / ROW; if (k < int(list.size())) { chosen = k; rows(); one(int(list[size_t(k)])); } else if (list.empty()) one(-1); }
                if (go) return;
                continue;
            }
            if (e.kind != Event::KEY || !e.key) continue;
            if (!note.empty()) { note.clear(); foot(); }
            if (e.key == DO_MENU) { static const Item I[] = {{"New card", 'n', true}, {"Delete this one", 'd', true}, {"Copy what's on it", 'c', true}, {"Sort them\u2026", 's', true}, {"What's on each card\u2026", 'w', true}, {"Another set of cards", ESC}, {"Home", GO_HOME}}; e = menu(I, 7); if (!e.key) continue; if (e.key == ESC) return; }
            if (isGo(e.key)) { if (e.key != GO_CARDS) go = e.key; return; }
            if (e.key == ESC) { if (find.text.empty() || fromFind) return; find.set(""); look(); rows(); continue; }
            if (e.ctrl && e.key < 128) {
                switch (e.key | 32) {
                    case 'n': one(-1); break; case 'd': bin(); break; case 's': sortBy(); break; case 'w': design(); break;
                    case 'c': if (!list.empty()) { clip.clear(); const auto& c = index.cards[list[size_t(chosen)]]; for (size_t i = 0; i < c.size(); i++) if (!c[i].empty()) clip += (clip.empty() ? "" : "\n") + index.columns[i].name + ": " + c[i]; note = "It's been copied"; foot(); } break;
                }
                if (go) return;
                continue;
            }
            const int n = int(list.size()); int to = chosen;
            switch (e.key) {
                case UP: to--; break; case DOWN: case TAB: to++; break; case PAGEUP: to -= ROWS; break; case PAGEDOWN: to += ROWS; break; case ui::HOME: to = 0; break; case END: to = n - 1; break;
                case ENTER: one(n ? int(list[size_t(chosen)]) : -1); if (go) return; continue;
                default: if (find.key(e)) { chosen = first = 0; look(); rows(); } continue;
            }
            to = std::clamp(to, 0, std::max(0, n - 1));
            if (to != chosen) { chosen = to; rows(); }
        }
    }

    // ------------------------------------------------ one of them

    static constexpr int TALL = 30, SEEN = (FOOT - TOP - 6) / TALL;
    // Several lines, on a page of their own. True if they've changed.
    bool lines(const std::string& name, std::string& s) {
        Editor ed; ed.set(s, s.size()); ed.place(0, TOP, W, FOOT - TOP);
        fill(0, 0, W, H, 0); ui::text(10, 0, fitted(name, 500, BOLD), BOLD); invert(0, 0, W, TOP - 1);
        fill(0, FOOT, W, 1, 2); ui::text(10, FOOT + 1, "Esc when it's done", SMALL, 2);
        ed.draw(true);
        for (;;) {
            Event e = wait();
            if (e.kind == Event::PEN || e.kind == Event::MOVE) { if (e.kind == Event::PEN && (e.y >= FOOT || e.y < TOP)) break; ed.pen(e); ed.draw(true); continue; }
            if (e.kind != Event::KEY) continue;
            if (e.key == DO_MENU || e.key == DO_CLIP) { e = clipMenu(); ed.again(); ed.draw(true); if (!e.key) continue; }
            if (e.key == ESC) break;
            if (isGo(e.key)) { go = e.key; break; }
            ed.key(e); ed.draw(true);
        }
        if (ed.text == s) return false;
        s = ed.text;
        return true;
    }
    void one(int which) {
        const bool isNew = which < 0;
        auto c = isNew ? std::vector<std::string>(index.columns.size()) : index.cards[size_t(which)];
        if (isNew && list.empty() && !find.text.empty()) c[0] = find.text;
        auto was = c;
        const int n = int(index.columns.size());
        int on = 0, from = 0, left = 60;
        for (auto& k : index.columns) left = std::max(left, std::min(180, width(k.name) + 20));
        Field f; std::string wrong;
        auto kind = [&](int i) { return index.columns[size_t(i)].kind; };
        auto single = [&](int i) { return kind(i) != LONG && kind(i) != TICK; };
        auto enter = [&](int i) { on = i; if (single(i)) f.set(c[size_t(i)]); };
        auto row = [&](int i) {
            const int y = TOP + 5 + (i - from) * TALL;
            fill(0, y, W - 8, TALL, 0);
            const std::string name = fitted(index.columns[size_t(i)].name, left - 16);
            ui::text(left - 8 - width(name), y + 1, name);
            if (kind(i) == TICK) { const bool yes = low(c[size_t(i)]) == "yes"; frame(left, y + 3, 19, 19, i == on ? 3 : 2); if (i == on) frame(left - 2, y + 1, 23, 23, 3); if (yes) for (int k = 0; k < 11; k++) { fill(left + 4 + k, y + 7 + k, 2, 1, 3); fill(left + 14 - k, y + 7 + k, 2, 1, 3); } ui::text(left + 30, y + 1, yes ? "Yes" : "No", TEXT, i == on ? 3 : 2); return; }
            Field g; if (i == on && single(i)) g = f; else { g.set(flat(c[size_t(i)])); if (kind(i) == LONG) g.at = 0; }
            g.draw(left, y, kind(i) == NUMBER || kind(i) == DATE ? 200 : W - left - 20, i == on, kind(i) == DATE ? "25/12/2026" : kind(i) == LONG ? "Enter to write here" : "");
        };
        auto foot1 = [&] {
            fill(0, FOOT, W, H - FOOT, 0); fill(0, FOOT, W, 1, 2);
            if (!wrong.empty()) { ui::text(10, FOOT + 1, wrong, SMALL); ui::text(11, FOOT + 1, wrong, SMALL); return; }
            ui::text(10, FOOT + 1, kind(on) == LONG ? "Enter to write here    Ctrl+S saves    Esc leaves it as it was" : kind(on) == TICK ? "Space for yes or no    Enter saves    Esc leaves it as it was" : "Enter saves    Esc leaves it as it was    Tab and the arrows move about", SMALL, 2);
            ui::text(W - 14 - width("Save", SMALL), FOOT + 1, "Save", SMALL);
        };
        auto all = [&] {
            fill(0, 0, W, H, 0);
            ui::text(10, 0, fitted(isNew ? "New card" : flat(was[0]), 560, BOLD), BOLD);
            invert(0, 0, W, TOP - 1);
            from = std::clamp(from, std::max(0, on - SEEN + 1), on);
            for (int i = from; i < std::min(n, from + SEEN); i++) row(i);
            if (n > SEEN) { const int room = FOOT - TOP - 8, h = room * SEEN / n; fill(W - 4, TOP + 4, 1, room, 1); fill(W - 6, TOP + 4 + (room - h) * from / (n - SEEN), 5, h, 2); }
            foot1();
        };
        auto take = [&] { if (single(on)) c[size_t(on)] = f.text; };
        auto move = [&](int to) { take(); to = (to + n) % n; const int o = on; enter(to); if (to < from || to >= from + SEEN) all(); else { row(o); row(on); foot1(); } };
        // False if something isn't right.
        auto keep = [&] {
            take();
            for (int i = 0; i < n; i++) if (kind(i) == DATE && !c[size_t(i)].empty()) { std::string t; int d; if (!date(c[size_t(i)], t, d)) { move(i); wrong = "That isn't a date. Try 25/12/2026"; foot1(); return false; } c[size_t(i)] = t; }
            if (std::all_of(c.begin(), c.end(), [](const std::string& s) { return s.empty(); })) return true;
            if (c == was && !isNew) return true;
            const auto cards_ = index.cards;
            if (isNew) index.cards.push_back(c); else index.cards[size_t(which)] = c;
            if (!save()) { index.cards = cards_; all(); return false; }
            if (isNew) { find.set(""); which = int(index.cards.size()) - 1; }
            look();
            for (size_t i = 0; i < list.size(); i++) if (int(list[i]) == which) chosen = int(i);
            return true;
        };
        enter(0); all();
        for (;;) {
            Event e = wait();
            if (e.kind == Event::PEN) {
                if (e.y >= FOOT) { if (e.x > W - 90 && keep()) break; continue; }
                const int i = from + (e.y - TOP - 5) / TALL;
                if (e.y < TOP + 5 || i >= std::min(n, from + SEEN)) continue;
                const bool same = i == on;
                if (!same) move(i);
                if (kind(i) == TICK) { c[size_t(i)] = low(c[size_t(i)]) == "yes" ? "no" : "yes"; row(i); } else if (kind(i) == LONG && same) { lines(index.columns[size_t(i)].name, c[size_t(i)]); if (go) { const int g = go; go = 0; if (keep()) go = g; if (go) return; } all(); }
                continue;
            }
            if (e.kind != Event::KEY || !e.key) continue;
            if (!wrong.empty()) { wrong.clear(); foot1(); }
            if (e.key == DO_MENU || e.key == DO_CLIP) { e = clipMenu(); if (!e.key) continue; }
            if (isGo(e.key)) { if (keep()) { go = e.key; return; } continue; }
            if (e.key == ESC) break;
            if (e.ctrl && (e.key | 32) == 's') { if (keep()) break; continue; }
            if (e.key == ENTER) {
                if (kind(on) == LONG) { lines(index.columns[size_t(on)].name, c[size_t(on)]); if (go) { const int g = go; go = 0; if (keep()) { go = g; return; } } all(); continue; }
                if (keep()) break;
                continue;
            }
            if (e.key == TAB) { move(on + (e.shift ? -1 : 1)); continue; }
            if (e.key == DOWN) { move(on + 1); continue; }
            if (e.key == UP) { move(on - 1); continue; }
            if (kind(on) == TICK) { if (e.key == ' ' || e.key == LEFT || e.key == RIGHT || (e.key | 32) == 'y' || (e.key | 32) == 'n') { c[size_t(on)] = (e.key | 32) == 'y' ? "yes" : (e.key | 32) == 'n' ? "no" : low(c[size_t(on)]) == "yes" ? "no" : "yes"; row(on); } continue; }
            if (kind(on) == LONG) { if (e.key >= ' ' && e.key < UP && !e.ctrl) { c[size_t(on)] += utf8(uint32_t(e.key)); lines(index.columns[size_t(on)].name, c[size_t(on)]); if (go) { const int g = go; go = 0; if (keep()) { go = g; return; } } all(); } continue; }
            if (f.key(e)) row(on);
        }
        draw();
    }
};
}

int cards(Fat& card) { return Cards(card).run(); }
