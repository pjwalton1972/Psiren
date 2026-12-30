// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// What the 5mx's own Agenda, Contacts and Data keep. How was worked out from files that EPOC made, in the emulator.
#pragma once
#include "calendar.h"
#include "cardfile.h"
#include "pdfread.h"
#include "psionfile.h"
#include "vcard.h"
#include <map>

namespace psion {

// Many streams in one file, each with a number. It's read as it's wanted, as they can be big.
class Store {
public:
    explicit Store(const pdf::Input& i) : in(i) {}
    bool open();
    uint32_t root = 0;
    bool get(uint32_t handle, std::string& out, size_t most = 400000) const;
    std::map<uint32_t, uint32_t> dictionary() const; // the root's: what's in which
private:
    const pdf::Input& in;
    std::vector<uint32_t> places;
    bool tryAt(uint32_t ref);
    bool from(uint32_t place, std::string& out, size_t most) const;
};

struct ToDo { std::string what, list; int priority = 1; int due = -1000000; bool done = false; };
// Why not, or nullptr if it's fine. lost: how many entries couldn't be made out.
const char* read(const pdf::Input& f, calendar::Diary& d, std::vector<ToDo>& todo, int& lost);
const char* read(const pdf::Input& f, vcard::Book& b);
const char* read(const pdf::Input& f, cardfile::Index& c);
}
