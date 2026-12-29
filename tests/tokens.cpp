// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// TOKENS.BAS is what Acorn's own BASIC made of TOKENS.TXT, on the emulated 5mx: LOAD, and then SAVE. (It numbered the lines afresh, so
// what's meant by a GOTO can differ.) tokens.h should make the same, and be able to turn it back.
#include <algorithm>
#include "../system/basic/tokens.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
static std::string slurp(const std::string& f) { std::ifstream i(f, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }
static std::vector<std::string> lines(const std::string& p) { std::vector<std::string> l; for (size_t i = 0; i + 4 <= p.size() && uint8_t(p[i + 1]) != 0xFF; i += uint8_t(p[i + 3])) l.push_back(p.substr(i + 4, uint8_t(p[i + 3]) - 4u)); return l; }
int main(int, char** a) {
    const std::string at = a[1], real = slurp(at + "/TOKENS.BAS"), text = slurp(at + "/TOKENS.TXT");
    const auto x = lines(basic::program(text)), y = lines(real);
    int bad = x.size() != y.size() || x.size() < 20;
    for (size_t i = 0; i < std::min(x.size(), y.size()); i++) if (x[i] != y[i] && x[i].find(char(0x8D)) == std::string::npos) { bad++; printf("line %zu isn't the same\n", i + 1); }
    const std::string form = slurp(at + "/FORMTEST.BAS");
    if (basic::listing(basic::program(form)) != form) { bad++; puts("it didn't come back as it was"); }
    if (basic::program(basic::listing(real)) != real) { bad++; puts("BASIC's own didn't either"); }
    puts(bad ? "wrong" : "right");
    return bad != 0;
}
