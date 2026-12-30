// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// PDFs, as their pages are or as words to read. Which Key it was left with.
#pragma once
#include <string>
class Fat;
int pdfs(Fat& card);
extern std::string toRead;                           // FOLDER/NAME: which it's to start with, if it's opened for that
// Whether that's what a file is; and then, if they'd like to read it now, toRead's set.
bool offerToRead(const std::string& folder, const std::string& name);
