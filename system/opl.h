// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// OPL: the language that Psions had built in. Writing programs, and running them, and the ones that people wrote for a Series 5.
#pragma once
#include <string>
class Fat;
// Where to go next, or 0. run: a program to run, rather than writing one: "OPL/Books.opl", an .OPO, a Series 5's own .APP, or one of Psiren's.
int oplHere(Fat& card, const char* run = nullptr, bool studio = false);
bool oplProgram(const std::string& start);           // whether a file that begins like this is one for a Series 5
