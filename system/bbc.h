// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// BBC BASIC: Acorn's own BASIC V, in basic/acorn, and what it needs of RISC OS.
#pragma once
class Fat;
// run: a program to run straight away. studio: how that goes is put in STUDIO.OUT, for Psiren Studio. Returns where to go next.
int bbc(Fat& card, const char* run = nullptr, bool studio = false);
