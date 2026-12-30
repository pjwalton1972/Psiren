// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "reader.h"
#include "fat.h"
#include "files.h"
#include "forms.h"
#include "hardware.h"
#include "page.h"
#include "paper.h"
#include "pdfread.h"
#include "ui.h"
#include <algorithm>
#include <cstring>

std::string toRead;

namespace {
using namespace ui;
constexpr const char *FOLDER = "PDFS", *PLACES = "_PLACES";
constexpr int TOP = 24, FOOT = 220, VIEW = FOOT - TOP;
const FileUse USE = {"PDFs", FOLDER, nullptr, {{".pdf", "PDF"}}, GO_PDF, nullptr, nullptr, {"DOWNLOAD", "WORDS", "SHEETS"}};

std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }

// A bit at a time, with what's been read lately kept.
struct OnCard : pdf::Input {
    static constexpr uint32_t MANY = 64;
    Fat& card; Fat::Whole w;
    mutable uint32_t which[MANY]; mutable uint8_t held[MANY][512];
    explicit OnCard(Fat& c) : card(c) { for (auto& x : which) x = 0xFFFFFFFF; }
    uint32_t size() const override { return w.size; }
    bool read(uint32_t at, uint32_t n, char* out) const override {
        if (at > w.size || n > w.size - at) return false;
        while (n) {
            const uint32_t s = at / 512, from = at % 512, k = std::min<uint32_t>(n, 512 - from);
            uint8_t* const b = held[s % MANY];
            if (which[s % MANY] != s) { which[s % MANY] = 0xFFFFFFFF; const uint32_t q = w.at(s); if (!q || !card.raw(q, b, false)) return false; which[s % MANY] = s; }
            memcpy(out, b + from, k);
            out += k; at += k; n -= k;
        }
        return true;
    }
};
// What's on a page, kept so that it can be drawn again wherever it's moved to.
struct Kept : pages::Taker {
    struct Bit { Words w; uint32_t at; uint16_t n; };
    struct Box { int x, y, w, h; int32_t colour; };
    struct Picture { std::shared_ptr<const Document::Object> o; int x, y, w, h; };
    std::string all;
    std::vector<Bit> bits; std::vector<Box> boxes; std::vector<Picture> pictures;
    std::vector<uint32_t> order;                     // boxes and pictures, as pictures can be on boxes or under them: a picture's has its top bit set
    void words(const Words& w) override { bits.push_back({w, uint32_t(all.size()), uint16_t(std::min<size_t>(w.text.size(), 60000))}); all += w.text; all += ' '; }
    void box(int x, int y, int w, int h, int32_t c) override { order.push_back(uint32_t(boxes.size())); boxes.push_back({x, y, w, h, c}); }
    void picture(const std::shared_ptr<const Document::Object>& o, int x, int y, int w, int h) override { order.push_back(uint32_t(pictures.size()) | 1u << 31); pictures.push_back({o, x, y, w, h}); }
    void clear() { all.clear(); bits.clear(); boxes.clear(); pictures.clear(); order.clear(); }
    void draw(pages::Taker& to) const {
        for (uint32_t i : order) if (i >> 31) { const Picture& p = pictures[i & 0x7FFFFFFF]; to.picture(p.o, p.x, p.y, p.w, p.h); } else { const Box& b = boxes[i]; to.box(b.x, b.y, b.w, b.h, b.colour); }
        for (const Bit& b : bits) { Words w = b.w; w.text = std::string_view(all).substr(b.at, b.n); to.words(w); }
    }
};

