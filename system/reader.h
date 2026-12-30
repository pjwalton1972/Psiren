// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// PDFs, as their pages are or as words to read. Which Key it was left with.
#pragma once
#include <string>
class Fat;
int pdfs(Fat& card);
extern std::string toRead;                           // FOLDER/NAME: which it's to start with, if it's opened for that
// Whether a file's one of those or a book; and then, if they'd like to read it now, it's which Key to leave with. Otherwise 0.
int offerToRead(const std::string& folder, const std::string& name);
