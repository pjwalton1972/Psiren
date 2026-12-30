// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Books to read: .epub, plain text and .html. Which Key it was left with.
#pragma once
#include <string>
class Fat;
int books(Fat& card);
extern std::string bookToRead;                       // FOLDER/NAME, and what to find in it after a tab if there's anything: which it's to start with
