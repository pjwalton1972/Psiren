// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Books: .epub, plain text and .html, a chapter at a time, marked up as page.h has things.
#pragma once
#include "pdfread.h"
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ebook {
struct Chapter {
    struct Picture { std::string path, alt; };
    struct Part { std::string id; uint32_t at; };    // something that can be gone to
    std::string body;
    std::vector<std::string> links;                  // where to, as File::find has it, or a web address
    std::vector<Picture> pictures;
    std::vector<Part> parts;
    bool cut = false;                                // it was too long for all of it
    uint32_t at(const std::string& id) const { for (auto& p : parts) if (p.id == id) return p.at; return 0; }
};
struct Heading { std::string title; int deep, chapter; std::string id; };

// What's in some HTML. from: the path that it came from, as links and pictures start from there.
void read(std::string_view html, const std::string& from, Chapter& to);
std::string utf8(std::string s);                     // from whichever kind of letters it's in

class File {
public:
    bool open(std::unique_ptr<pdf::Input> in, const std::string& name, std::string& why);
    std::string title, by;
    std::vector<Heading> contents;
    int count() const { return int(chapters.size()); }
    bool chapter(int i, Chapter& to) const;
    int percent(int i, uint32_t at, uint32_t of) const;
    int from(int percent, uint32_t& at) const;       // which chapter that far through is in, and how many thousandths of the way through that
    bool find(const std::string& link, int& chapter, std::string& id) const;
    bool get(const std::string& path, std::string& out, size_t most) const;    // a picture

private:
    struct Part { std::string name; uint32_t at, packed, size; uint16_t way; };
    struct Piece { std::string path; uint32_t at, size; };
    std::unique_ptr<pdf::Input> in;
    std::vector<Part> parts;
    std::vector<Piece> chapters;
    enum { EPUB, TEXT, HTML } kind = TEXT;
    bool zip();
    bool get(const std::string& path, std::string& out, size_t most, bool some) const;
    bool epub(std::string& why);
    void headings(const std::string& path, bool ncx);
};
}
