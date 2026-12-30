// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "cardfile.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace cardfile {
std::string low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }

bool Index::parse(const std::string& f) {
    columns.clear(); cards.clear();
    size_t i = f.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
    std::string first;                               // what's outside quotes, of the first line
    for (size_t k = i, in = 0; k < f.size() && (in || f[k] != '\n'); k++) if (f[k] == '"') in = !in; else if (!in) first += f[k];
    const char by = first.find('\t') != first.npos ? '\t' : first.find(',') == first.npos && first.find(';') != first.npos ? ';' : ',';
    std::vector<std::string> row;
    bool top = true;
    while (i < f.size()) {
        std::string v;
        if (f[i] == '"') for (i++; i < f.size(); i++) { if (f[i] == '"') { if (i + 1 < f.size() && f[i + 1] == '"') i++; else { i++; break; } } if (f[i] != '\r') v += f[i]; }
        while (i < f.size() && f[i] != by && f[i] != '\n') { if (f[i] == '\0') return false; if (f[i] != '\r') v += f[i]; i++; }
        row.push_back(std::move(v));
        const bool end = i >= f.size() || f[i] == '\n', last = i + 1 == f.size() && f[i] == by;
        i++;
        if (last) row.emplace_back();
        if (!end && !last) continue;
        if (top) { for (auto& n : row) { if (columns.size() == 60) break; columns.push_back({n.empty() ? "Column " + std::to_string(columns.size() + 1) : n, WORDS}); } top = false; }
        else if (row.size() > 1 || !row[0].empty()) { row.resize(columns.size()); if (row.size() > 1 || !row[0].empty()) cards.push_back(std::move(row)); }
        row.clear();
    }
    return !columns.empty();
}
std::string Index::format() const {
    std::string o;
    auto put = [&](const std::string& v) { if (v.find_first_of(",\"\n;\t") == v.npos && (v.empty() || (v[0] != ' ' && v.back() != ' '))) { o += v; return; } o += '"'; for (char c : v) { if (c == '"') o += c; o += c; } o += '"'; };
    o = "\xEF\xBB\xBF";
    for (size_t i = 0; i < columns.size(); i++) { if (i) o += ','; put(columns[i].name); }
    o += "\r\n";
    for (auto& c : cards) { for (size_t i = 0; i < c.size(); i++) { if (i) o += ','; if (c.size() == 1 && c[0].empty()) o += "\"\""; else put(c[i]); } o += "\r\n"; }
    return o;
}
bool date(const std::string& s, std::string& tidy, int& day) {
    int n[3] = {}, k = 0; bool any = false, year = false;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] >= '0' && s[i] <= '9') { n[k] = n[k] * 10 + s[i] - '0'; any = true; if (n[k] > 9999) return false; }
        else if ((s[i] == '/' || s[i] == '-' || s[i] == '.') && any && k < 2) { if (!k && s[i] == '-' && n[0] > 31) year = true; k++; any = false; }
        else if (s[i] != ' ') return false;
    }
    if (k != 2 || !any) return false;
    if (year) std::swap(n[0], n[2]);
    if (n[2] < 100) n[2] += n[2] < 40 ? 2000 : 1900;
    static const int DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (n[1] < 1 || n[1] > 12 || n[0] < 1 || n[0] > DAYS[n[1] - 1] + (n[1] == 2 && n[2] % 4 == 0 && (n[2] % 100 || n[2] % 400 == 0))) return false;
    char b[40]; snprintf(b, sizeof b, "%02d/%02d/%04d", n[0], n[1], n[2]);
    tidy = b; day = n[2] * 400 + n[1] * 32 + n[0];
    return true;
}
void Index::sort(size_t c, bool down) {
    if (c >= columns.size()) return;
    const uint8_t kind = columns[c].kind;
    struct Key { double n; std::string s; uint32_t i; };
    std::vector<Key> keys;
    for (uint32_t i = 0; i < cards.size(); i++) {
        const std::string& v = cards[i][c]; Key k{1e300, "", i};
        std::string t; int d;
        if (kind == NUMBER) { size_t a = v.find_first_of("-.0123456789"); if (a != v.npos) { std::string x; for (char ch : v.substr(a)) if (ch != ',') x += ch; k.n = strtod(x.c_str(), nullptr); } }
        else if (kind == DATE) { if (date(v, t, d)) k.n = d; } else { k.n = v.empty(); k.s = low(v); }
        keys.push_back(std::move(k));
    }
    // Those with nothing there come last, either way up.
    const bool words = kind != NUMBER && kind != DATE;
    std::stable_sort(keys.begin(), keys.end(), [&](const Key& a, const Key& b) { const bool x = words ? a.n != 0 : a.n > 1e299, y = words ? b.n != 0 : b.n > 1e299; if (x || y) return !x; if (words) return down ? b.s < a.s : a.s < b.s; return down ? b.n < a.n : a.n < b.n; });
    std::vector<std::vector<std::string>> to; to.reserve(cards.size());
    for (auto& k : keys) to.push_back(std::move(cards[k.i]));
    cards = std::move(to);
}
bool Index::has(size_t card, const std::vector<std::string>& all) const {
    for (auto& w : all) { bool any = false; for (auto& v : cards[card]) if (low(v).find(w) != std::string::npos) { any = true; break; } if (!any) return false; }
    return true;
}
}
