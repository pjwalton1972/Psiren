// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "finder.h"
#include "books.h"
#include "cardfile.h"
#include "diary.h"
#include "document.h"
#include "book.h"
#include "fat.h"
#include "link.h"
#include "page.h"
#include "post.h"
#include "psionfile.h"
#include "reader.h"
#include "searching.h"
#include "ui.h"
#include "vcard.h"
#include <algorithm>
#include <memory>


namespace {
using namespace ui;
constexpr int TOP = 24, FOOT = 220, FIRST = TOP + 34, ROW = 27, ROWS = (FOOT - FIRST) / ROW, LEFT_ = 92;
constexpr size_t MOST = 200;

struct Hit { const char* what; int go; std::string title, about; Opening at; };
// They're here to come back to.
std::vector<Hit> hits;
std::string was, left;                               // what they're for, and what couldn't be looked in
int chosen = 0;

std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
bool ends(const std::string& s, const char* e) { const std::string_view v = e; return s.size() > v.size() && low(s.substr(s.size() - v.size())) == v; }
std::string flat(std::string s) { for (char& c : s) if (uint8_t(c) < 32) c = ' '; return s; }

class Finder {
public:
    Finder(Fat& c, DiaryFile& d) : card(c), dates(d) {}
    int run() {
        text.set(was); text.most = 80;
        draw();
        for (;;) {
            Event e = wait();
            if (stopped) { stopped = false; if (e.kind == Event::KEY && e.key == ESC) continue; }
            if (e.kind == Event::TICK) { header(); continue; }
            if (e.kind == Event::PEN) {
                if (e.y >= FIRST && e.y < FIRST + ROWS * ROW) { const int k = first + (e.y - FIRST) / ROW; if (k < int(hits.size())) { chosen = k; rows(); return open(); } }
                else if (e.y >= TOP && e.y < FIRST && e.x > W - 90) look();
                if (go) return go;
                continue;
            }
            if (e.kind != Event::KEY) continue;
            if (e.key == DO_MENU || e.key == DO_CLIP) e = clipMenu();
            if (!e.key) continue;
            if (isGo(e.key)) { if (e.key == GO_FIND) continue; return e.key; }
            const int n = int(hits.size()), old = chosen;
            switch (e.key) {
                case ESC: if (text.text.empty()) return GO_HOME; text.set(""); was.clear(); hits.clear(); left.clear(); chosen = first = 0; draw(); continue;
                case ENTER: if (text.text != was) { look(); if (go) return go; } else if (n) return open(); continue;
                case UP: chosen--; break; case DOWN: case TAB: chosen++; break;
                case PAGEUP: chosen -= ROWS; break; case PAGEDOWN: chosen += ROWS; break;
                default: if (text.key(e)) { field(); foot(); } continue;
            }
            chosen = std::clamp(chosen, 0, std::max(0, n - 1));
            if (chosen != old) rows();
        }
    }

private:
    Fat& card;
    DiaryFile& dates;
    Field text;
    int go = 0, first = 0;
    std::string head, looking;
    bool stopped = false;

    // ------------------------------------------------ looking

    // Whether to carry on. A key stops it, and is still for whatever it was for.
    bool on() {
        if (stopped) return false;
        poll();
        if (wanted()) stopped = true;
        return !stopped && hits.size() < MOST;
    }
    void in(const char* where) { looking = std::string("Looking in ") + where + "\u2026"; foot(); }
    void add(Hit h) {
        hits.push_back(std::move(h));
        if (int(hits.size()) <= ROWS) row(int(hits.size()) - 1);
    }
    void look() {
        hits.clear(); left.clear(); chosen = first = 0; stopped = false;
        Searching s(text.text);
        was = text.text;
        if (s.words.empty()) { was.clear(); draw(); return; }
        rows(); field();
        if (on()) { in("Contacts"); people(s); }
        if (on()) { in("the Diary"); diary_(s); }
        if (on()) { in("Notes"); notes_(s); }
        if (on()) { in("Cards"); cards_(s); }
        if (on()) { in("documents"); documents(s); }
        if (on()) { in("Email"); mail_(s); }
        if (on()) { in("kept pages"); web_(s); }
        if (on()) { in("Books and PDFs"); names(s); }
        if (stopped) left = "Stopped before the end";
        else if (hits.size() >= MOST) left = "That's the first " + std::to_string(MOST) + ". More words would find fewer";
        looking.clear();
        rows(); foot();
    }
    std::vector<Fat::Entry> files(const char* folder) { std::vector<Fat::Entry> l; card.list(folder, l); std::erase_if(l, [](const Fat::Entry& f) { return f.folder || f.name[0] == '_' || f.name[0] == '~'; }); std::stable_sort(l.begin(), l.end(), [](const Fat::Entry& a, const Fat::Entry& b) { return a.when > b.when; }); return l; }

