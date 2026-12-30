// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Find: some words, wherever they are on the card. And how what's found is opened.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
class Fat;
struct DiaryFile;
int finder(Fat& card, DiaryFile& dates);             // returns where to go next

// What the next thing to be opened is to show. Whichever it is takes it.
struct Opening {
    std::string folder, name, words;                 // a file, and what to go to in it. Of a contact: name is theirs. Of an email: name is ACCOUNT/FOLDER
    int day = 0;                                     // in the diary
    uint32_t uid = 0;                                // an email's
};
inline Opening opening;
inline bool fromFind = false;                                // and it was found there, so Esc goes back to there
inline Opening taken() { Opening o; std::swap(o, opening); return o; }
