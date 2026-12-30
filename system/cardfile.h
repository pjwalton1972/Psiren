// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// A card index: a table with a name at the top of each column, as a .csv that anything can open.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cardfile {
enum Kind : uint8_t { WORDS, LONG, NUMBER, DATE, TICK, KINDS };             // LONG: over several lines
struct Column { std::string name; uint8_t kind = WORDS; };
struct Index {
    std::vector<Column> columns;
    std::vector<std::vector<std::string>> cards;     // each as long as columns
    bool parse(const std::string& csv);              // false if it isn't one
    std::string format() const;
    void sort(size_t column, bool down);
    bool has(size_t card, const std::vector<std::string>& all) const;       // every one of those, in small letters, somewhere on it
};
bool date(const std::string& s, std::string& tidy, int& day);                // 3/4/26 is 03/04/2026. day counts from long ago
std::string low(std::string s);
}