class Reader {
public:
    explicit Reader(Fat& c) : card(c) {}
    int run() {
        card.makeFolder(FOLDER, now().dos);
        FilePlace place;
        std::string note;
        pages::breathe = poll;
        while (!go) {
            if (!toRead.empty()) { const size_t cut = toRead.rfind('/'); place = {toRead.substr(0, cut), toRead.substr(cut + 1)}; toRead.clear(); }
            else if (chooseFile(card, USE, place, go, note) == Chosen::LEAVE) break;
            note.clear();
            if (open(place, note)) { view(); remember(); }
            file.reset(); kept.clear(); nextKept.clear(); nextWords.clear(); nextFor = -1; page = Page(); screen.seen.clear();
        }
        letters::forget();
        return go;
    }

private:
    Fat& card;
    int go = 0;
    std::unique_ptr<pdf::File> file;
    FilePlace at;
    std::string title, head, note, sought;
    int on = 0, many = 0;                            // the page
    bool reading = false;                            // or it's as it is
    int zoom = 1;                                    // all of it at once, as wide as the screen, or closer
    // A page as it is
    Kept kept; int keptFor = -1;
    paper::Screen screen;
    int x = 0, y = 0, left = 0, wide = 0, tall = 0;  // where the top left of the screen is. left and wide: the part with anything on it
    int seenLeft = 1 << 30, seenRight = 0, highest = 0;                                       // highest: where this page starts, below its margin
    bool fresh = false;                              // it's to be shown from there
    int marked = -1, marks = 0;                      // what's been found
    // And to read
    Page page; int pageFor = -1, top = 0;
    uint32_t foundAt = 0;
    // The next one's got ready while this one's being read.
    Kept nextKept; std::string nextWords; int nextFor = -1; bool nextReading = false;


    // ------------------------------------------------ opening, and remembering

    bool open(const FilePlace& p, std::string& why) {
        at = p;
        fill(0, 0, W, H, 0);
        ui::text(24, 100, "Opening " + fitted(p.name, 480) + "\u2026");
        auto in = std::make_unique<OnCard>(card);
        if (!card.open(p.folder, p.name, in->w)) { why = "It can't be read from the card"; return false; }
        const uint32_t size = in->w.size;
        file.reset(new pdf::File);
        if (!file->open(std::move(in), why)) return false;
        std::string word;
        for (const char* wrong = ""; file->locked(); wrong = "That isn't its password") {
            word.clear();
            if (!askWords(fitted(p.name, 500).c_str(), "What's its password?", word, true, wrong)) { why.clear(); return false; }
            fill(0, 0, W, H, 0); ui::text(24, 100, "Opening it\u2026");
            if (file->unlock(word)) break;
        }
        many = file->count();
        if (many < 1) { why = "It's damaged, or it's a kind that can't be read here."; return false; }
        title = file->title();
        if (title.size() < 4 || low(title).find("untitled") != title.npos) title = p.name.substr(0, p.name.rfind('.'));
        on = 0; x = y = top = 0; fresh = true; keptFor = pageFor = nextFor = -1; seenLeft = 1 << 30; seenRight = 0; marked = -1; head.clear();
        std::string s;
        if (card.read(FOLDER, PLACES, s, 20000)) for (size_t a = 0; a < s.size();) {
            const size_t e = std::min(s.find('\n', a), s.size()); const std::string l = s.substr(a, e - a);
            a = e + 1;
            if (l.compare(0, 6, "usual ") == 0) { reading = l[6] == 'r'; continue; }
            int n[5]; size_t q = 0; bool good = true;
            for (int& v : n) { v = atoi(l.c_str() + q); q = l.find(' ', q); if (q == l.npos) { good = false; break; } q++; }
            if (good && uint32_t(n[0]) == size && l.substr(q) == at.folder + "/" + at.name) { on = std::clamp(n[1], 0, many - 1); reading = n[2]; zoom = std::clamp(n[3], 0, 3); (reading ? top : y) = std::max(0, n[4]); fresh = false; }
        }
        return true;
    }
    void remember() {
        std::string s, o = std::string("usual ") + (reading ? 'r' : 'p') + "\n";
        const std::string name = at.folder + "/" + at.name;
        Fat::Whole w; card.open(at.folder, at.name, w);
        o += std::to_string(w.size) + " " + std::to_string(on) + " " + (reading ? "1 " : "0 ") + std::to_string(zoom) + " " + std::to_string(reading ? top : y) + " " + name + "\n";
        card.read(FOLDER, PLACES, s, 20000);
        int n = 0;
        for (size_t a = 0; a < s.size() && n < 60;) { const size_t e = std::min(s.find('\n', a), s.size()); const std::string l = s.substr(a, e - a); a = e + 1; if (l.empty() || !l.compare(0, 6, "usual ") || (l.size() > name.size() && !l.compare(l.size() - name.size(), l.npos, name))) continue; o += l + "\n"; n++; }
        if (o != s) card.write(FOLDER, PLACES, o, now().dos);
    }

    // ------------------------------------------------ drawing

