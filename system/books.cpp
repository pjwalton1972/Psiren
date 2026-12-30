// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "books.h"
#include "ebook.h"
#include "files.h"
#include "forms.h"
#include "hardware.h"
#include "oncard.h"
#include "page.h"
#include "picture.h"
#include "ui.h"
#include "web.h"
#include <map>

std::string bookToRead;

namespace {
using namespace ui;
constexpr const char *FOLDER = "BOOKS", *PLACES = "_PLACES";
constexpr int TOP = 24, FOOT = 220, VIEW = FOOT - TOP;
const FileUse USE = {"Books", FOLDER, nullptr, {{".epub", "Book"}, {".epu", "Book"}, {".txt", "Text"}, {".html", "Web page"}, {".htm", "Web page"}}, GO_BOOKS, nullptr, nullptr, {"DOWNLOAD"}};

std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }

class Reader {
public:
    explicit Reader(Fat& c) : card(c) {}
    int run() {
        card.makeFolder(FOLDER, now().dos);
        FilePlace place;
        std::string say_;
        while (!go) {
            sought.clear();
            if (!bookToRead.empty()) {
                const size_t tab = bookToRead.find('\t');
                if (tab != bookToRead.npos) { sought = bookToRead.substr(tab + 1); bookToRead.resize(tab); }
                const size_t cut = bookToRead.rfind('/');
                place = {cut == bookToRead.npos ? "" : bookToRead.substr(0, cut), bookToRead.substr(cut + 1)}; bookToRead.clear();
            } else if (chooseFile(card, USE, place, go, say_) == Chosen::LEAVE) break;
            say_.clear();
            if (open(place, say_)) { view(); remember(); }
            file.reset(); whole = {}; page = Page(); shown.clear(); past.clear();
        }
        return go;
    }

private:
    struct Dots { int w, h; std::string dots; };
    struct Spot { int chapter; uint32_t at; };
    Fat& card;
    int go = 0;
    std::unique_ptr<ebook::File> file;
    FilePlace where;
    std::string head, note, sought;
    int on = -1;                                     // the chapter, all of which is here
    ebook::Chapter whole;
    Page page;                                       // and some of it set out: from from to to
    uint32_t from = 0, to = 0;
    int top = 0, link = -1;
    uint32_t foundAt = 0;                            // and 1 more
    std::map<int, Dots> shown;                       // its pictures that have been read. w is 0 if one can't be
    std::vector<Spot> past;
    static inline bool stopNow = false;

    // ------------------------------------------------ opening, and remembering

    bool open(const FilePlace& p, std::string& why) {
        where = p;
        fill(0, 0, W, H, 0);
        ui::text(24, 100, "Opening " + fitted(p.name, 480) + "\u2026");
        auto in = std::make_unique<OnCard>(card);
        if (!card.open(p.folder, p.name, in->w)) { why = "It can't be read from the card"; return false; }
        const uint32_t size = in->w.size;
        file.reset(new ebook::File);
        if (!file->open(std::move(in), p.name, why)) return false;
        head.clear(); note.clear(); on = -1; foundAt = 0;
        int c = 0; uint32_t at = 0;
        std::string s;
        if (card.read(FOLDER, PLACES, s, 30000)) for (size_t a = 0; a < s.size();) {
            const size_t e = std::min(s.find('\n', a), s.size()); const std::string l = s.substr(a, e - a);
            a = e + 1;
            const size_t p1 = l.find(' '), p2 = l.find(' ', p1 + 1), p3 = l.find(' ', p2 + 1);
            if (p1 == l.npos || p2 == l.npos || p3 == l.npos || l.substr(p3 + 1) != where.folder + "/" + where.name || uint32_t(atoi(l.c_str())) != size) continue;
            c = atoi(l.c_str() + p1 + 1); at = uint32_t(atoi(l.c_str() + p2 + 1));
            break;
        }
        if (load(std::clamp(c, 0, file->count() - 1))) { lay(at); return true; }
        for (int i = 0; i < file->count(); i++) if (load(i)) { lay(0); return true; }
        why = "It's damaged, or it isn't really a book.";
        return false;
    }
    void remember() {
        std::string s;
        const std::string name = where.folder + "/" + where.name;
        Fat::Whole w; card.open(where.folder, where.name, w);
        std::string o = std::to_string(w.size) + " " + std::to_string(on) + " " + std::to_string(place()) + " " + name + "\n";
        card.read(FOLDER, PLACES, s, 30000);
        int n = 0;
        for (size_t a = 0; a < s.size() && n < 100;) { const size_t e = std::min(s.find('\n', a), s.size()); const std::string l = s.substr(a, e - a); a = e + 1; if (l.empty() || (l.size() > name.size() && !l.compare(l.size() - name.size(), l.npos, name))) continue; o += l + "\n"; n++; }
        if (o != s) card.write(FOLDER, PLACES, o, now().dos);
    }