    void people(Searching& s) {
        std::string f; vcard::Book b;
        if (!card.read("CONTACTS", "CONTACTS.VCF", f, 512 * 1024) || !b.parse(f)) return;
        f = std::string();
        for (auto& c : b.cards) {
            s.fresh(); s.in(c.shown);
            std::string about;
            for (auto& [k, v] : c.all()) { s.in(v); if (about.size() < 80) about += (about.empty() ? "" : "   ") + v; }
            if (s.all()) add({"Contact", GO_CONTACTS, c.shown, flat(about), {"", c.shown, "", 0, 0}});
            if (!on()) return;
        }
    }
    void diary_(Searching& s) {
        const Now t = now();
        const int today = calendar::dayOf(t.year, t.month, t.day);
        struct D { int day; const calendar::Entry* e; };
        std::vector<D> l;
        for (auto& e : dates.diary.entries) {
            s.fresh(); s.in(e.text);
            if (!s.all()) continue;
            int day = e.day;
            if (e.repeat != calendar::ONCE && day < today) for (int k = 0; k < 370; k++) if (e.isOn(today + k)) { day = today + k; break; }
            l.push_back({day, &e});
        }
        // What's to come, soonest first, and then what's been, latest first.
        std::stable_sort(l.begin(), l.end(), [&](const D& a, const D& b) { const bool x = a.day >= today, y = b.day >= today; return x != y ? x : x ? a.day < b.day : a.day > b.day; });
        for (auto& [day, e] : l) {
            const calendar::Date d = calendar::dateOf(day);
            add({"Diary", GO_DIARY, flat(e->text), std::string(DAYS[(calendar::weekday(day) + 2) % 7]) + " " + std::to_string(d.day) + " " + MONTHS[d.month] + " " + std::to_string(d.year) + (e->from >= 0 ? ", " + calendar::showTime(e->from) : ""), {"", flat(e->text), "", day, 0}});
            if (!on()) return;
        }
    }
    void notes_(Searching& s) {
        std::string f;
        for (auto& x : files("NOTES")) {
            if (!on()) return;
            if (!ends(x.name, ".txt") || !card.read("NOTES", x.name, f)) continue;
            s.fresh(); s.in(f);
            size_t a = f.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
            a = std::min(f.find_first_not_of(" \r\n", a), f.size());
            const std::string title = flat(f.substr(a, std::min<size_t>(f.find('\n', a) - a, 100)));
            if (s.all()) add({"Note", GO_NOTES, title, s.around, {"NOTES", x.name, s.words[0], 0, 0}});
        }
    }
    void cards_(Searching& s) {
        std::string f;
        for (auto& x : files("CARDS")) {
            if (!on()) return;
            cardfile::Index i;
            if (!ends(x.name, ".csv") || !card.read("CARDS", x.name, f, 600000) || !i.parse(f)) continue;
            f = std::string();
            for (auto& c : i.cards) {
                s.fresh();
                std::string about;
                for (auto& v : c) { s.in(v); if (&v != &c[0] && !v.empty() && about.size() < 120) about += (about.empty() ? "" : "   ") + v; }
                if (s.all()) add({"Card", GO_CARDS, flat(c[0].empty() ? about : c[0]), "In " + x.name.substr(0, x.name.size() - 4) + (about.empty() ? "" : ":  " + flat(about)), {"CARDS", x.name, was, 0, 0}});
                if (!on()) return;
            }
        }
    }
    static void words(Searching& s, const std::vector<Document::Para>& l) { for (auto& p : l) { s.in(p.text); if (p.object) for (auto& r : p.object->table.rows) for (auto& c : r) words(s, c.paras); } }
    void documents(Searching& s) {
        std::string f;
        size_t missed = 0;
        for (const char* folder : {"WORDS", "SHEETS", "DOCUMENTS", "DOWNLOAD"}) for (auto& x : files(folder)) {
            if (!on()) return;
            const bool sheet = ends(x.name, ".xlsx") || ends(x.name, ".ods") || ends(x.name, ".csv"), word = ends(x.name, ".docx") || ends(x.name, ".odt") || (ends(x.name, ".txt") && std::string_view(folder) != "DOWNLOAD");
            const bool plain = x.name.find('.') == x.name.npos;
            uint32_t kind = 0;
            if (!sheet && !word) { if (!plain || !card.read(folder, x.name, f, 16) || !(kind = psion::kindOf(f))) continue; }
            s.fresh(); s.in(x.name);
            std::string about = "In " + std::string(folder);
            if (!s.all()) {
                s.fresh();
                bool good = x.size < Fat::BIGGEST && card.read(folder, x.name, f);
                if (good && kind == psion::WORD) { auto d = std::make_unique<Document>(); good = !psion::read(f, *d); f = std::string(); if (good) words(s, d->paras); }
                else if (good && kind == psion::SHEET) { auto b = std::make_unique<Book>(); good = !psion::read(f, *b); f = std::string(); if (good) for (auto& t : b->tables) for (auto& [k, c] : t.cells) if (c.type == Book::WORDS) s.in(c.words()); }
                else if (good && !kind) good = searchFile(s, x.name, f);
                f = std::string();
                missed += !good;
                about = s.around;
            }
            if (s.all()) add({sheet || kind == psion::SHEET ? "Sheet" : "Document", sheet || kind == psion::SHEET ? GO_SHEET : GO_WORDS, x.name, about, {folder, x.name, s.words[0], 0, 0}});
        }
        if (missed) left = std::to_string(missed) + (missed == 1 ? " document" : " documents") + " couldn't be looked in: locked, or too big";
    }
    void mail_(Searching& s) {
        Post post(card);
        post.load();
        for (auto& b : post.boxes) for (auto& m : b.messages) {
            if (!on()) return;
            if (m.hidden()) continue;
            s.fresh(); s.in(m.subject); s.in(m.who); s.in(m.address);
            std::string about = m.who.empty() ? m.address : m.who;
            if (!s.all()) {
                Post::Whole w; std::string body; Page p;
                if (post.read(b, m.uid, w) && unpack(w.page, 0, 240000, body)) { w.page = std::string(); if (p.parse(body)) { body = std::string(); searchPage(s, p.body); } }
                if (!s.around.empty()) about += ":  " + s.around;
            }
            if (s.all()) add({"Email", GO_MAIL, m.subject.empty() ? "No subject" : flat(m.subject), flat(about), {"", b.account + "/" + b.folder, s.words[0], 0, m.uid}});
        }
    }
    void web_(Searching& s) {
        std::string l, f;
        card.read("WEB", "WEB.TXT", l, 200000);
        for (size_t a = 0; a < l.size();) {
            if (!on()) return;
            const size_t e = std::min(l.find('\n', a), l.size());
            std::string x = l.substr(a, e - a); a = e + 1;
            while (!x.empty() && x.back() == '\r') x.pop_back();
            const bool page = !x.compare(0, 5, "page\t"), mark = !x.compare(0, 5, "mark\t") || !x.compare(0, 6, "later\t");
            if (!page && !mark) continue;
            x.erase(0, x.find('\t') + 1);
            const std::string title = x.substr(0, x.find('\t')); x.erase(0, title.size() + 1);
            const std::string where = x.substr(0, x.find('\t'));
            s.fresh(); s.in(title); if (mark) s.in(where);
            std::string about = mark ? where : "On the card";
            if (page && !s.all() && card.read("WEB", where, f, 600000) && f.size() > 8) {
                std::string body; Page p;
                size_t size = 0; for (size_t i = 0; i < 4; i++) size |= size_t(uint8_t(f[4 + i])) << i * 8;
                if (size <= f.size() - 8 && unpack(f.substr(8, size), 0, 600000, body)) { f = std::string(); if (p.parse(body)) { body = std::string(); searchPage(s, p.body); about = s.around; } }
            }
            if (s.all()) add({mark ? "Bookmark" : "Web page", GO_WEB, title, about, {"WEB", where, s.words[0], 0, 0}});
        }
    }
    void names(Searching& s) {
        for (const char* folder : {"BOOKS", "PDFS", "DOWNLOAD"}) for (auto& x : files(folder)) {
            if (!on()) return;
            const bool pdf = ends(x.name, ".pdf"), book = ends(x.name, ".epub") || ends(x.name, ".epu") || (std::string_view(folder) == "BOOKS" && !pdf);
            if (!pdf && !book) continue;
            s.fresh(); s.in(x.name);
            if (s.all()) add({pdf ? "PDF" : "Book", pdf ? GO_PDF : GO_BOOKS, x.name, "In " + std::string(folder), {folder, x.name, "", 0, 0}});
        }
    }