    void header() {
        const Now t = now();
        const char c[6] = {char('0' + t.hour / 10), char('0' + t.hour % 10), ':', char('0' + t.minute / 10), char('0' + t.minute % 10), 0};
        const std::string p = "Page " + std::to_string(on + 1) + " of " + std::to_string(many) + "    " + c;
        if (head == p) return;
        head = p;
        fill(0, 0, W, TOP - 1, 0);
        ui::text(W - 14 - width(p), 0, p);
        ui::text(10, 0, fitted(title, W - 50 - width(p), BOLD), BOLD);
        invert(0, 0, W, TOP - 1);
    }
    void foot() {
        fill(0, FOOT, W, H - FOOT, 0);
        fill(0, FOOT, W, 1, 2);
        if (!note.empty()) { const std::string s = fitted(note, W - 24, SMALL); ui::text(10, FOOT + 1, s, SMALL); ui::text(11, FOOT + 1, s, SMALL); return; }
        const char* f = reading ? "Enter shows the page itself    Space for more    Left and right turn the page    Esc" : zoom > 1 ? "Enter for just the words    Arrows move    Space for more    + and \u2013    Esc" : "Enter for just the words    Space for more    Left and right turn the page    + and \u2013    Esc";
        ui::text(10, FOOT + 1, f, SMALL, 2);
    }
    void say(const std::string& s) { note = s; foot(); }