    // ------------------------------------------------ a chapter, and the part of it that's set out

    bool load(int i) {
        if (i == on) return true;
        whole = {}; page = Page(); shown.clear();
        if (!file->chapter(i, whole)) { on = -1; return false; }
        if (whole.body.empty()) whole.body = "\x01p";
        if (whole.cut) whole.body += "\n\x01p(This chapter is too long for all of it to be shown.)";
        on = i; from = to = 0; link = -1; foundAt = 0;
        return true;
    }
    // Around there, with the line that has it at the top.
    void lay(uint32_t at) {
        const std::string& b = whole.body;
        at = std::min<uint32_t>(at, uint32_t(b.size()));
        size_t a = at > 5000 ? b.rfind("\n\x01", at - 5000) : b.npos;
        a = a == b.npos ? 0 : a + 1;
        size_t e = at + 9000 < b.size() ? b.find("\n\x01", at + 9000) : b.npos;
        if (e == b.npos) e = b.size();
        from = uint32_t(a); to = uint32_t(e);
        page = Page();
        page.body = b.substr(a, e - a); page.links = whole.links;
        page.pictures.reserve(whole.pictures.size());
        for (size_t i = 0; i < whole.pictures.size(); i++) {
            const auto s = shown.find(int(i));
            const bool has = s != shown.end() && s->second.w;
            page.pictures.push_back({has ? s->second.w : 0, has ? s->second.h : 0, whole.pictures[i].alt.empty() ? "A picture" : whole.pictures[i].alt, has ? s->second.dots : ""});
        }
        page.setOut(settings.size);
        top = 0;
        for (size_t i = 0; i < page.lines.size(); i++) { const auto& l = page.lines[i]; if (l.runs && page.runs[l.first].size && from + page.runs[l.first].at <= at) top = int(i); }
        if (at <= from) top = 0;
        top = std::min(top, furthest());
    }
    uint32_t placeOf(int line) const { for (size_t i = size_t(std::max(0, line)); i < page.lines.size(); i++) { const auto& l = page.lines[i]; if (l.runs && page.runs[l.first].size) return from + page.runs[l.first].at; } return to; }
    uint32_t place() const { return top || from ? placeOf(top) : 0; }
    int furthest() const { int h = 0, i = int(page.lines.size()); while (i > 0 && h + page.lines[size_t(i - 1)].h <= VIEW - 4) h += page.lines[size_t(--i)].h; return i; }
    int bottom() const { int q = TOP + 2, i = top; while (i < int(page.lines.size()) && q + page.lines[size_t(i)].h <= FOOT) q += page.lines[size_t(i++)].h; return i; }

    // ------------------------------------------------ drawing

