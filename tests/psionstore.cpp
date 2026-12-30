// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Files that EPOC's own Agenda, Contacts and Data made (on a 5mx in the emulator, from what was typed into them).
#include "../system/hardware.h"
#include "../system/psionstore.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

namespace hw {
static uint8_t dots[LINE * HEIGHT + 64];
uint8_t* screen = dots;
void rest() {}
bool tick() { return true; }
uint32_t clock() { return 1; }
uint32_t ticks() { return 0; }
void keys(uint8_t c[8]) { memset(c, 0, 8); }
bool off(uint32_t) { return false; }
void beep(uint32_t) {}
bool charging() { return true; }
bool penDown() { return false; }
bool pen(int&, int&) { return false; }
}
static void need(bool ok, const char* what) { if (!ok) { printf("wrong: %s\n", what); exit(1); } }
struct Held : pdf::Input {
    std::string s;
    uint32_t size() const override { return uint32_t(s.size()); }
    bool read(uint32_t at, uint32_t n, char* out) const override { if (at > s.size() || n > s.size() - at) return false; memcpy(out, s.data() + at, n); return true; }
};
static std::string in;
static Held file(const char* n) { std::ifstream f(in + n, std::ios::binary); Held h; h.s.assign(std::istreambuf_iterator<char>(f), {}); need(!h.s.empty(), n); return h; }
static bool has(const std::string& s, const char* what) { return s.find(what) != s.npos; }
struct Read { calendar::Diary d; std::vector<psion::ToDo> todo; int lost = 0; std::string all; };
static Read agenda(const char* n) { Read r; const Held h = file(n); need(psion::storeOf(h.s.substr(0, 16)) == psion::AGENDA && !psion::read(h, r.d, r.todo, r.lost) && !r.lost, n); r.all = r.d.format(0); return r; }

int main(int, char** argv) {
    in = std::string(argv[1]) + "/";
    using namespace calendar;
    cardfile::Index c;
    need(!psion::read(file("data"), c) && c.columns.size() == 8 && c.columns[0].name == "Name/Subject" && c.columns[5].kind == cardfile::DATE && c.columns[6].kind == cardfile::TICK && c.columns[7].kind == cardfile::LONG, "what's in Data");
    need(c.cards.size() == 3 && c.cards[0] == std::vector<std::string>{"Alpha", "www.alpha.org", "First note", "100", "3.25", "01/01/1999", "yes", "A longer memo"} && c.cards[2][0] == "Gamma" && c.cards[2][3] == "-100", "its cards");
    vcard::Book b;
    need(!psion::read(file("contacts"), b) && b.cards.size() == 1, "a contact");
    const std::string v = b.format();
    for (const char* x : {"N:Baker;Anna;;;", "FN:Anna Baker", "ORG:Acme", "TITLE:Boss", "ADR;TYPE=HOME:;;Road1;Leeds;Yorks;LS1;England", "ADR;TYPE=WORK:;;Works;Hull;Humber;HU1;UK", "TEL;TYPE=CELL:07700900001", "TEL;TYPE=HOME:0151111", "TEL;TYPE=WORK,FAX:0161333", "EMAIL;TYPE=INTERNET,WORK:anna@acme.org", "URL:www.acme.org", "BDAY:1999-01-01", "NOTE:Some_notes"}) need(has(v, x), x);
    need(!psion::read(file("many"), b) && b.cards.size() == 36, "36 of them");
    need(!psion::read(file("names"), b) && b.cards.size() == 2 && has(b.format(), "N:Multi;Zed;extra;07002;") && !has(b.format(), "Keep"), "one that had been deleted");

    Read r = agenda("kinds");
    need(r.d.entries.size() == 3 && r.todo.size() == 1 && r.todo[0].what == "Task" && r.todo[0].list == "To-do list" && r.todo[0].priority == 1 && !r.todo[0].done && r.todo[0].due < -100000, "each kind");
    need(r.d.entries[0].text == "Event" && r.d.entries[0].days == 2 && r.d.entries[0].day == dayOf(1999, 0, 1) && r.d.entries[1].from < 0 && r.d.entries[2].repeat == YEARLY, "days");
    r = agenda("repeats");
    for (const char* x : {"FREQ=DAILY;INTERVAL=3;UNTIL=19990113", "FREQ=WEEKLY;INTERVAL=2;BYDAY=MO,FR", "FREQ=MONTHLY;BYDAY=1FR", "FREQ=YEARLY", "FREQ=MONTHLY;INTERVAL=12;BYDAY=1FR"}) need(has(r.all, x), x);
    r = agenda("due"); need(r.todo[0].due == dayOf(1999, 0, 5) && r.todo[0].priority == 3, "when something's due");
    r = agenda("alarm"); need(r.d.entries[0].alarm == 1530 && r.d.entries[0].from == 540 && r.d.entries[0].to == 600, "an alarm");
    r = agenda("except"); need(r.d.entries[0].except == std::vector<int>{dayOf(1999, 0, 4)}, "a day that it's not on");
    need(agenda("bold").d.entries[0].text == "Boldmorebbb", "words that aren't all plain");
    need(agenda("long").d.entries[0].text.size() == 200, "a lot of words");
    r = agenda("big"); need(r.d.entries.size() == 80 && r.d.entries[79].text == "F80_other_words_here_80" && r.d.entries[79].day == dayOf(1999, 0, 1) + 158, "80 of them, in over 16 KB");
    need(agenda("bigger").d.entries.size() == 75, "and more, each with its words elsewhere");

    // However damaged, they do no harm.
    srand(1);
    for (const char* n : {"data", "contacts", "names", "kinds", "repeats", "bold", "long", "except"}) for (int i = 0; i < 600; i++) {
        Held h = file(n);
        for (int k = rand() % 10 + 1; k--;) h.s[16 + size_t(rand()) % (h.s.size() - 16)] = char(rand());
        if (!(i % 6)) h.s.resize(32 + size_t(rand()) % (h.s.size() - 32));
        Read x; vcard::Book y; cardfile::Index z;
        psion::read(h, x.d, x.todo, x.lost); psion::read(h, y); psion::read(h, z);
    }
    puts("all as EPOC has it");
}
