// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Patience, FreeCell and Minesweeper. They're ordinary apps, in Pascal and OPL, that Psiren can put on the card.
#pragma once
#include "programs.h"

namespace games {
// Puts the apps in APPS on the card, and gives a shortcut to each: none if they can't be kept.
std::vector<Shortcut> put(Fat& files);
// And what they're made from in PASCAL or OPL, to read or change. How many weren't there.
int sources(Fat& files, const char* folder);
}