    std::string heading() const {
        const uint32_t at = place();
        const ebook::Heading* best = nullptr;
        for (auto& h : file->contents) if (h.chapter < on || (h.chapter == on && (h.id.empty() || whole.at(h.id) <= at + 1))) { if (!best || h.chapter >= best->chapter) best = &h; }
        return best ? best->title : file->title;
    }
    void header() {
        const Now t = now();
        char c[24]; snprintf(c, sizeof c, "%d%%    %02d:%02d", file->percent(on, end() ? uint32_t(whole.body.size()) : place(), uint32_t(whole.body.size())), t.hour, t.minute);
        const std::string s = heading() + "\t" + c;
        if (head == s) return;
        head = s;
        fill(0, 0, W, TOP - 1, 0);
        ui::text(W - 14 - width(c), 0, c);
        ui::text(10, 0, fitted(heading(), W - 50 - width(c), BOLD), BOLD);
        invert(0, 0, W, TOP - 1);
    }
    void foot() {
        fill(0, FOOT, W, H - FOOT, 0); fill(0, FOOT, W, 1, 2);
        if (!note.empty()) { const std::string s = fitted(note, W - 24, SMALL); ui::text(10, FOOT + 1, s, SMALL); ui::text(11, FOOT + 1, s, SMALL); return; }
        ui::text(10, FOOT + 1, link >= 0 ? "Enter goes there    Tab for the next one    Del comes back    Esc" : past.empty() ? "Space for more    Enter for the contents    Left and right, chapters    F finds    + and \u2013    Esc" : "Space for more    Del goes back to where you were    Enter for the contents    Esc", SMALL, 2);
    }
    void say(const std::string& s) { note = s; foot(); }
    bool end() const { return to >= whole.body.size() && top >= furthest(); }
    void words() {
        fill(0, TOP - 1, W, FOOT - TOP + 1, 0);
        int q = TOP + 2;
        for (int i = top, till = bottom(); i < till; i++) {
            const auto& l = page.lines[size_t(i)];
            page.draw(l, q, link, -1);
            if (foundAt > from) for (uint32_t r = l.first; r < l.first + l.runs; r++) {
                const auto& u = page.runs[r]; const uint32_t f = foundAt - 1 - from, a = std::max<uint32_t>(u.at, f), b = std::min<uint32_t>(u.at + u.size, f + uint32_t(sought.size()));
                if (a >= b) continue;
                const std::string_view s = page.body;
                invert(u.x + width(s.substr(u.at, a - u.at), Page::font(u.font)), q, width(s.substr(a, b - a), Page::font(u.font)), l.h);
            }
            q += l.h;
        }
        // How far through the chapter it is.
        const int all = int(whole.body.size()), room = VIEW - 8, h = std::clamp(room * 900 / std::max(900, all), 16, room);
        fill(W - 8, TOP, 8, VIEW, 0);
        if (h < room) { fill(W - 5, TOP + 4, 1, room, 1); fill(W - 7, end() ? TOP + 4 + room - h : TOP + 4 + int(int64_t(room - h) * place() / all), 5, h, 2); }
        header();
    }
    void draw() { head.clear(); fill(0, 0, W, H, 0); words(); foot(); }

    // Pictures are read once whatever's asked for has been shown.
    bool pictures() {
        for (int i = top, till = bottom(); i < till; i++) {
            const auto& l = page.lines[size_t(i)];
            if (!l.runs || l.slice >= 0 || page.runs[l.first].picture < 0) continue;
            const int n = page.runs[l.first].picture;
            if (shown.count(n)) continue;
            Dots d{0, 0, ""};
            std::string f;
            int w = 0, h = 0;
            if (file->get(whole.pictures[size_t(n)].path, f, 1000000) && picture::size(f, w, h) && w > 0 && h > 0) {
                const int room = Page::RIGHT - Page::LEFT, most = VIEW - 8;
                if (w > room) { h = std::max(1, int(int64_t(h) * room / w)); w = room; }
                if (h > most) { w = std::max(1, int(int64_t(w) * most / h)); h = most; }
                picture::Grey g;
                if (picture::read(f, w, h, g)) { const auto v = picture::shown(g, w, h); d = {w, h, std::string(v.begin(), v.end())}; }
            }
            if (shown.size() > 12) shown.clear();
            shown[n] = std::move(d);
            if (!shown[n].w) continue;
            // It's set out again with that in it, and the same words at the top.
            const bool begin = !top && !from; const uint32_t at = placeOf(top); const int was = top;
            const bool first = i == top || (i == top + 1 && !page.lines[size_t(top)].runs);
            lay(begin ? 0 : at);
            if (first && !begin) { for (size_t k = 0; k < page.lines.size(); k++) if (page.lines[k].runs && page.runs[page.lines[k].first].picture == n) { top = std::min(int(k), furthest()); break; } } else if (begin) top = 0;
            (void)was;
            words();
            return true;
        }
        return false;
    }

    // ------------------------------------------------ getting about