    int open() {
        const Hit& h = hits[size_t(chosen)];
        if (h.go == GO_PDF) toRead = h.at.folder + "/" + h.at.name;
        else if (h.go == GO_BOOKS) bookToRead = h.at.folder + "/" + h.at.name;
        else opening = h.at;
        fromFind = true;
        return h.go;
    }

    // ------------------------------------------------ drawing

    void header() {
        const Now t = now();
        const char c[6] = {char('0' + t.hour / 10), char('0' + t.hour % 10), ':', char('0' + t.minute / 10), char('0' + t.minute % 10), 0};
        if (head == c) return;
        head = c;
        fill(0, 0, W, TOP - 1, 0);
        ui::text(10, 0, "Find", BOLD); ui::text(W - 14 - width(c), 0, c);
        invert(0, 0, W, TOP - 1);
    }
    void field() {
        fill(0, TOP, W, FIRST - TOP, 0);
        text.draw(10, TOP + 3, W - 104, true, "Words to look for, anywhere on the card");
        frame(W - 84, TOP + 3, 74, 26, 3); ui::text(W - 47 - width("Find") / 2, TOP + 5, "Find");
    }
    void foot() {
        fill(0, FOOT, W, H - FOOT, 0); fill(0, FOOT, W, 1, 2);
        const int n = int(hits.size());
        const std::string s = !looking.empty() ? looking : !left.empty() ? left : was.empty() ? "Notes, diary, contacts, cards, documents, email and more" : n ? std::to_string(n) + (n == 1 ? " thing" : " things") : "";
        ui::text(10, FOOT + 1, fitted(s, 400, SMALL), SMALL);
        const char* f = !looking.empty() ? "Esc stops" : n && text.text == was ? "Enter opens    Esc clears" : "Enter looks    Esc home";
        ui::text(W - 14 - width(f, SMALL), FOOT + 1, f, SMALL, 2);
    }
    void row(int k) {
        const int y = FIRST + (k - first) * ROW;
        fill(0, y, W - 8, ROW, 0);
        if (k >= int(hits.size())) return;
        const Hit& h = hits[size_t(k)];
        ui::text(12, y + 2, h.what, SMALL, 2);
        const std::string t = fitted(h.title, 250, BOLD);
        ui::text(LEFT_, y + 1, t, BOLD);
        const int x = LEFT_ + std::max(width(t, BOLD), 130) + 14;
        ui::text(x, y + 2, fitted(h.about, W - 16 - x, SMALL), SMALL, k == chosen ? 3 : 2);
        if (k == chosen) invert(6, y, W - 16, ROW - 1);
    }
    void rows() {
        if (chosen < first) first = chosen;
        if (chosen >= first + ROWS) first = chosen - ROWS + 1;
        for (int i = 0; i < ROWS; i++) row(first + i);
        const int n = int(hits.size()), tall = ROWS * ROW;
        fill(W - 7, FIRST, 7, tall, 0);
        if (n > ROWS) { const int h = std::max(16, tall * ROWS / n); fill(W - 4, FIRST, 1, tall, 1); fill(W - 6, FIRST + (tall - h) * first / (n - ROWS), 5, h, 2); }
        if (!n && !was.empty() && looking.empty()) { const char* t = "None of that anywhere"; ui::text((W - width(t, BOLD)) / 2, 110, t, BOLD); }
    }
    void draw() { head.clear(); fill(0, 0, W, H, 0); header(); field(); rows(); foot(); }
};
}

int finder(Fat& card, DiaryFile& dates) { return Finder(card, dates).run(); }
