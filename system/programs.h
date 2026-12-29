// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// My programs: shortcuts to apps, programs for DOS, BASIC and Pascal, discs for the BBC Micro, tapes for the Spectrum and adventures, wherever they are on the card.
#pragma once
#include "fat.h"

struct Shortcut {
    std::string name, path;                          // path: "GAMES/TETRIS.EXE"
    enum Kind { DOS, BASIC, PASCAL, MICRO, STORY, APP, OPL, SPECTRUM } kind = DOS;
};
std::vector<Shortcut> shortcuts(Fat& own);
bool kindOf(const std::string& word, Shortcut::Kind& kind);          // "PASCAL" and so on. False if it isn't one
// One that a computer has sent. True if it's there now, or was already.
bool addShortcut(Fat& own, const Shortcut& s);
// Which one to run, or where else to go: 0 for home.
bool chooseProgram(Fat& own, Fat& files, Shortcut& s, int& go);
