// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "searching.h"
#include "vcard.h"
#include "zip.h"
#include <algorithm>

Searching::Searching(std::string_view w) {
    std::string one;
    const std::string s = vcard::simple(w) + " ";
    for (char c : s) if (c != ' ') one += c; else if (!one.empty()) { if (words.size() < 32 && std::find(words.begin(), words.end(), one) == words.end()) words.push_back(one); one.clear(); }
}

void Searching::in(std::string_view text) {
    while (!text.empty() && !all()) {
        size_t n = std::min(text.find('\n'), text.size());
        if (n > 2000) { n = text.rfind(' ', 2000); if (n == text.npos || n < 1000) { n = 2000; while (n < text.size() && (uint8_t(text[n]) & 0xC0) == 0x80) n++; } }
        const std::string_view part = text.substr(0, n);
        const std::string s = vcard::simple(part);
        for (size_t i = 0; i < words.size(); i++) {
            if (seen >> i & 1) continue;
            const size_t at = s.find(words[i]);
            if (at == s.npos) continue;
            seen |= uint32_t(1) << i;
            if (!around.empty()) continue;
            // An accent is two bytes there and one here.
            size_t k = 0;
            for (size_t j = 0; j < at && k < part.size(); j++) k += uint8_t(part[k]) == 0xC3 && k + 1 < part.size() ? 2 : 1;
            size_t from = k > 24 ? part.rfind(' ', k - 16) : 0;
            if (from == part.npos || k - from > 60) from = k;
            size_t to = std::min(part.size(), from + 160);
            while (to < part.size() && (uint8_t(part[to]) & 0xC0) == 0x80) to++;
            around = (from ? "\u2026" : "") + std::string(part.substr(from, to - from));
            for (char& c : around) if (uint8_t(c) < 32) c = ' ';
        }
        text.remove_prefix(std::min(n + (n < text.size() && text[n] == '\n'), text.size()));
    }
}

namespace {
void xml(Searching& s, const std::string& x) {
    Xml r(x);
    std::string line;
    int hidden = 0;
    while (r.next() != Xml::END && !s.all()) {
        if (r.kind == Xml::TEXT) { if (!hidden) Xml::plain(r.raw, line); }
        else {
            const bool open = r.kind == Xml::OPEN;
            if (r.is("style") || r.is("script") || r.is("office:automatic-styles") || r.is("w:instrText")) hidden = std::max(0, hidden + (open ? 1 : -1));
            else if (open && (r.is("w:tab") || r.is("text:s") || r.is("text:tab") || r.is("br") || r.is("w:br"))) line += ' ';
            else if (!open && (r.is("w:p") || r.is("text:p") || r.is("text:h") || r.is("si") || r.is("c") || r.is("p") || r.is("div") || r.is("li") || r.is("td") || r.is("title") || r.is("h1") || r.is("h2") || r.is("h3"))) { s.in(line); line.clear(); }
        }
    }
    s.in(line);
}
}

bool searchFile(Searching& s, const std::string& name, const std::string& file) {
    std::string end = name.substr(std::min(name.rfind('.'), name.size()));
    for (char& c : end) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    if (end == ".txt" || end == ".csv") { s.in(file); return true; }
    if (end == ".htm" || end == ".html") { xml(s, file); return true; }
    Unzip z;
    if (!z.open(file)) return false;
    bool any = false;
    std::string x;
    for (const char* part : {"word/document.xml", "content.xml", "xl/sharedStrings.xml"}) if (!s.all() && z.has(part)) { any = true; if (!z.get(part, x, 1500000)) return false; xml(s, x); }
    // Numbers aren't looked for, but words can be in the tables themselves.
    for (size_t i = 0; i < z.count() && !s.all(); i++) if (z.name(i).substr(0, 14) == "xl/worksheets/" && z.get(z.name(i), x, 1500000) && x.find("inlineStr") != x.npos) { any = true; xml(s, x); }
    return any;
}

void searchPage(Searching& s, std::string_view b) {
    std::string line;
    for (size_t i = 0; i < b.size() && !s.all(); i++) {
        const char c = b[i];
        if (c == '\n') { s.in(line); line.clear(); }
        else if (c == 1) i++; else if (c == 2 || c == 6 || c == 7) i += 3;
        else if (uint8_t(c) >= 32) line += c;
    }
    s.in(line);
}