    void need() {                                    // this page, to be shown
        if (reading ? pageFor == on : keptFor == on) return;
        header();
        if (!reading) {
            keptFor = on; marked = -1; highest = file->h;
            if (nextFor == on && !nextReading) { std::swap(kept, nextKept); nextFor = -1; } else { kept.clear(); file->page(on, kept); }
            for (auto& b : kept.bits) { seenLeft = std::min(seenLeft, b.w.x); seenRight = std::max(seenRight, b.w.x + b.w.wide); highest = std::min(highest, b.w.y - b.w.size); }
            for (auto& p : kept.pictures) { seenLeft = std::min(seenLeft, p.x); seenRight = std::max(seenRight, p.x + p.w); highest = std::min(highest, p.y); }
            for (auto& b : kept.boxes) if (b.h < file->h / 2) highest = std::min(highest, b.y);
            return;
        }
        page = Page(); pageFor = on;
        if (nextFor == on && nextReading) { page.body = std::move(nextWords); nextFor = -1; } else page.body = file->words(on);
        if (page.body.empty()) page.body = "\x01pThere are no words on this page. Enter shows it as it is.";
        page.setOut(settings.size);
    }
    void ahead() {
        if (on + 1 >= many || (nextFor == on + 1 && nextReading == reading)) return;
        nextFor = on + 1; nextReading = reading;
        nextKept.clear(); nextWords.clear();
        if (reading) nextWords = file->words(on + 1); else file->page(on + 1, nextKept);
    }
    void sizes() {
        // Across the screen goes what's got something on it, so that the letters are as big as they can be: but not the edges of a page with hardly anything.
        const int w = file->w, h = file->h, a = std::clamp(seenLeft - w / 50, 0, w), b = std::clamp(seenRight + w / 50, 0, w);
        const bool most = b - a > w / 2;
        left = most ? a : 0; const int across = most ? b - a : w;
        if (!zoom) { screen.big = VIEW - 6; screen.small = h; left = 0; }
        else { screen.big = (W - 14) * (zoom == 1 ? 2 : zoom == 2 ? 3 : 4) / 2; screen.small = across; }
        wide = screen.px(zoom ? across : w); tall = screen.px(h);
        if (fresh) { y = beginning(); fresh = false; }
        x = std::clamp(x, 0, std::max(0, wide - (W - 14)));
        y = std::clamp(y, 0, std::max(0, tall - VIEW + 6));
    }
    int beginning() const { return zoom ? std::clamp(screen.px(highest) - 12, 0, std::max(0, tall - VIEW + 6)) : 0; }
    void paper_() {
        fill(0, TOP - 1, W, FOOT - TOP + 1, 0);
        above = TOP; below = FOOT;
        if (!zoom) {                                 // as many as there's room for, with this one in the middle
            const int each = wide + 16, mid = (W - wide) / 2;
            for (int i = 0; i < 2; i++) for (int k = i; k <= W / 2 / each + 1; k++) {
                const int p = on + (i ? k : -k), at_ = mid + (i ? k : -k) * each;
                if (p < 0 || p >= many || at_ + wide > W || at_ < 0) continue;
                if (p == on) kept.draw((screen.ox = at_, screen.oy = TOP + 3, screen)); 
                frame(at_ - 1, TOP + 2, wide + 2, tall + 2, p == on ? 3 : 1);
                if (p != on) { const std::string n = std::to_string(p + 1); ui::text(at_ + (wide - width(n)) / 2, TOP + tall / 2 - 10, n, TEXT, 2); }
            }
            frame(mid - 2, TOP + 1, wide + 4, tall + 4, 3);
        } else {
            screen.ox = 4 - x - screen.px(left); screen.oy = TOP + 3 - y;
            kept.draw(screen);
            if (marked >= 0) for (int i = marked; i < marked + marks && i < int(kept.bits.size()); i++) {
                const auto& b = kept.bits[size_t(i)].w;
                const int x0 = std::max(0, screen.ox + screen.px(b.x) - 1), y0 = std::max(TOP, screen.oy + screen.px(b.y - b.size)), x1 = std::min(W, screen.ox + screen.px(b.x + b.wide) + 2), y1 = std::min(FOOT, screen.oy + screen.px(b.y + b.size / 4) + 1);
                if (x1 > x0 && y1 > y0) invert(x0, y0, x1 - x0, y1 - y0);
            }
            bar(y, tall + 6, VIEW);
        }
        above = 0; below = H;
    }
    void bar(int from, int all, int seen) {
        fill(W - 8, TOP, 8, VIEW, 0);
        if (all <= seen) return;
        const int room = VIEW - 8, h = std::max(16, room * seen / all);
        fill(W - 5, TOP + 4, 1, room, 1);
        fill(W - 7, TOP + 4 + (room - h) * std::min(from, all - seen) / (all - seen), 5, h, 2);
    }
    int furthest() const { int h = 0, i = int(page.lines.size()); while (i > 0 && h + page.lines[size_t(i - 1)].h <= VIEW - 4) h += page.lines[size_t(--i)].h; return i; }
    int bottom() const { int q = TOP + 2, i = top; while (i < int(page.lines.size()) && q + page.lines[size_t(i)].h <= FOOT) q += page.lines[size_t(i++)].h; return i; }
    void words_() {
        fill(0, TOP - 1, W, FOOT - TOP + 1, 0);
        top = std::clamp(top, 0, furthest());
        int q = TOP + 2;
        const int till = bottom();
        for (int i = top; i < till; i++) {
            const auto& l = page.lines[size_t(i)];
            page.draw(l, q, -1, -1);
            // What's been found is shown reversed.
            if (foundAt) for (uint32_t r = l.first; r < l.first + l.runs; r++) {
                const auto& u = page.runs[r]; const uint32_t a = std::max<uint32_t>(u.at, foundAt - 1), b = std::min<uint32_t>(u.at + u.size, foundAt - 1 + uint32_t(sought.size()));
                if (a >= b) continue;
                const std::string_view s = page.body;
                invert(u.x + width(s.substr(u.at, a - u.at), Page::font(u.font)), q, width(s.substr(a, b - a), Page::font(u.font)), l.h);
            }
            q += l.h;
        }
        bar(top, int(page.lines.size()), till - top);
    }
    void show() { need(); header(); if (reading) words_(); else { sizes(); paper_(); } }
    void draw() { head.clear(); fill(0, 0, W, H, 0); show(); foot(); }

    // ------------------------------------------------ getting about

