// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Link: a computer looks after the files on the card, by the cable or a WiFi modem. link/ is the computer's half.
#pragma once
#include "programs.h"
int share(Fat& own, Fat& files);                     // returns where to go next. own: Psiren's part of the card, or files again
extern Shortcut toStart;                             // a program that the computer wants run, if it has a path, and then share() again
extern void (*diaryChanged)();                       // there's another one on the card now
