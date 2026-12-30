// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "ebook.h"
#include "zip.h"
#include <algorithm>
#include <cstring>

namespace ebook {
namespace {
constexpr size_t MOST = 1200000, PIECE = 48000, LONG = 6000;

std::string low(std::string_view s) { std::string o(s); for (char& c : o) if (c >= 'A' && c <= 'Z') c = char(c + 32); return o; }
void put(std::string& o, uint32_t c) {
    if (c < 0x80) o += char(c); else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); }
    else if (c < 0x10000) { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
    else if (c < 0x110000) { o += char(0xF0 | c >> 18); o += char(0x80 | (c >> 12 & 63)); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
}
// HTML's names for letters that XML hasn't got. From A0 to FF they're in order.
const char LATIN[] = "nbsp iexcl cent pound curren yen brvbar sect uml copy ordf laquo not shy reg macr deg plusmn sup2 sup3 acute micro para middot cedil sup1 ordm raquo frac14 frac12 frac34 iquest Agrave Aacute Acirc Atilde Auml Aring AElig Ccedil Egrave Eacute Ecirc Euml Igrave Iacute Icirc Iuml "
    "ETH Ntilde Ograve Oacute Ocirc Otilde Ouml times Oslash Ugrave Uacute Ucirc Uuml Yacute THORN szlig agrave aacute acirc atilde auml aring aelig ccedil egrave eacute ecirc euml igrave iacute icirc iuml eth ntilde ograve oacute ocirc otilde ouml divide oslash ugrave uacute ucirc uuml yacute thorn yuml ";
const struct { const char* name; uint16_t c; } OTHER[] = {{"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"bull", 0x2022}, {"euro", 0x20AC}, {"sbquo", 0x201A}, {"bdquo", 0x201E}, {"trade", 0x2122},
    {"ensp", 32}, {"emsp", 32}, {"thinsp", 32}, {"zwnj", 0}, {"zwj", 0}, {"oelig", 0x153}, {"OElig", 0x152}, {"scaron", 0x161}, {"Scaron", 0x160}, {"minus", 0x2212}, {"prime", 0x2032}, {"dagger", 0x2020}, {"Dagger", 0x2021}, {"lsaquo", 0x2039}, {"rsaquo", 0x203A}, {"larr", 0x2190}, {"rarr", 0x2192}};
std::string plain(std::string_view s) {
    std::string o;
    if (s.find('&') == s.npos) return std::string(s);
    size_t from = 0;
    for (size_t i = 0; (i = s.find('&', i)) != s.npos;) {
        const size_t e = s.find(';', i);
        if (e == s.npos || e - i > 10 || s[i + 1] == '#') { i++; continue; }
        const std::string_view n = s.substr(i + 1, e - i - 1);
        int c = -1;
        for (auto& k : OTHER) if (n == k.name) c = k.c;
        if (c < 0) { int k = 0xA0; for (const char* p = LATIN; *p; k++) { const char* q = strchr(p, ' '); if (size_t(q - p) == n.size() && !memcmp(p, n.data(), n.size())) { c = k; break; } p = q + 1; } }
        if (c < 0) { i++; continue; }
        Xml::plain(s.substr(from, i - from), o);
        if (c) put(o, uint32_t(c));
        from = i = e + 1;
    }
    Xml::plain(s.substr(from), o);
    return o;
}
std::string number(size_t n) { std::string o; for (int i = 2; i >= 0; i--) o += char(48 + (n >> i * 6 & 63)); return o; }

// Where something is, from where it's mentioned. What's after a # stays.
std::string path(const std::string& from, std::string to) {
    std::string id;
    if (const size_t h = to.find('#'); h != to.npos) { id = to.substr(h); to.resize(h); }
    std::string o;
    for (size_t i = 0; i < to.size(); i++) if (to[i] == '%' && i + 2 < to.size()) { o += char(strtoul(to.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; } else o += to[i];
    if (o.empty()) return from + id;
    if (o[0] == '/') o.erase(0, 1); else if (const size_t s = from.rfind('/'); s != from.npos) o = from.substr(0, s + 1) + o;
    for (size_t at; (at = o.find("/../")) != o.npos;) { const size_t s = at ? o.rfind('/', at - 1) : o.npos; o.erase(s == o.npos ? 0 : s + 1, at + 4 - (s == o.npos ? 0 : s + 1)); }
    for (size_t at; (at = o.find("./")) == 0 || (at = o.find("/./")) != o.npos;) o.erase(at ? at + 1 : 0, 2);
    return o + id;
}
}

std::string utf8(std::string s) {
    if (!s.compare(0, 3, "\xEF\xBB\xBF")) s.erase(0, 3);
    if (s.size() > 3 && ((s[0] == '\xFF' && s[1] == '\xFE') || (s[0] == '\xFE' && s[1] == '\xFF'))) {
        const int hi = s[0] == '\xFF'; std::string o;
        for (size_t i = 2; i + 1 < s.size(); i += 2) put(o, uint32_t(uint8_t(s[i + size_t(hi)]) << 8 | uint8_t(s[i + size_t(!hi)])));
        return o;
    }
    bool good = true, any = false;
    for (size_t i = 0; i < s.size() && good; i++) {
        const uint8_t c = uint8_t(s[i]);
        if (c < 0x80) continue;
        any = true;
        const int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
        if (!n) good = false;
        for (int k = 0; k < n; k++) if (++i >= s.size()) break; else if ((uint8_t(s[i]) & 0xC0) != 0x80) good = false;
    }
    if (good || !any) return s;
    static const uint16_t HIGH[32] = {0x20AC, 0, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0, 0x17E, 0x178};
    std::string o; o.reserve(s.size() + s.size() / 16);
    for (uint8_t c : s) { const uint32_t k = c >= 0x80 && c < 0xA0 ? HIGH[c - 0x80] : c; if (k) put(o, k); }
    return o;
}

void read(std::string_view html, const std::string& from, Chapter& c) {
    std::string& o = c.body;
    o.reserve(html.size());
    Xml x(html);
    struct List { bool numbers; int n; };
    std::vector<List> lists;
    int quote = 0, bold = 0, skip = 0; bool pre = false, need = true, gap = false, link = false;
    char kind = 'p'; std::string mark; size_t began = 0;
    auto usual = [&] { return quote ? 'q' : 'p'; };
    auto block = [&](char k) { need = true; kind = k; gap = false; };
    auto begin = [&] {
        if (!need) return;
        o += o.empty() ? "\x01" : "\n\x01"; o += kind; need = false; began = o.size();
        o += mark; mark.clear();
        if (bold) o += '\x04';
    };
    while (x.next() != Xml::END) {
        if (x.kind == Xml::TEXT) {
            if (skip) continue;
            const std::string t = plain(x.raw);
            for (size_t i = 0; i < t.size(); i++) {
                const char ch = t[i];
                if (pre && ch == '\n') { begin(); block('c'); continue; }
                const bool nbsp = ch == '\xC2' && i + 1 < t.size() && t[i + 1] == '\xA0';
                if (uint8_t(ch) <= 32 && !pre) { gap = !need; continue; }
                if (uint8_t(ch) < 32 && ch != '\t') continue;
                if (nbsp) { i++; if (need) continue; gap = false; o += ' '; continue; }
                begin();
                if (gap) {
                    gap = false;
                    if (o.size() - began > LONG) { const char k = kind; block('n'); begin(); kind = k; } else o += ' ';
                }
                if (ch == '\t') o += "    "; else o += ch;
            }
            continue;
        }
        std::string name = low(x.name);
        if (const size_t p = name.find(':'); p != name.npos) name.erase(0, p + 1);
        const bool open = x.kind == Xml::OPEN;
        if (name == "head" || name == "script" || name == "style" || name == "title") { if (open) skip++; else if (skip) skip--; continue; }
        if (skip) { if (name == "body") skip = 0; else continue; }
        if (open) {
            std::string id = x.at("id");
            if (id.empty() && name == "a") id = x.at("name");
            if (!id.empty()) c.parts.push_back({id, uint32_t(o.size())});
        }
        if (name == "p" || name == "div" || name == "section" || name == "article" || name == "aside" || name == "figure" || name == "figcaption" || name == "header" || name == "footer" || name == "dl" || name == "table" || name == "body" || name == "center" || name == "nav") {
            // The first paragraph of a list's item is on the same line as its dot.
            if (open && need && !mark.empty()) continue;
            if (open && need && kind >= 'A' && kind <= 'D') continue;
            block(lists.empty() ? usual() : 'n');
        } else if (name.size() == 2 && name[0] == 'h' && name[1] >= '1' && name[1] <= '6') { if (open) block(name[1] == '1' ? '1' : name[1] == '2' ? '2' : '3'); else block(usual()); }
        else if (name == "br") { if (open) { if (need) { if (!o.empty()) { begin(); } } block('n'); } }
        else if (name == "hr") { if (open) { block('h'); begin(); block(usual()); } }
        else if (name == "blockquote") { if (open) quote++; else if (quote) quote--; block(usual()); }
        else if (name == "ul" || name == "ol") { if (open) lists.push_back({name == "ol", 0}); else if (!lists.empty()) lists.pop_back(); block(lists.empty() ? usual() : 'n'); }
        else if (name == "li") { if (open) { block(char('A' + std::min<int>(std::max<int>(int(lists.size()) - 1, 0), 3))); if (!lists.empty() && lists.back().numbers) mark = std::to_string(++lists.back().n) + ". "; } else { mark.clear(); block(usual()); } }
        else if (name == "dt" || name == "dd" || name == "tr" || name == "caption") block(name == "dd" ? 'A' : name == "tr" ? 'n' : usual());
        else if (name == "td" || name == "th") { if (open && !need) { o += "   "; gap = false; } }
        else if (name == "pre") { pre = open; block(open ? 'c' : usual()); }
        else if (name == "b" || name == "strong") { if (open) { if (!bold++ && !need) { if (gap) { o += ' '; gap = false; } o += '\x04'; } } else if (bold && !--bold && !need) o += '\x05'; }
        else if (name == "a") {
            const std::string to = open ? plain(x.at("href")) : "";
            if (open && !to.empty() && c.links.size() < 30000) {
                begin(); if (gap) { o += ' '; gap = false; }
                o += '\x02' + number(c.links.size()); link = true;
                c.links.push_back(to.find("://") != to.npos || !to.compare(0, 7, "mailto:") ? to : path(from, to));
            } else if (!open && link) { o += '\x03'; link = false; }
        } else if (open && (name == "img" || name == "image")) {
            std::string to = x.at("src"); if (to.empty()) to = x.at("xlink:href"); if (to.empty()) to = x.at("href");
            if (to.empty() || c.pictures.size() > 30000) continue;
            begin(); o += '\x07' + number(c.pictures.size());
            c.pictures.push_back({path(from, plain(to)), plain(x.at("alt"))});
        }
    }
}

// ------------------------------------------------------------ what's in the file

bool File::zip() {
    const uint32_t size = in->size();
    std::string s;
    uint32_t list = 0, many = 0;
    for (uint32_t n : {1024u, 66000u}) {
        n = std::min(n, size); s.resize(n);
        if (n < 22 || !in->read(size - n, n, s.data())) return false;
        size_t e = s.rfind("PK\x05\x06");
        if (e == s.npos || e + 22 > s.size()) continue;
        auto get = [&](size_t i, int k) { uint32_t v = 0; while (k--) v = v << 8 | uint8_t(s[i + size_t(k)]); return v; };
        many = get(e + 10, 2); list = get(e + 16, 4);
        break;
    }
    if (!many || many > 6000) return false;
    uint8_t h[46];
    auto two = [&](int i) { return uint32_t(h[i] | h[i + 1] << 8); }; auto four = [&](int i) { return two(i) | two(i + 2) << 16; };
    for (uint32_t at = list; many--;) {
        if (!in->read(at, 46, reinterpret_cast<char*>(h)) || four(0) != 0x02014B50) break;
        Part p{std::string(two(28), ' '), four(42), four(20), four(24), uint16_t(two(8) & 1 ? 99 : two(10))};
        if (!in->read(at + 46, uint32_t(p.name.size()), p.name.data())) break;
        at += 46 + two(28) + two(30) + two(32);
        parts.push_back(std::move(p));
    }
    return !parts.empty();
}
bool File::get(const std::string& name, std::string& out, size_t most, bool some) const {
    out.clear();
    for (int go = 0; go < 2; go++) for (auto& p : parts) {
        if (go ? low(p.name) != low(name) : p.name != name) continue;       // some are careless about capitals
        uint8_t h[30];
        if ((p.size > most && !some) || p.packed > MOST || !in->read(p.at, 30, reinterpret_cast<char*>(h))) return false;
        const uint32_t at = p.at + 30 + uint32_t(h[26] | h[27] << 8) + uint32_t(h[28] | h[29] << 8);
        if (p.way == 0) { out.resize(std::min<size_t>(p.size, most)); return in->read(at, uint32_t(out.size()), out.data()); }
        if (p.way != 8) return false;
        std::string s(p.packed, char(0));
        if (!in->read(at, p.packed, s.data())) return false;
        struct To { std::string& o; size_t most; } to{out, most};
        out.reserve(std::min<size_t>(p.size, most));
        const bool whole = inflate(reinterpret_cast<const uint8_t*>(s.data()), s.size(), [](void* t, const uint8_t* b, size_t n) { To& k = *static_cast<To*>(t); const size_t m = std::min(n, k.most - k.o.size()); k.o.append(reinterpret_cast<const char*>(b), m); return m == n; }, &to);
        return whole || (some && !out.empty());
    }
    return false;
}
bool File::get(const std::string& path_, std::string& out, size_t most) const { return get(path_, out, most, false); }

bool File::epub(std::string& why) {
    std::string s, root;
    why = "It's damaged, or it isn't really a book.";
    if (!zip()) return false;
    if (get("META-INF/container.xml", s, 100000, false)) { Xml x(s); while (x.next() != Xml::END) if (x.kind == Xml::OPEN && x.is("rootfile")) { root = plain(x.at("full-path")); break; } }
    if (root.empty()) for (auto& p : parts) if (p.name.size() > 4 && low(p.name.substr(p.name.size() - 4)) == ".opf") root = p.name;
    if (root.empty() || !get(root, s, 800000, false)) return false;
    struct Thing { std::string id, path, kind, what; };
    std::vector<Thing> things; std::string toc, nav; std::string* words = nullptr;
    Xml x(s);
    while (x.next() != Xml::END) {
        if (x.kind == Xml::TEXT) { if (words) *words += plain(x.raw); continue; }
        std::string n(x.name); if (const size_t p = n.find(':'); p != n.npos) n.erase(0, p + 1);
        if (x.kind == Xml::CLOSE) { words = nullptr; continue; }
        if (n == "title" && title.empty()) words = &title;
        else if (n == "creator" && by.empty()) words = &by;
        else if (n == "item") { things.push_back({x.at("id"), path(root, plain(x.at("href"))), x.at("media-type"), x.at("properties")}); if (things.back().what.find("nav") != std::string::npos) nav = things.back().path; else if (things.back().kind.find("dtbncx") != std::string::npos) toc = things.back().path; }
        else if (n == "itemref") {
            const std::string id = x.at("idref");
            for (auto& t : things) if (t.id == id) { uint32_t size = 0; for (auto& p : parts) if (p.name == t.path || low(p.name) == low(t.path)) size = p.size; if (size) chapters.push_back({t.path, 0, size}); break; }
        }
    }
    if (chapters.empty()) return false;
    if (get("META-INF/encryption.xml", s, 400000, false)) {
        Xml e(s);
        while (e.next() != Xml::END) if (e.kind == Xml::OPEN && e.name.find("CipherReference") != e.name.npos) { const std::string u = plain(e.at("URI")); for (auto& c : chapters) if (c.path == path("", u)) { why = "It's locked by the shop that it came from, so only their own programs can open it."; return false; } }
    }
    if (!toc.empty()) headings(toc, true);
    if (contents.empty() && !nav.empty()) headings(nav, false);
    why.clear();
    return true;
}
void File::headings(const std::string& from, bool ncx) {
    std::string s;
    if (!get(from, s, 800000, false)) return;
    Xml x(s);
    int deep = -1; bool in_ = ncx, words = false; std::string t;
    auto add = [&](const std::string& to) { Heading h{t, std::clamp(deep, 0, 5), 0, ""}; for (char& c : h.title) if (uint8_t(c) < 32) c = ' '; while (!h.title.empty() && h.title[0] == ' ') h.title.erase(0, 1); while (!h.title.empty() && h.title.back() == ' ') h.title.pop_back(); if (!h.title.empty() && contents.size() < 2000 && find(to, h.chapter, h.id)) contents.push_back(std::move(h)); };
    std::string to;
    while (x.next() != Xml::END) {
        if (x.kind == Xml::TEXT) { if (words) t += plain(x.raw); continue; }
        std::string n = low(x.name); if (const size_t p = n.find(':'); p != n.npos) n.erase(0, p + 1);
        const bool open = x.kind == Xml::OPEN;
        if (ncx) {
            if (n == "navpoint") deep += open ? 1 : -1;
            else if (n == "text") { words = open; if (open) t.clear(); }
            else if (n == "content" && open && deep >= 0) add(path(from, plain(x.at("src"))));
        } else {
            if (n == "nav") { in_ = open && x.at("epub:type").find("toc") != std::string::npos; if (!open && !contents.empty()) return; }
            if (!in_) continue;
            if (n == "ol") deep += open ? 1 : -1;
            else if (n == "a") { if (open) { t.clear(); to = path(from, plain(x.at("href"))); } else add(to); words = open; }
        }
    }
}

bool File::open(std::unique_ptr<pdf::Input> i, const std::string& name, std::string& why) {
    in = std::move(i);
    const std::string end = low(name.substr(std::min(name.size(), name.rfind('.'))));
    kind = end == ".epub" || end == ".epu" ? EPUB : end == ".htm" || end == ".html" ? HTML : TEXT;
    if (kind == EPUB) { if (!epub(why)) return false; }
    else if (!in->size()) { why = "There's nothing in it."; return false; }
    else if (kind == HTML) chapters.push_back({name, 0, in->size()});
    else {
        // In pieces, from the start of a paragraph if there's one near.
        for (uint32_t at = 0; at < in->size();) {
            uint32_t to = at + PIECE;
            if (to + 6000 >= in->size()) to = in->size();
            else { std::string s(6000, char(0)); if (!in->read(to, 6000, s.data())) { why = "It can't be read from the card."; return false; } size_t p = s.find("\n\r\n"); if (p == s.npos) p = s.find("\n\n"); if (p == s.npos) p = s.find('\n'); if (p == s.npos) p = s.find(' '); to += p == s.npos ? 0 : uint32_t(p) + 1; }
            chapters.push_back({"", at, to - at});
            at = to;
        }
    }
    auto tidy = [](std::string& t) { std::string o; for (char c : t) { if (uint8_t(c) <= 32) { if (!o.empty() && o.back() != ' ') o += ' '; } else o += c; } while (!o.empty() && o.back() == ' ') o.pop_back(); t = o; };
    tidy(title); tidy(by);
    if (title.empty()) title = name.substr(0, std::min(name.size(), name.rfind('.')));
    return true;
}

bool File::chapter(int i, Chapter& to) const {
    to = Chapter();
    if (i < 0 || i >= count()) return false;
    const Piece& p = chapters[size_t(i)];
    std::string s;
    if (const std::string end = low(p.path.substr(std::min(p.path.size(), p.path.rfind('.')))); end == ".jpg" || end == ".jpeg" || end == ".png" || end == ".gif") { to.body = "\x01p\x07" + number(0); to.pictures.push_back({p.path, ""}); return true; }
    if (kind == EPUB) { if (!get(p.path, s, MOST, true)) return false; }
    else { s.resize(std::min<size_t>(p.size, MOST)); if (!in->read(p.at, uint32_t(s.size()), s.data())) return false; }
    to.cut = p.size > s.size();
    if (kind != TEXT) {
        bool old = false;                            // (UTF-8 unless it isn't)
        for (char c : s) if (uint8_t(c) >= 0x80) { old = true; break; }
        if (old || s[0] == '\xEF' || s[0] == '\xFE' || s[0] == '\xFF') s = utf8(std::move(s));
        read(s, p.path, to);
        return true;
    }
    s = utf8(std::move(s));
    // Lines are put together into paragraphs, if that's how they seem to have been cut.
    size_t lines = 0, longish = 0, longest = 0;
    for (size_t a = 0; a < s.size();) { const size_t e = std::min(s.find('\n', a), s.size()), n = e - a; if (n > 1) { lines++; if (n >= 45 && n <= 90) longish++; longest = std::max(longest, n); } a = e + 1; }
    const bool cut = lines > 6 && longish * 2 > lines && longest < 140;
    std::string& o = to.body; o.reserve(s.size() + s.size() / 32);
    bool more = false;
    for (size_t a = 0; a < s.size();) {
        const size_t e = std::min(s.find('\n', a), s.size());
        std::string_view l = std::string_view(s).substr(a, e - a);
        a = e + 1;
        while (!l.empty() && uint8_t(l.back()) <= 32) l.remove_suffix(1);
        if (l.empty()) { more = false; continue; }
        const bool in_ = l[0] == ' ' || l[0] == '\t';
        while (!l.empty() && uint8_t(l[0]) <= 32) l.remove_prefix(1);
        if (more && cut && !in_) o += ' ';
        else {
            const bool name = !more && l.size() < 60 && (!l.compare(0, 7, "CHAPTER") || !l.compare(0, 7, "Chapter"));
            o += o.empty() ? "\x01" : "\n\x01"; o += name ? '2' : more ? 'n' : 'p';
        }
        size_t since = 0;
        for (char ch : l) { if (uint8_t(ch) < 32) ch = ' '; if (++since > LONG && ch == ' ') { o += "\n\x01n"; since = 0; } else o += ch; }
        more = true;
    }
    return true;
}

int File::percent(int i, uint32_t at, uint32_t of) const {
    uint64_t all = 0, been = 0;
    for (int k = 0; k < count(); k++) { all += chapters[size_t(k)].size; if (k < i) been += chapters[size_t(k)].size; }
    if (of) been += uint64_t(chapters[size_t(i)].size) * at / of;
    return all ? int(been * 100 / all) : 0;
}
int File::from(int percent, uint32_t& at) const {
    uint64_t all = 0;
    for (auto& c : chapters) all += c.size;
    uint64_t to = all * uint64_t(std::clamp(percent, 0, 100)) / 100;
    for (int k = 0; k < count(); k++) { const uint32_t n = chapters[size_t(k)].size; if (to < n) { at = uint32_t(to * 1000 / n); return k; } to -= n; }
    at = 1000;
    return count() - 1;
}
bool File::find(const std::string& link, int& chapter_, std::string& id) const {
    const size_t h = link.find('#');
    const std::string p = link.substr(0, h);
    for (int i = 0; i < count(); i++) if (chapters[size_t(i)].path == p) { chapter_ = i; id = h == link.npos ? "" : link.substr(h + 1); return true; }
    return false;
}
}