    void turn(int to, bool atEnd = false) {
        to = std::clamp(to, 0, many - 1);
        if (to == on) { if (!atEnd && !reading && y != beginning()) { y = beginning(); paper_(); } return; }
        on = to; foundAt = 0;
        top = y = atEnd ? 1 << 28 : 0; fresh = !atEnd && !reading;
        show();
    }
    void swap() {
        // To much the same place.
        need();
        if (reading) { const int n = int(page.lines.size()), part = n ? top * 1000 / n : 0; reading = false; need(); if (!zoom) zoom = 1; sizes(); const int b = beginning(); y = b + part * (tall - b) / 1000; }
        else { const int b = beginning(), part = tall > b && y > b && zoom ? (y - b) * 1000 / (tall - b) : 0; reading = true; need(); top = part * int(page.lines.size()) / 1000; }
        foundAt = 0; marked = -1;
        draw();
    }
    void down(int by) {                              // by so much, and on to the next page
        if (reading) { const int was = top; top = std::clamp(top + by, 0, furthest()); if (top != was) words_(); return; }
        const int was = y; y += by; sizes(); if (y != was) paper_();
    }
    void more() {
        if (reading) { if (top >= furthest()) turn(on + 1); else down(std::max(1, bottom() - 1 - top)); }
        else if (!zoom || y >= tall - VIEW + 6) { if (on + 1 < many) { x = 0; turn(on + 1); } } else down(VIEW - 24);
    }
    void less() {
        if (reading) { if (!top) { if (on) turn(on - 1, true); return; } int h = 0, i = top; while (i > 0 && h + page.lines[size_t(i - 1)].h <= VIEW - 24) h += page.lines[size_t(--i)].h; top = std::min(i, top - 1); words_(); }
        else if (!zoom || y <= beginning()) { if (on) turn(on - 1, true); } else down(-std::min(VIEW - 24, y - beginning()));
    }
    void closer(int by) {
        if (reading) {
            const int to = std::clamp(settings.size + by, 0, 3);
            if (to == settings.size) return;
            const uint32_t from = top < int(page.lines.size()) && page.lines[size_t(top)].first < page.runs.size() ? page.runs[page.lines[size_t(top)].first].at : 0;
            settings.size = uint8_t(to); settingsChanged = true;
            page.setOut(to);
            lineAt(from);
            words_();
            return;
        }
        const int to = std::clamp(zoom + by, 0, 3);
        if (to == zoom) return;
        const int part = tall ? (y + VIEW / 2) * 1000 / tall : 0, side = wide ? (x + W / 2) * 1000 / wide : 0;
        zoom = to; sizes();
        y = part * tall / 1000 - VIEW / 2; x = side * wide / 1000 - W / 2; sizes();
        paper_(); foot();
    }
    void lineAt(uint32_t where) { top = 0; if (where) for (size_t i = 0; i < page.lines.size(); i++) if (page.lines[i].runs && page.runs[page.lines[i].first].at <= where) top = int(i); }

    void toPage() {
        std::string s;
        if (askWords("Go to a page", ("Which one, up to " + std::to_string(many) + "?").c_str(), s) && atoi(s.c_str()) > 0) turn(atoi(s.c_str()) - 1);
        draw();
    }
    void find(bool again) {
        if (!again || sought.empty()) { std::string s = sought; if (!askWords("Find", "What to look for", s) || s.empty()) { draw(); return; } sought = s; again = false; }
        const std::string what = low(sought);
        uint32_t from = again && reading ? foundAt : 0; int fromBit = again && !reading && marked >= 0 ? marked + 1 : 0;
        const int first = on;
        draw();
        bool break_ = false;
        stopNow = false;
        pages::breathe = [] { poll(); if (pressed()) stopNow = true; };
        for (int i = 0; i <= many; i++) {
            const int p = (first + i) % many;
            if (i) say("Looking: page " + std::to_string(p + 1));
            const int was = on;
            if (reading) {
                // Only set out if it's there.
                std::string t = p == pageFor ? page.body : file->words(p);
                const size_t a = low(t).find(what, from);
                if (a != std::string::npos) {
                    on = p; if (p != pageFor) { nextFor = p; nextReading = true; nextWords = std::move(t); }
                    need(); foundAt = uint32_t(a) + 1; lineAt(uint32_t(a));
                    for (int h = 0; top > 0 && h < VIEW / 3; ) h += page.lines[size_t(--top)].h;
                    note.clear(); draw(); break_ = true;
                }
            } else {
                on = p; need();
                const std::string all = low(kept.all);
                const size_t a = fromBit < int(kept.bits.size()) ? all.find(what, kept.bits[size_t(fromBit)].at) : all.npos;
                if (a != all.npos) {
                    marked = 0; while (marked + 1 < int(kept.bits.size()) && kept.bits[size_t(marked + 1)].at <= a) marked++;
                    marks = 1; while (marked + marks < int(kept.bits.size()) && kept.bits[size_t(marked + marks)].at < a + what.size()) marks++;
                    if (!zoom) zoom = 1;
                    sizes();
                    const auto& b = kept.bits[size_t(marked)].w;
                    y = screen.px(b.y) - VIEW / 2; x = screen.px(b.x - left) - W / 2;
                    note.clear(); draw(); break_ = true;
                }
            }
            if (break_) { pages::breathe = poll; return; }
            from = 0; fromBit = 0; on = was;
            if (stopNow || pressed()) { pages::breathe = poll; settle(); on = first; draw(); say("Stopped"); return; }
        }
        pages::breathe = poll;
        on = first; draw(); say("It isn't in here");
    }
    static inline bool stopNow = false;
    // Whether Esc's been pressed, without waiting.
    static bool pressed() { uint8_t k[8]; hw::keys(k); if (!(k[2] >> 6 & 1)) return false; settle(); return true; }

