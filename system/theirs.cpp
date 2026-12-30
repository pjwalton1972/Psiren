// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "theirs.h"
#include "files.h"
#include "oncard.h"
#include "psionstore.h"
#include "ui.h"
#include <algorithm>
#include <memory>
#include <set>

using namespace ui;
namespace {
std::string many(size_t n, const char* one, const char* more) { return std::to_string(n) + " " + (n == 1 ? one : more); }
void wait_(const std::string& name) { fill(0, 0, W, H, 0); ui::text(24, 100, "Reading " + fitted(name, 480) + "\u2026"); }
std::unique_ptr<OnCard> open(Fat& card, const std::string& folder, const std::string& name) { auto in = std::make_unique<OnCard>(card); if (!card.open(folder, name, in->w)) in.reset(); return in; }
}

const char* readData(Fat& card, const std::string& folder, const std::string& name, cardfile::Index& to) {
    wait_(name);
    const auto in = open(card, folder, name);
    return in ? psion::read(*in, to) : "It can't be read from the card";
}

bool bringContacts(Fat& card, vcard::Book& book) {
    FilePlace p;
    if (!choosePsion(card, psion::CONTACTS, "There aren't any old contacts on the card", p)) return false;
    wait_(p.name);
    const auto in = open(card, p.folder, p.name);
    vcard::Book old;
    const char* why = in ? psion::read(*in, old) : "It can't be read from the card";
    if (why) { ask("Those contacts didn't open", why, "OK"); return false; }
    // Whoever's here already, with all the same about them, stays as they are.
    auto all = [](const vcard::Card& c) { std::string s = c.shown; for (auto& [k, v] : c.all()) s += "\n" + v; return s; };
    std::set<std::string> here;
    for (auto& c : book.cards) here.insert(all(c));
    std::erase_if(old.cards, [&](const vcard::Card& c) { return here.count(all(c)) > 0; });
    if (old.cards.empty()) { ask("There's nobody new", "Everyone in there is here already.", "OK"); return false; }
    if (ask(many(old.cards.size(), "person to add", "people to add"), "From " + p.name + ". Nobody who's here already is changed.", "Add them", "Don't", 0) != 0) return false;
    for (auto& c : old.cards) book.cards.push_back(std::move(c));
    book.sort();
    return true;
}

bool bringAgenda(Fat& card, calendar::Diary& diary, int today) {
    FilePlace p;
    if (!choosePsion(card, psion::AGENDA, "There isn't an old Agenda on the card", p)) return false;
    wait_(p.name);
    const auto in = open(card, p.folder, p.name);
    calendar::Diary old; std::vector<psion::ToDo> todo; int lost = 0;
    const char* why = in ? psion::read(*in, old, todo, lost) : "It can't be read from the card";
    if (why) { ask("That Agenda didn't open", why, "OK"); return false; }
    std::set<std::string> here;
    for (auto& e : diary.entries) here.insert(e.uid);
    std::erase_if(old.entries, [&](const calendar::Entry& e) { return here.count(e.uid) > 0; });
    const size_t all = old.entries.size();
    const size_t coming = size_t(std::count_if(old.entries.begin(), old.entries.end(), [&](const calendar::Entry& e) { return e.repeat != calendar::ONCE ? e.until >= today : e.day + e.days > today; }));
    bool added = false;
    if (all) {
        const std::string more = lost ? " " + many(size_t(lost), "couldn't", "couldn't") + " be made out." : "";
        const int k = coming && coming < all ? ask(many(all, "entry to add", "entries to add"), std::to_string(coming) + " of them " + (coming == 1 ? "is" : "are") + " still to come." + more, "All of them", "To come", 0) : ask(many(all, "entry to add", "entries to add"), "From " + p.name + "." + more, "Add them", "Don't", 0);
        if (k < 0 || (k == 1 && !(coming && coming < all))) return false;
        if (k == 1) std::erase_if(old.entries, [&](const calendar::Entry& e) { return e.repeat != calendar::ONCE ? e.until < today : e.day + e.days <= today; });
        for (auto& e : old.entries) diary.entries.push_back(std::move(e));
        added = true;
    } else if (todo.empty()) { ask("There's nothing new in it", lost ? many(size_t(lost), "entry couldn't be made out.", "entries couldn't be made out.") : "Everything in there is here already.", "OK"); return false; }
    // There are no lists of things to do in the diary, but Cards can have one.
    if (!todo.empty() && ask(many(todo.size(), "thing to do", "things to do"), "The diary doesn't have lists of those. Put them in Cards?", "Yes", "No", 0) == 0) {
        cardfile::Index c;
        c.columns = {{"What", cardfile::WORDS}, {"List", cardfile::WORDS}, {"Due", cardfile::DATE}, {"Priority", cardfile::NUMBER}, {"Done", cardfile::TICK}};
        for (auto& t : todo) {
            std::string due;
            if (t.due > -100000) { const calendar::Date d = calendar::dateOf(t.due); due = std::to_string(d.day) + "/" + std::to_string(d.month + 1) + "/" + std::to_string(d.year); int n; cardfile::date(due, due, n); }
            c.cards.push_back({t.what, t.list, due, std::to_string(t.priority), t.done ? "yes" : "no"});
        }
        card.makeFolder("CARDS", now().dos);
        const std::string name = freshName(card, "CARDS", "To do", ".csv");
        if (card.write("CARDS", name, c.format(), now().dos)) ask("They're in Cards", "Under \u201C" + name.substr(0, name.size() - 4) + "\u201D.", "OK");
        else ask("They couldn't be saved", "The card may be full, locked or out of its slot.", "OK");
    }
    return added;
}