    void chapter(int i, bool last = false, uint32_t at = 0) {
        while (i >= 0 && i < file->count() && !load(i)) i += last ? -1 : 1;
        if (on < 0) { load(0); i = 0; }
        lay(last ? uint32_t(whole.body.size()) : at);
        if (last) top = furthest();
        link = -1;
        words(); foot();
    }
    void down(int by) {
        const int was = top; const uint32_t f = from;
        if ((by > 0 && to < whole.body.size() && top + by > furthest()) || (by < 0 && from && top + by < 1)) lay(placeOf(top));
        top = std::clamp(top + by, 0, furthest());
        if (link >= 0 && !seen(link)) { link = -1; foot(); }
        if (top != was || f != from) words();
    }
    void more() { if (end()) { if (on + 1 < file->count()) chapter(on + 1); else say("That's the end"); } else down(std::max(1, bottom() - 1 - top)); }
    void less() {
        if (!top && !from) { if (on) chapter(on - 1, true); return; }
        if (from) lay(placeOf(top));
        int h = 0, i = top;
        while (i > 0 && h + page.lines[size_t(i - 1)].h <= VIEW - 24) h += page.lines[size_t(--i)].h;
        down(std::min(i, top - 1) - top);
    }
    void bigger(int by) {
        const int s = std::clamp(settings.size + by, 0, 3);
        if (s == settings.size) return;
        const uint32_t at = place();
        settings.size = uint8_t(s); settingsChanged = true;
        lay(at); words();
    }
    bool seen(int l) const { for (int i = top, till = bottom(); i < till; i++) for (uint32_t r = page.lines[size_t(i)].first; r < page.lines[size_t(i)].first + page.lines[size_t(i)].runs; r++) if (page.runs[r].link == l) return true; return false; }
    void step(int by) {
        std::vector<int> all;
        for (int i = top, till = bottom(); i < till; i++) for (uint32_t r = page.lines[size_t(i)].first; r < page.lines[size_t(i)].first + page.lines[size_t(i)].runs; r++) if (const int l = page.runs[r].link; l >= 0 && (all.empty() || all.back() != l)) all.push_back(l);
        if (all.empty()) { say("There are no links on this part of the page"); return; }
        const int k = int(std::find(all.begin(), all.end(), link) - all.begin()), n = int(all.size());
        link = link < 0 || k == n ? all[by > 0 ? 0 : size_t(n - 1)] : k + by < 0 || k + by >= n ? -1 : all[size_t(k + by)];
        words(); foot();
    }
    void follow(int l) {
        const std::string t = whole.links[size_t(l)];
        if (t.find("://") != t.npos) {
            if (ask("Open it in Web?", fitted("It goes to " + t, 420), "Open it", "Stay here", 0) == 0) { webAddress = t; go = GO_WEB; } else draw();
            return;
        }
        int c; std::string id;
        if (!file->find(t, c, id)) { link = -1; words(); say("It doesn't go anywhere in this book"); return; }
        past.push_back({on, place()});
        if (past.size() > 50) past.erase(past.begin());
        if (!load(c)) load(past.back().chapter);
        chapter(on, false, whole.at(id));
    }
    void back() { if (past.empty()) { less(); return; } const Spot s = past.back(); past.pop_back(); chapter(s.chapter, false, s.at); }
    void contents() {
        std::vector<std::string> names;
        if (file->contents.empty()) { if (file->count() < 2) { toPart(); return; } for (int i = 0; i < file->count(); i++) names.push_back("Part " + std::to_string(i + 1)); const int k = pick(fitted(file->title, 560, BOLD).c_str(), names, on); if (k >= 0 && k != on) { past.push_back({on, place()}); chapter(k); } draw(); return; }
        int now_ = 0; const std::string h = heading();
        for (auto& c : file->contents) { if (c.title == h && c.chapter <= on) now_ = int(names.size()); names.push_back(std::string(size_t(c.deep) * 4, ' ') + c.title); }
        const int k = pick(fitted(file->title + (file->by.empty() ? "" : ", by " + file->by), 560, BOLD).c_str(), names, now_);
        if (k >= 0) { const auto& c = file->contents[size_t(k)]; past.push_back({on, place()}); if (!load(c.chapter)) load(past.back().chapter); chapter(on, false, whole.at(c.id)); }
        draw();
    }
    void toPart() {
        std::string s;
        if (askWords("Go to", "How far through, from 0 to 100?", s) && !s.empty() && s[0] >= '0' && s[0] <= '9') {
            uint32_t at = 0; const int c = file->from(atoi(s.c_str()), at);
            past.push_back({on, place()});
            if (load(c)) chapter(c, false, uint32_t(uint64_t(whole.body.size()) * at / 1000));
        }
        draw();
    }
    static bool pressed() { uint8_t k[8]; hw::keys(k); if (!(k[2] >> 6 & 1)) return false; settle(); return true; }
    void find(bool again) {
        if (!again || sought.empty()) { std::string s = sought; if (!askWords("Find", "What to look for", s) || s.empty()) { draw(); return; } sought = s; foundAt = 0; }
        const std::string what = low(sought);
        const Spot was{on, place()};
        uint32_t at = foundAt ? foundAt : was.at;
        draw();
        stopNow = false;
        for (int i = 0; i <= file->count(); i++) {
            const int c = (was.chapter + i) % file->count();
            if (i) say("Looking: " + std::to_string(i * 100 / file->count()) + "%");
            if (!load(c)) continue;
            // Paragraphs are looked through one at a time, and what's marking them isn't words.
            const size_t a = low(whole.body).find(what, at);
            if (a != std::string::npos) {
                foundAt = uint32_t(a) + 1;
                lay(uint32_t(a));
                for (int h = 0; top > 0 && h < VIEW / 3;) h += page.lines[size_t(--top)].h;
                note.clear(); draw();
                return;
            }
            at = 0;
            poll();
            if (pressed()) { chapter(was.chapter, false, was.at); draw(); say("Stopped"); return; }
        }
        chapter(was.chapter, false, was.at); draw(); say("It isn't in here");
    }