    Event itsMenu() {
        const Item I[] = {{reading ? "The page as it is" : "Just the words", 'r', true}, {"Go to a page\u2026", 'g', true}, {"Find\u2026", 'f', true}, {"Find it again", 'n', true}, {"Closer, or bigger", DO_BIGGER}, {"Further, or smaller", DO_SMALLER}, {"Another one", ESC}, {"Home", GO_HOME}};
        return menu(I, 8);
    }

    void view() {
        draw();
        int px = -1, py = 0, wasX = 0, wasY = 0; bool dragged = false;
        for (;;) {
            Event e = wait();
            if (e.kind == Event::TICK) { header(); if (px < 0) ahead(); continue; }
            if (e.kind == Event::PEN) {
                if (!note.empty()) { note.clear(); foot(); }
                if (e.y >= FOOT) { swap(); continue; }
                if (e.y < TOP) { toPage(); continue; }
                px = e.x; py = e.y; wasX = x; wasY = reading ? top : y; dragged = false;
                continue;
            }
            if (e.kind == Event::MOVE && px >= 0) {
                if (!dragged && std::abs(e.x - px) < 6 && std::abs(e.y - py) < 6) continue;
                dragged = true;
                if (reading) down(wasY + (py - e.y) / 14 - top); else if (zoom) { const int ox = x, oy = y; x = wasX + px - e.x; y = wasY + py - e.y; sizes(); if (x != ox || y != oy) paper_(); }
                continue;
            }
            if (e.kind == Event::UP) {
                if (px >= 0 && !dragged) {           // a tap's more, or less near the top; and at the sides of the whole page it's to those
                    if (!reading && !zoom) { const int each = wide + 16, k = (px - (W - wide) / 2 + 8 + each * 20) / each - 20; if (k) turn(on + k); else closer(1); }
                    else if (py < TOP + VIEW / 3) less(); else more();
                }
                px = -1;
                continue;
            }
            if (e.kind != Event::KEY || !e.key) continue;
            if (!note.empty()) { note.clear(); foot(); }
            if (e.key == DO_MENU) { e = itsMenu(); if (!e.key) continue; }
            if (isGo(e.key)) { if (e.key == GO_PDF) return; go = e.key; return; }
            if (e.ctrl) { switch (e.key | 32) { case 'r': swap(); break; case 'g': toPage(); break; case 'f': find(false); break; case 'n': find(true); break; } if (e.key < UP) continue; }
            switch (e.key) {
                case ESC: return;
                case ENTER: case 'r': swap(); break;
                case 'g': toPage(); break;
                case 'f': find(false); break;
                case 'n': find(true); break;
                case DO_BIGGER: case '+': case '=': closer(1); break;
                case DO_SMALLER: case '-': closer(-1); break;
                case UP: down(reading ? -2 : -40); break;
                case DOWN: down(reading ? 2 : 40); break;
                case LEFT: if (!reading && zoom > 1 && x) { x -= 120; sizes(); paper_(); } else if (reading || zoom < 2) turn(on - 1); break;
                case RIGHT: if (!reading && zoom > 1) { const int was = x; x += 120; sizes(); if (x != was) paper_(); } else turn(on + 1); break;
                case PAGEUP: case BACK: less(); break;
                case PAGEDOWN: case ' ': case TAB: more(); break;
                case HOME: x = 0; turn(0); break;
                case END: turn(many - 1); break;
            }
        }
    }
};
}

int pdfs(Fat& card) { auto r = std::make_unique<Reader>(card); return r->run(); }

bool offerToRead(const std::string& folder, const std::string& name) {
    if (name.size() < 5 || low(name.substr(name.size() - 4)) != ".pdf") return false;
    if (ask("Read it now?", fitted("\u201C" + name + "\u201D is on the card, in " + folder + ".", 420), "Read it", "Later", 0) != 0) return false;
    toRead = folder + "/" + name;
    return true;
}
