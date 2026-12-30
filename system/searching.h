// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Whether some words are all in something, and what's around the first of them. Capitals and accents make no difference.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class Searching {
public:
    explicit Searching(std::string_view words);
    std::vector<std::string> words;                  // as vcard::simple has them
    void fresh() { seen = 0; around.clear(); }
    void in(std::string_view text);                  // some of it, whole words at a time
    bool all() const { return !words.empty() && seen == (words.size() == 32 ? 0xFFFFFFFF : (uint32_t(1) << words.size()) - 1); }
    std::string around;                              // on one line
private:
    uint32_t seen = 0;
};
// Gives what a document or a sheet says to s, from the whole of its file: .docx, .odt, .xlsx, .ods, .txt, .csv, .htm. False if it can't.
bool searchFile(Searching& s, const std::string& name, const std::string& file);
void searchPage(Searching& s, std::string_view body);        // marked up as page.h has things
