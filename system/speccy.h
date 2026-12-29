// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Spectrum: a 48K ZX Spectrum, with tapes and snapshots from the card.
#pragma once
class Fat;
int speccy(Fat& card, const char* file = nullptr);   // file: one to start straight away. Returns where to go next
