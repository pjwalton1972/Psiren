// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Pascal: somewhere to write programs as Turbo Pascal has it, which are made into ARM code here and run.
#pragma once
class Fat;
// run: a program to run straight away. studio: how that goes is put in STUDIO.OUT. Returns where to go next.
int pascalHere(Fat& card, const char* run = nullptr, bool studio = false);