    Event itsMenu() {
        const Item I[] = {{"Contents", 'c', true}, {"Find\u2026", 'f', true}, {"Find it again", 'n', true}, {"Go to a part of it\u2026", 'g', true}, {"Bigger words", DO_BIGGER}, {"Smaller words", DO_SMALLER}, {"Another one", ESC}, {"Home", GO_HOME}};
        return menu(I, 8);
    }

    void view() {
        draw();
        if (!sought.empty()) { if (on || place()) chapter(0); find(true); }
        int px = -1, py = 0, was = 0; bool dragged = false;
        for (;;) {
            Event e = wait();
            if (go) return;
            if (e.kind == Event::TICK) { header(); if (px < 0) pictures(); continue; }
            if (e.kind == Event::PEN) {
                if (!note.empty()) { note.clear(); foot(); }
                if (e.y >= FOOT || e.y < TOP) { contents(); continue; }
                px = e.x; py = e.y; was = 0; dragged = false;
                continue;
            }
            if (e.kind == Event::MOVE && px >= 0) {
                if (!dragged && std::abs(e.y - py) < 6) continue;
                dragged = true;
                if (const int n = (py - e.y) / 14; n != was) { down(n - was); was = n; }
                continue;
            }
            if (e.kind == Event::UP) {
                if (px >= 0 && !dragged) {
                    int l = -1, q = TOP + 2;
                    for (int i = top, till = bottom(); i < till; i++) { const auto& x = page.lines[size_t(i)]; if (py >= q && py < q + x.h) for (uint32_t r = x.first; r < x.first + x.runs; r++) if (page.runs[r].link >= 0 && px >= page.runs[r].x - 4 && px < page.runs[r].x + page.runs[r].w + 4) l = page.runs[r].link; q += x.h; }
                    if (l >= 0) follow(l); else if (py < TOP + VIEW / 3) less(); else more();
                }
                px = -1;
                continue;
            }
            if (e.kind != Event::KEY || !e.key) continue;
            if (!note.empty()) { note.clear(); foot(); }
            if (e.key == DO_MENU) { e = itsMenu(); if (!e.key) continue; }
            if (isGo(e.key)) { if (e.key == GO_BOOKS) return; go = e.key; return; }
            switch (e.key < 128 && e.key >= 'A' && (e.ctrl || (e.key | 32) >= 'a') ? e.key | 32 : e.key) {
                case ESC: if (link >= 0) { link = -1; words(); foot(); break; } return;
                case ENTER: if (link >= 0) follow(link); else contents(); break;
                case 'c': contents(); break;
                case 'f': find(false); break;
                case 'n': find(true); break;
                case 'g': toPart(); break;
                case DO_BIGGER: case '+': case '=': bigger(1); break;
                case DO_SMALLER: case '-': bigger(-1); break;
                case TAB: step(e.shift ? -1 : 1); break;
                case UP: down(-2); break;
                case DOWN: down(2); break;
                case LEFT: if (place() > 200 || !on) chapter(on); else chapter(on - 1); break;
                case RIGHT: if (on + 1 < file->count()) chapter(on + 1); break;
                case PAGEUP: less(); break;
                case BACK: back(); break;
                case PAGEDOWN: case ' ': more(); break;
                case ui::HOME: chapter(0); break;
                case END: chapter(file->count() - 1, true); break;
            }
            if (go) return;
        }
    }
};
}

int books(Fat& card) { auto r = std::make_unique<Reader>(card); return r->run(); }
