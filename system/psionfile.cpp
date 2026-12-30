// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "psionfile.h"
#include "book.h"
#include "document.h"
#include "opl/draw.h"
#include "picture.h"
#include <algorithm>
#include <cstring>

namespace psion {
#ifdef PSION_CHECK
int differ = 0;
#endif
namespace {
using D = Document;
using B = Book;
constexpr const char *DAMAGED = "It's damaged, or it's a kind that can't be read here", *LOCKED = "It has a password. Open it in the Psion's own program, take that off, and save it again";

// Anything past the end is nought, and says so.
struct In {
    const std::string& s; size_t p = 0, base = 0; bool bad = false;          // base: where what it's in starts, as that's what places are from
    explicit In(const std::string& f, size_t at = 0, size_t from = 0) : s(f), p(from + at), base(from) {}
    uint8_t b() { if (p >= s.size()) { bad = true; return 0; } return uint8_t(s[p++]); }
    uint32_t w() { const uint32_t v = b(); return v | uint32_t(b()) << 8; }
    uint32_t l() { const uint32_t v = w(); return v | w() << 16; }
    int32_t i() { return int32_t(l()); }
    double f() { uint64_t v = l(); v |= uint64_t(l()) << 32; double d; memcpy(&d, &v, 8); return d; }
    // How long something is, in as many bytes as that takes.
    uint32_t x() { const uint32_t v = b(); if (!(v & 1)) return v >> 1; if (!(v & 2)) return (v | uint32_t(b()) << 8) >> 2; uint32_t n = v | uint32_t(b()) << 8; n |= w() << 16; return n >> 3; }
    uint32_t c() { const uint32_t v = b(); return (v & 3) == 2 ? v >> 2 : (v | uint32_t(b()) << 8) >> 3; }
    std::string take(size_t n) { if (n > s.size() - std::min(p, s.size())) { bad = true; n = s.size() - std::min(p, s.size()); } std::string o = s.substr(std::min(p, s.size()), n); p += n; return o; }
    void to(size_t at) { p = base + at; }
    void skip(size_t n) { if (n > s.size() - std::min(p, s.size())) { bad = true; p = s.size(); } else p += n; }
};

const uint16_t HIGH[32] = {0x20AC, 0, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0, 0x17E, 0x178};
std::string letter(uint32_t c) {
    if (c >= 0x80 && c < 0xA0) c = HIGH[c - 0x80];
    std::string o;
    if (!c) return o;
    if (c < 0x80) o += char(c); else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); } else { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
    return o;
}
std::string words(const std::string& s) { std::string o; for (uint8_t c : s) if (c >= 32) o += letter(c); else if (c == 9 || c == 10 || c == 15 || c == 16) o += ' '; else if (c == 11) o += '-'; else if (c == 6 || c == 7) o += '\n'; return o; }

struct Sections {
    std::vector<std::pair<uint32_t, uint32_t>> all;
    bool read(const std::string& s, size_t base, size_t from) {              // from: where it says where they are, from base
        In f(s, from, base); f.to(f.l());
        for (int n = f.b() / 2; n--;) { const uint32_t id = f.l(); all.push_back({id, f.l()}); }
        return !f.bad;
    }
    uint32_t operator[](uint32_t id) const { for (auto& a : all) if (a.first == id) return a.second; return 0; }
};

// ------------------------------------------------------------ how things look, which both have

struct Paragraph { D::Shape shape; bool page = false; int bullet = -1; std::vector<D::Tab> tabs; D::Border border; bool lines = false; uint32_t apart = 0; };
struct Letters { int on = 0, off = 0; std::string font; int size = 0; int32_t colour = D::SAME; };

int32_t colour(In& f) { const uint32_t r = f.b(), g = f.b(); return int32_t(r << 16 | g << 8 | f.b()); }
int16_t twips(int32_t v) { return int16_t(std::clamp<int32_t>(v, -31680, 31680)); }
std::string font(In& f) { const int n = f.b(); std::string s = n ? f.take(size_t(n - 1)) : ""; f.b(); return words(s); }

void sees(In& f, Paragraph& p) {
    const uint32_t n = f.l(); const size_t end = f.p + n;
    while (f.p < end && !f.bad) {
        const int k = f.b();
        D::Shape& s = p.shape;
        switch (k) {
            case 0x01: { const int32_t c = colour(f); s.shade = c == 0xFFFFFF ? D::AUTO : c; break; }
            case 0x02: s.left = twips(f.i()); break;
            case 0x03: s.right = twips(f.i()); break;
            case 0x04: s.first = twips(f.i()); break;
            case 0x05: { static const uint8_t WAY[4] = {D::LEFT, D::CENTRE, D::RIGHT, D::BOTH}; s.align = WAY[f.b() & 3]; break; }
            case 0x06: f.b(); break;
            case 0x07: if (const int v = f.i(); v > 0) { s.line = twips(v); if (!s.rule) s.rule = 2; } break;
            case 0x08: s.rule = f.b() ? 1 : 2; break;
            case 0x09: s.before = twips(f.i()); break;
            case 0x0A: s.after = twips(f.i()); break;
            case 0x0B: if (f.b()) s.keep |= 2; break;
            case 0x0C: if (f.b()) s.keep |= 1; break;
            case 0x0D: p.page = f.b(); break;
            case 0x0E: case 0x0F: f.b(); break;
            case 0x10: p.apart = f.l(); break;
            case 0x11: case 0x12: case 0x13: case 0x14: {
                static const uint8_t SIDE[4] = {0, 2, 1, 3}, LINE[7] = {0, 1, 2, 3, 4, 4, 4};
                D::Side& e = p.border.side[SIDE[k - 0x11]];
                const int line = f.b(); const uint32_t thick = f.l(); const int32_t c = colour(f); f.b();
                e.line = line < 7 ? LINE[line] : 1; e.size = uint8_t(std::clamp<uint32_t>(thick * 2 / 5, 4, 96)); e.colour = c ? c : int32_t(D::AUTO); p.lines = true;
                break;
            }
            case 0x15: { const size_t e = f.p + 1 + uint8_t(f.p < f.s.size() ? f.s[f.p] : 0); f.b(); f.l(); p.bullet = f.b(); f.p = e; break; }
            case 0x16: f.l(); break;
            case 0x17: { D::Tab t; t.at = twips(f.i()); const int way = f.b(); t.way = way == 2 ? D::CENTRE : way == 3 ? D::RIGHT : D::LEFT; if (p.tabs.size() < 40) p.tabs.push_back(t); break; }
            default: f.p = end;                      // it isn't known how long it is
        }
    }
    f.p = std::min(end, f.s.size());
}
void sees(In& f, Letters& a) {
    const uint32_t n = f.l(); const size_t end = f.p + n;
    auto mark = [&](int m, bool on) { if (on) { a.on |= m; a.off &= ~m; } else { a.off |= m; a.on &= ~m; } };
    while (f.p < end && !f.bad) switch (f.b()) {
        case 0x19: { const int32_t c = colour(f); a.colour = c ? c : int32_t(D::AUTO); break; }
        case 0x1A: colour(f); break;
        case 0x1C: a.size = std::clamp<int>(f.i() / 10, 0, 1000); break;
        case 0x1D: mark(D::SLOPE, f.b()); break;
        case 0x1E: mark(D::BOLD, f.b()); break;
        case 0x1F: { const int v = f.b(); mark(D::RAISED, v == 1); mark(D::LOWERED, v == 2); break; }
        case 0x20: mark(D::UNDER, f.b()); break;
        case 0x21: mark(D::STRUCK, f.b()); break;
        case 0x22: a.font = font(f); break;
        case 0x18: case 0x1B: case 0x23: case 0x24: f.b(); break;
        default: f.p = end;
    }
    f.p = std::min(end, f.s.size());
}

// ------------------------------------------------------------ Word

struct Reader {
    const std::string& s;
    D& d;
    size_t total = 0;
    std::vector<uint8_t> kinds;                      // which of the document's styles each of its own is

    void lose(const char* what) { if (d.lost.find(what) == d.lost.npos) { if (!d.lost.empty()) d.lost += ", "; d.lost += what; } }
    D::Looks shown(const Letters& a) { D::Looks l; l.on = uint8_t(a.on); l.off = uint8_t(a.off); if (!a.font.empty()) l.ink.font = d.addFont(a.font); l.ink.size = uint16_t(a.size); l.ink.colour = a.colour; return l; }
    static void lay(D::Looks& a, const D::Looks& b) {        // b on top of a
        a.on = uint8_t((a.on & ~b.off) | b.on); a.off = uint8_t((a.off & ~b.on) | b.off);
        a.ink = D::over(a.ink, b.ink);
    }
    D::Shape shape(const Paragraph& p) {
        D::Shape o = p.shape;
        if (!p.tabs.empty()) { auto t = p.tabs; std::sort(t.begin(), t.end(), [](const D::Tab& a, const D::Tab& b) { return a.at < b.at; }); o.tabs = d.addTabs(t); }
        if (p.lines) { D::Border b = p.border; for (auto& e : b.side) e.space = uint8_t(std::min<uint32_t>(p.apart / 20, 31)); o.border = d.addBorder(b); }
        return o;
    }
    // How a paragraph is, with nothing that its style says anyway.
    void place(D::Para& to, const Paragraph& p) {
        D::Shape o = shape(p);
        const D::Shape& has = d.styles[to.kind].all.shape;
        for (auto m : {&D::Shape::left, &D::Shape::right, &D::Shape::first, &D::Shape::before, &D::Shape::after}) if (o.*m == has.*m) o.*m = D::UNSET;
        if (o.line == has.line && o.rule == has.rule) { o.line = D::UNSET; o.rule = 0; }
        if (o.line == D::UNSET) o.rule = 0;
        if (o.align == has.align) o.align = 255;
        if (o.shade == has.shade) o.shade = D::SAME;
        if (p.bullet >= 0) {
            to.list = D::BULLET;
            const int in = std::min<int>(p.shape.left == D::UNSET ? 0 : p.shape.left, (p.shape.left == D::UNSET ? 0 : p.shape.left) + (p.shape.first == D::UNSET ? 0 : p.shape.first));
            to.level = uint8_t(std::clamp(in / 360, 0, 3));
            o.left = o.first = D::UNSET;
        }
        to.own = o; to.page = to.page || p.page;
    }

    void styles(size_t at, size_t base) {
        In f(s, at, base);
        Paragraph p; Letters a;
        sees(f, p); sees(f, a); f.l();
        D::Looks l; l.ink = {d.addFont("Times New Roman"), 20, D::AUTO, D::AUTO};
        l.shape.left = l.shape.right = l.shape.first = l.shape.before = l.shape.after = 0; l.shape.line = 240; l.shape.rule = 0; l.shape.align = D::LEFT; l.shape.shade = D::AUTO;
        lay(l, shown(a)); D::Shape o = shape(p); if (o.line == D::UNSET) o.rule = 0; l.shape = D::over(l.shape, o);
        d.styles[D::BODY].own = l; d.settle();
        kinds.assign(1, D::BODY);
        for (int n = f.b(); n--;) f.l();             // the keys for them
        const int n = f.b();
        for (int i = 0; i < n && !f.bad; i++) {
            const std::string name = words(f.take(f.c()));
            f.l(); const uint32_t level = f.l();
            Letters ca; Paragraph cp; sees(f, ca); sees(f, cp);
            if (f.bad) break;
            int kind = -1;
            if ((name[0] == 'H' || name[0] == 'h') && name.back() >= '1' && name.back() <= '3') kind = name.back() - '1' + D::HEAD1;
            else if (name == "Title") kind = D::TITLE;
            else if (d.styles.size() < D::STYLES) { kind = int(d.styles.size()); d.styles.emplace_back(); d.styles.back().name = name; for (int k = 0; k < kind; k++) if (d.styles[size_t(k)].name == name) { d.styles.back().name += " 2"; break; } }
            if (kind < 0) kind = D::BODY;
            else {
                D::Style& t = d.styles[size_t(kind)];
                t.own = shown(ca); t.own.shape = shape(cp); if (t.own.shape.line == D::UNSET) t.own.shape.rule = 0;
                t.outline = uint8_t(std::min<uint32_t>(level, 9)); if (!t.outline && kind >= D::HEAD1 && kind <= D::HEAD3) t.outline = uint8_t(kind);
                d.settle();
            }
            kinds.push_back(uint8_t(kind));
        }
    }
    uint8_t kindOf(int id) const { const size_t k = id ? size_t(256 - id) : 0; return k < kinds.size() ? kinds[k] : uint8_t(D::BODY); }

    std::shared_ptr<D::Object> object(size_t at, size_t base, int w, int h) {
        In f(s, at, base);
        uint32_t show = 0, start = 0;
        for (int n = f.b() / 2; n--;) { const uint32_t id = f.l(), to = f.l(); if (id == 0x10000146) show = to; else if (id == 0x10000144) start = to; }
        if (f.bad || !start) return nullptr;
        const size_t from = base + start;
        bool full = true;
        if (show) { In g(s, show, base); full = g.b(); }
        Sections all;
        if (!all.read(s, from, 0)) return nullptr;
        if (const uint32_t pic = all[0x1000007D]) {
            In g(s, pic, from);
            int v[8]; for (int& k : v) k = int(g.w());
            g.w();
            opl::Bits b;
            if (!opl::bitmap(s, g.p, b)) return nullptr;
            const uint32_t len = g.l(); g.p += len - 4;
            g.w(); g.w();
            uint32_t cut[4]; for (uint32_t& c : cut) c = g.l();                 // left, right, top, bottom
            // All of what's shown, with what there is of it where it goes, less what's been cut off.
            const int tw = v[0] > 0 && v[0] <= 2048 ? v[0] : b.w, th = v[1] > 0 && v[1] <= 2048 ? v[1] : b.h;
            auto part = [&](uint32_t c, int of) { return g.bad ? 0 : int(std::min<uint64_t>(uint64_t(c) / 12, uint64_t(of))); };
            const int x0 = std::min(part(cut[0], tw * 1), tw - 1), x1 = std::max(x0 + 1, tw - part(cut[1], tw)), y0 = std::min(part(cut[2], th), th - 1), y1 = std::max(y0 + 1, th - part(cut[3], th));
            opl::Bits o; if (!o.make(x1 - x0, y1 - y0)) return nullptr;
            for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) o.set(x - x0, y - y0, b.at(x - v[2], y - v[3]));
            auto r = std::make_shared<D::Object>();
            r->picture.data = picture::png(o.d.data(), o.w, o.h, o.row); r->picture.kind = "png";
            r->picture.w = full && w > 0 ? w : o.w * 15; r->picture.h = full && h > 0 ? h : o.h * 15;
            return r;
        }
        if (all[0x1000011D]) return table(from, all);
        return nullptr;
    }
    std::shared_ptr<D::Object> table(size_t from, const Sections& all);

    // Words with how they look, which is at at if that isn't 0. fields: what's to be worked out as it's printed.
    struct Field { size_t at, n; char32_t what; };
    void text(const std::string& t, size_t at, size_t base, std::vector<D::Para>& out, const D::Looks& under, const Paragraph& first, const std::vector<Field>& fields = {}) {
        struct Kind { uint32_t id; Paragraph p; Letters a; int style; };
        struct Part { size_t n; int kind; Paragraph p; int style; uint32_t parts; };
        std::vector<Kind> list; std::vector<Part> parts;
        In f(s, at, base);
        uint32_t inks = 0;
        if (at) {
            const bool styled = f.w();
            for (int n = f.b(); n-- && !f.bad;) { Kind k{f.l(), first, {}, 0}; sees(f, k.p); if (styled) k.style = f.b(); sees(f, k.a); list.push_back(std::move(k)); }
            for (uint32_t n = f.l(); n-- && !f.bad;) {
                Part p{f.l(), f.b(), first, 0, 0};
                if (!p.kind) { sees(f, p.p); if (styled) p.style = f.b(); p.parts = f.l(); }
                parts.push_back(std::move(p));
            }
            inks = f.l();
            if (f.bad) { parts.clear(); inks = 0; }
        }
        size_t i = 0, field = 0;
        D::Para now; bool page = false, some = false;
        D::Looks looks_;
        const Paragraph* lay_ = &first;
        auto begin = [&](int style) { now = {}; now.kind = kindOf(style); place(now, *lay_); if (page) now.page = true; page = false; some = false; };
        auto mark = [&](const D::Looks& l) { const uint8_t has = d.styles[now.kind].all.on; return uint16_t(d.addInk(l.ink) | ((l.on & ~has) | (l.off & has))); };
        auto put = [&](const std::string& w, uint16_t m) { if (total + w.size() > D::MOST) return; total += w.size(); now.text += w; now.marks.append(w.size(), char16_t(m)); some = true; };
        int style = 0;
        auto end = [&] { out.push_back(std::move(now)); total++; begin(style); };
        // n letters that look like that.
        auto run = [&](size_t n, const D::Looks& l, const std::shared_ptr<D::Object>& o) {
            uint16_t m = mark(l);
            for (const size_t e = std::min(i + n, t.size()); i < e; i++) {
                while (field < fields.size() && fields[field].at + fields[field].n <= i) field++;
                if (field < fields.size() && i >= fields[field].at) { if (i == fields[field].at) put(letter(uint32_t(fields[field].what)), m); continue; }
                const uint8_t c = uint8_t(t[i]);
                switch (c) {
                    case 6: end(); m = mark(l); break;
                    case 7: put("\n", m); break;
                    case 8: if (some || now.object) end(); page = true; if (i + 1 < t.size() && t[i + 1] != 6) { now.page = true; page = false; } m = mark(l); break;
                    case 9: case 10: put("\t", m); break;
                    case 11: put("-", m); break;
                    case 14: if (o) { if (some || now.object) end(); now.object = o; m = mark(l); } break;
                    case 15: put(" ", m); break;
                    case 16: put("\xC2\xA0", m); break;
                    default: if (c >= 32) put(letter(c), m);
                }
            }
        };
        begin(0);
        for (auto& p : parts) {
            Letters a; const Paragraph* look = &p.p; style = p.style;
            if (p.kind) for (auto& k : list) if (k.id == uint32_t(p.kind)) { look = &k.p; a = k.a; style = k.style; }
            lay_ = look;
            const bool was = page; begin(style); if (was) now.page = true;
            looks_ = under; lay(looks_, shown(a));
            const size_t e = std::min(i + p.n, t.size());
            for (uint32_t n = p.parts; n-- && inks && !f.bad; inks--) {
                const int kind = f.b(); const uint32_t len = f.l();
                Letters b; sees(f, b);
                std::shared_ptr<D::Object> o;
                if (kind) {
                    f.l(); const uint32_t where = f.l(); const int w = int(std::min<uint32_t>(f.l(), 31680)), h = int(std::min<uint32_t>(f.l(), 31680));
                    if (!f.bad && !(o = object(where, base, w, h))) lose("things from other programs");
                }
                D::Looks l = looks_; lay(l, shown(b));
                run(std::min<size_t>(len, e - std::min(i, e)), l, o);
            }
            if (i < e) run(e - i, looks_, nullptr);
            if (Document::breathe) Document::breathe();
        }
        if (i < t.size()) { static const Paragraph NONE; lay_ = parts.empty() ? &first : &NONE; style = 0; if (parts.empty() || some) begin(0); run(t.size() - i, under, nullptr); }
        if (some || now.object) out.push_back(std::move(now));
        if (total >= D::MOST) lose("the end of it, as it's too long");
    }

    // The words at the top or the bottom of pages, and TextEd's.
    void inside(In& f, std::vector<D::Para>& out, const D::Looks& under, const Paragraph& p) {
        if (f.l() != 0x1000005C) { f.bad = true; return; }
        uint32_t swaps = 0, layout = 0, id;
        for (int n = 0; (id = f.l()) != 0x10000064 && !f.bad && n < 9; n++) { const uint32_t to = f.l(); if (id == 0x10000063) swaps = to; else if (id == 0x10000066) layout = to; }
        const std::string t = f.take(f.x());
        std::vector<Field> fields;
        if (swaps) {
            In g(s, swaps, f.base);
            size_t at_ = 0;
            for (uint32_t n = g.l(); n-- && !g.bad;) {
                at_ += g.l(); const uint32_t len = g.l(), what = g.l(), how = g.l();
                bool known = what == 0x10000060 || what == 0x10000061;
                if (what == 0x1000005F && how) { In h(s, how, f.base); known = h.take(h.b()).find('D') != std::string::npos; }          // only a time stays as it was
                if (known && at_ + len <= t.size()) fields.push_back({at_, len, what == 0x10000060 ? D::PAGE : what == 0x10000061 ? D::PAGES : D::DATE});
                at_ += len;
            }
        }
        text(t, layout, f.base, out, under, p, fields);
    }
    void page(size_t at, size_t base) {
        In f(s, at, base);
        f.l(); f.l(); f.l();
        D::Page g;
        g.left = twips(f.i()); g.right = twips(f.i()); g.top = twips(f.i()); g.bottom = twips(f.i());
        for (auto* l : {&d.header, &d.footer}) {
            const bool any = f.b(); f.b(); f.b(); f.b(); f.b();
            if (!any) continue;
            Paragraph p; Letters a;
            sees(f, p); sees(f, a);
            inside(f, *l, shown(a), p);
            if (f.bad) return;
            if (std::none_of(l->begin(), l->end(), [](const D::Para& q) { return !q.text.empty() || q.object; })) l->clear();
        }
        f.l(); g.w = twips(f.i()); g.h = twips(f.i());
        if (!f.bad && g.w > 1440 && g.h > 1440 && g.left >= 0 && g.right >= 0 && g.left + g.right < g.w - 700 && g.top >= 0 && g.bottom >= 0 && g.top + g.bottom < g.h - 700) d.page = g;
    }
};
}

const char* read(const std::string& s, Document& d) {
    d.plain();
    const uint32_t kind = kindOf(s);
    Sections all;
    if ((kind != WORD && kind != TEXT) || !all.read(s, 0, 16)) { d.paras.emplace_back(); return DAMAGED; }
    Reader r{s, d, 0, {}};
    const char* why = nullptr;
    if (all[0x100000CD]) why = LOCKED;
    else if (kind == TEXT) { In f(s, all[TEXT]); r.inside(f, d.paras, {}, {}); if (f.bad) why = DAMAGED; }
    else {
        if (const uint32_t a = all[0x10000104]) r.styles(a, 0);
        if (const uint32_t a = all[0x10000105]) r.page(a, 0);
        if (const uint32_t a = all[0x10000106]) { In f(s, a); const std::string t = f.take(f.x()); if (f.bad) why = DAMAGED; else r.text(t, all[0x10000143], 0, d.paras, {}, {}); } else why = DAMAGED;
    }
    if (why) d.plain();
    if (d.paras.empty()) d.paras.emplace_back();
    return why;
}

// ------------------------------------------------------------ Sheet

namespace {
struct Sum { std::string s; int tight; bool round = false; };            // a part of a formula, and how tightly it holds together
constexpr int WHOLE = 9;
const char* const NAMES[] = {"FALSE", "IF", "TRUE", "CELL", "ERROR.TYPE", "ISBLANK", "ISERR", "ISERROR", "ISLOGICAL", "ISNA", "ISNONTEXT", "ISNUMBER", "ISTEXT", "N", "TYPE", "ADDRESS", "COLUMN", "COLUMNS", "HLOOKUP", "INDEX", "INDIRECT", "LOOKUP", "OFFSET", "ROW", "ROWS", "VLOOKUP",
    "CHAR", "CODE", "EXACT", "FIND", "LEFT", "LEN", "LOWER", "MID", "PROPER", "REPLACE", "REPT", "RIGHT", "FIXED", "T", "TRIM", "UPPER", "VALUE", "DATE", "DATEVALUE", "DAY", "HOUR", "MINUTE", "MONTH", "NOW", "SECOND", "TODAY", "TIME", "TIMEVALUE", "YEAR",
    "ABS", "ACOS", "ASIN", "ATAN", "ATAN2", "COS", "DEGREES", "EXP", "FACT", "INT", "LN", "LOG10", "MOD", "PI", "RADIANS", "RAND", "ROUND", "SIGN", "SIN", "SQRT", "SUMPRODUCT", "TAN", "TRUNC", "CTERM", "DDB", "FV", "IRR", "NPV", "PMT", "PV", "RATE", "SLN", "SYD", "TERM", "COMBIN", "PERMUT",
    "AVERAGE", "CHOOSE", "COUNT", "COUNTA", "COUNTBLANK", "MAX", "MIN", "PRODUCT", "STDEVP", "STDEV", "SUM", "SUMSQ", "VARP", "VAR"};       // from 33
const uint8_t TAKES[] = {0, 3, 0, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 3, 3, 1, 3, 3, 1, 1, 3, 1, 1, 2, 3, 2, 1, 1, 3, 1, 4, 2, 2, 2, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 0, 1, 0, 3, 1, 1,
    1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 0, 1, 0, 2, 1, 1, 1, 2, 1, 1, 3, 4, 3, 2, 2, 3, 3, 3, 3, 4, 3, 2, 2};
constexpr int FIRST = 0x33, MANY = 0x8E;             // from there on they take as many as they like

struct Value { uint32_t id; std::string name, is; bool place; };             // something with a name

struct Tables {
    const std::string& s;
    std::vector<std::string> sums;                   // as they are in the file
    std::vector<Value> names;
    std::string own;                                 // the table's name

    static std::string number(double n) { char b[40]; for (int k : {15, 17}) { snprintf(b, sizeof b, "%.*g", k, n); if (strtod(b, nullptr) == n) break; } return b; }
    static std::string quoted(const std::string& w) { std::string o = "\""; for (char c : w) { if (c == '"') o += c; o += c; } return o + "\""; }
    static std::string place(In& f, int r, int c) {
        const uint32_t a = f.w(), b = f.w(); f.b();
        auto way = [](uint32_t v, int from) { const int n = int(v & 0x3FFF); return (v & 0x4000 ? 0 : from) + (v & 0x8000 ? -n : n); };
        const int y = way(a, r), x = way(b, c);
        if (y < 0 || y >= B::ROWS || x < 0 || x >= B::COLUMNS) return "#REF!";
        return (b & 0x4000 ? "$" : "") + B::columnName(x) + (a & 0x4000 ? "$" : "") + std::to_string(y + 1);
    }
    std::string held(const Sum& a, int by) const { return a.tight < by ? "(" + a.s + ")" : a.s; }

    // One formula's worth, as Excel would have it. r and c: whose it is. "" if it can't be.
    bool parts(In& f, size_t end, int r, int c, std::vector<Sum>& on, int deep) {
        auto pop = [&] { if (on.empty()) { f.bad = true; return Sum{"0", WHOLE}; } Sum a = std::move(on.back()); on.pop_back(); return a; };
        while (f.p < end && !f.bad) {
            const int m = f.b();
            if (m == 0x15 || m == 0x2A || m == 0x2B) { f.p--; return !on.empty() || m != 0x15; }
            if (m >= 0x01 && m <= 0x0B) {
                static const char* const SIGNS[] = {"<", "<=", ">", ">=", "<>", "=", "+", "-", "*", "/", "^"}; static const uint8_t HOW[] = {1, 1, 1, 1, 1, 1, 3, 3, 4, 4, 6};
                const Sum b = pop(), a = pop(); const int h = HOW[m - 1];
                on.push_back({held(a, m == 0x0B ? 7 : h) + SIGNS[m - 1] + held(b, h + 1), h});
            } else if (m == 0x11) { const Sum b = pop(), a = pop(); on.push_back({held(a, 2) + "&" + held(b, 2), 2}); }
            else if (m == 0x0C || m == 0x0D) { const Sum a = pop(); on.push_back({(m == 0x0D ? "-" : "") + held(a, m == 0x0D ? WHOLE : 0), m == 0x0D ? 5 : a.tight}); }
            else if (m == 0x0E) { const Sum a = pop(); on.push_back({"NOT" + (a.round ? a.s : "(" + a.s + ")"), WHOLE}); }
            else if (m == 0x0F || m == 0x10) { const Sum b = pop(), a = pop(); on.push_back({(m == 0x0F ? "AND(" : "OR(") + a.s + "," + b.s + ")", WHOLE}); }
            else if (m == 0x12) { const Sum a = pop(); on.push_back({"(" + a.s + ")", WHOLE, true}); }
            else if (m == 0x1F) { const double n = f.f(); on.push_back({number(n), n < 0 ? 5 : WHOLE}); }
            else if (m == 0x20) { const int32_t n = f.i(); on.push_back({std::to_string(n), n < 0 ? 5 : WHOLE}); }
            else if (m == 0x25) { const uint32_t id = f.l(); const Value* v = nullptr; for (auto& n : names) if (n.id == id) v = &n; on.push_back({v ? v->place ? v->name : v->is : "#NAME?", v && v->is[0] == '-' && !v->place ? 5 : WHOLE}); }
            else if (m == 0x26) on.push_back({quoted(words(f.take(f.b()))), WHOLE});
            else if (m == 0x27) on.push_back({place(f, r, c), WHOLE});
            else if (m == 0x28 || m == 0x29) { const std::string a = place(f, r, c), b = place(f, r, c); on.push_back({a[0] == '#' || b[0] == '#' ? "#REF!" : a + ":" + b, WHOLE}); }
            else if (m >= MANY && m < MANY + 14) {
                std::string o; int n = 0;
                if (deep > 12) return false;
                for (int k = 0x2A; k == 0x2A && !f.bad;) {
                    std::vector<Sum> in;
                    if (!parts(f, end, r, c, in, deep + 1)) return false;
                    for (auto& q : in) { if (n++) o += ','; o += q.s; }       // (places have nothing between them and the next)
                    k = f.b();
                    if (k != 0x2A && k != 0x2B) return false;
                }
                if (f.b() != m) return false;
                f.w();
                on.push_back({std::string(NAMES[m - FIRST]) + "(" + o + ")", WHOLE});
            } else if (m >= FIRST && m < MANY) {
                const int k = m - FIRST; Sum a[4]; for (int n = TAKES[k]; n--;) a[n] = pop();
                std::string o;
                // These aren't quite as they are in Excel.
                switch (m) {
                    case 0x88: on.push_back({"(" + held(a[0], 5) + "/" + held(a[1], 5) + ")^(1/" + held(a[2], 5) + ")-1", 3}); continue;
                    case 0x81: on.push_back({"LN(" + held(a[1], 5) + "/" + held(a[2], 5) + ")/LN(1+" + held(a[0], 4) + ")", 4}); continue;
                    case 0x8B: on.push_back({"LN(1+" + held(a[2], 5) + "*" + held(a[1], 5) + "/" + held(a[0], 5) + ")/LN(1+" + held(a[1], 4) + ")", 4}); continue;
                    case 0x76: on.push_back({held(a[0], 3) + "-" + held(a[1], 5) + "*TRUNC(" + held(a[0], 4) + "/" + held(a[1], 5) + ")", 3}); continue;          // its sign goes with the first one
                    case 0x59: o = "FIXED(" + a[0].s + "," + a[1].s + ",TRUE)"; break;
                    case 0x84: o = "IRR(" + a[1].s + "," + a[0].s + ")"; break;
                    case 0x6E: o = "ATAN2(" + a[0].s + "," + a[1].s + ")"; break;
                    case 0x33: case 0x35: o = NAMES[k]; break;
                    default: o = std::string(NAMES[k]) + "("; for (int n = 0; n < TAKES[k]; n++) { if (n) o += ','; o += a[n].s; } o += ')';
                }
                on.push_back({o, WHOLE});
            } else return false;
        }
        return !on.empty();
    }
    std::string formula(size_t i, int r, int c) {
        if (i >= sums.size()) return "";
        const std::string& t = sums[sums.size() - 1 - i];
        In f(t); std::vector<Sum> on;
        return parts(f, t.size(), r, c, on, 0) && !f.bad && on.size() == 1 && on[0].s.size() < 2000 ? "=" + on[0].s : "";
    }
};

struct Seen { B::Look look; bool words = false; };   // words: it's to be shown as it is
// What a number's shown as.
void format(In& f, B::Look& l) {
    f.b(); const int k = f.b() >> 1, places = f.b() >> 1;
    l.places = uint8_t(std::min(places, 9));
    if (k >= 0x08 && k <= 0x1A) { static const uint8_t WAY[] = {1, 1, 1, 1, 1, 0, 0, 0, 3, 3, 3, 3, 2, 1, 1, 1, 1, 1, 1}; l.format = B::DATE; l.places = WAY[k - 8]; return; }
    if (k >= 0x1B && k <= 0x1E) { l.format = B::TIME; l.places = 0; return; }
    switch (k) { case 1: case 5: l.format = B::FIXED; break; case 2: l.format = B::SCIENCE; break; case 3: l.format = B::POUNDS; break; case 4: l.format = B::PERCENT; break; default: l.format = B::PLAIN; l.places = 2; }
}
void layout(In& f, B::Look& l, B& b) {
    f.b();
    const int has = f.b();
    if (has & 1) {
        Paragraph p; sees(f, p);
        if (p.shape.align != 255) l.align = p.shape.align == D::CENTRE ? B::CENTRE : p.shape.align == D::RIGHT ? B::RIGHT : p.shape.align == D::LEFT ? B::LEFT : B::USUAL;
        if (p.shape.shade != D::SAME) l.shade = p.shape.shade == D::AUTO ? uint8_t(0) : B::colour(p.shape.shade);
        if (p.lines) for (int i = 0; i < 4; i++) { const D::Side& e = p.border.side[i]; l.lines = uint8_t((l.lines & ~(3 << i * 2)) | (!e.line ? 0 : e.line == 2 ? 3 : e.size > 8 ? 2 : 1) << i * 2); }
    }
    if (has & 2) {
        Letters a; sees(f, a);
        if ((a.on | a.off) & D::BOLD) l.bold = a.on & D::BOLD;
        if ((a.on | a.off) & D::SLOPE) l.slope = a.on & D::SLOPE;
        if ((a.on | a.off) & D::UNDER) l.under = a.on & D::UNDER;
        if (a.colour != D::SAME) l.ink = a.colour > 0 ? B::colour(a.colour) : uint8_t(0);
        if (!a.font.empty()) l.face = a.font == b.usualFace ? uint8_t(0) : B::face(a.font);
        if (a.size) { const int z = std::clamp(a.size, 8, 240); l.size = z == b.usualSize ? uint8_t(0) : uint8_t(z); if (l.size) B::sized = true; }
    }
    if (has & 4) format(f, l);
}
void lose(B& b, const char* what) { if (b.lost.find(what) == b.lost.npos) { if (!b.lost.empty()) b.lost += ", "; b.lost += what; } }

const char* sheet(const std::string& s, size_t base, const Sections& all, B& b) {
    b.fresh();
    const uint32_t book = all[0x1000011D];
    if (!book) return DAMAGED;
    In f(s, book, base);
    const int kind = f.b();
    f.l(); const uint32_t sums = f.l(), sheets = f.l(), names = f.l(), called = kind >= 4 ? f.l() : 0;
    Tables t{s, {}, {}, "Sheet1"};
    if (called) { In g(s, called, base); g.b(); if (std::string n = words(g.take(g.c())); !g.bad && !n.empty() && n.find_first_of("[]:*?/\\'") == n.npos) t.own = n.substr(0, 31); }
    B::Table& table = b.tables[0]; table.name = t.own;
    {
        In g(s, names, base); g.b();
        for (uint32_t n = g.x(); n-- && !g.bad;) {
            Value v; v.name = words(g.take(g.c())); v.place = false;
            switch (g.b()) {
                case 0: v.is = std::to_string(g.i()); break;
                case 1: v.is = Tables::number(g.f()); break;
                case 2: v.is = Tables::quoted(words(g.take(g.c()))); break;
                case 3: { g.b(); const uint32_t r = g.l(), c = g.l(); v.place = true; if (r < B::ROWS && c < B::COLUMNS) v.is = B::quoted(t.own) + "!$" + B::columnName(int(c)) + "$" + std::to_string(r + 1); break; }
                case 4: { g.b(); const uint32_t r = g.l(), c = g.l(), y = g.l(), x = g.l(); v.place = true; if (r < B::ROWS && c < B::COLUMNS && y < B::ROWS && x < B::COLUMNS) v.is = B::quoted(t.own) + "!$" + B::columnName(int(c)) + "$" + std::to_string(r + 1) + ":$" + B::columnName(int(x)) + "$" + std::to_string(y + 1); break; }
                default: g.bad = true;
            }
            v.id = g.l();
            if (g.bad) break;
            if (v.place) { if (!v.is.empty() && B::canName(v.name) && b.names.size() < 200) b.names.push_back({v.name, v.is}); else { v.place = false; if (v.is.empty()) v.is = "#REF!"; } }
            t.names.push_back(std::move(v));
        }
    }
    { In g(s, sums, base); g.b(); for (uint32_t n = g.x(); n-- && !g.bad;) t.sums.push_back(g.take(g.c())); }
    In g(s, sheets, base); g.b(); if (!g.x()) return DAMAGED;
    g.b(); g.to(g.l());
    g.b(); const bool noughts = g.b();
    b.usualFace = "Arial"; b.usualSize = 20;
    // Its usual letters are the table's.
    { In h = g; h.b(); const int has = h.b(); if (has & 1) { Paragraph p; sees(h, p); } if (has & 2) { Letters a; sees(h, a); if (!a.font.empty()) b.usualFace = a.font; if (a.size) b.usualSize = uint8_t(std::clamp(a.size, 8, 240)); } }
    B::Look usual; layout(g, usual, b);
    const uint32_t rows = g.l(), columns = g.l(), cells = g.l(), grid = g.l();
    if (g.bad) return DAMAGED;
    std::map<int, B::Look> of[2];
    for (int k = 0; k < 2; k++) { In h(s, k ? columns : rows, base); h.b(); for (uint32_t n = h.x(); n-- && !h.bad;) { const int i = int(h.x()); B::Look l = usual; layout(h, l, b); if (!h.bad) of[k][i] = l; } }
    In h(s, cells, base); h.b(); h.b();
    size_t many = 0;
    for (uint32_t n = h.x(); n-- && !h.bad;) {
        const uint32_t at = h.b(), more = h.w(), where = at | more << 8;
        const int c = int(where >> 2 & 0xFF), r = int(where >> 10 & 0x3FFF), flags = h.b();
        B::Cell x;
        auto i = of[0].find(r); if (i != of[0].end()) x.look = i->second; else if (i = of[1].find(c); i != of[1].end()) x.look = i->second; else x.look = usual;
        std::string words_;
        switch (flags >> 5) {
            case 0: break;
            case 1: x.type = B::NUMBER; x.n = h.i(); break;
            case 2: x.type = B::TRUTH; x.n = h.b() != 0; break;
            case 3: { static const uint8_t WHICH[8] = {B::VALUE, B::REFERENCE, B::DIVIDE, B::VALUE, B::REFERENCE, B::NAME, B::NUMERIC, B::MISSING}; x.type = B::WRONG; x.n = WHICH[h.w() & 7]; break; }
            case 4: x.type = B::NUMBER; x.n = h.f(); break;
            case 5: words_ = words(h.take(h.c())); x.type = words_.empty() ? B::EMPTY : B::WORDS; break;
            default: h.bad = true;
        }
        if (flags & 0x10) layout(h, x.look, b);
        x.look.open = flags & 4;
        std::string sum;
        if (flags & 8) { sum = t.formula(h.x(), r, c); if (sum.empty()) lose(b, "some of the sums"); }
        if (h.bad) break;
        if (sum.empty()) x.text = words_; else { if (x.type == B::WORDS && words_.empty()) x.type = B::EMPTY; x.text = sum; x.answer = words_; }
        if (!noughts && x.type == B::NUMBER && x.n == 0 && sum.empty()) x.look.format = B::HIDDEN;
        if (r >= B::ROWS) { lose(b, "what's past row 9999"); continue; }
        if (x.type == B::EMPTY && x.text.empty() && (x.look == B::Look() || many > 4000)) continue;
        if (++many > B::MOST) return "It has too many cells to open here";
        b.put(0, r, c, std::move(x));
        if (!(many & 255) && B::breathe) B::breathe();
    }
    if (h.bad) return DAMAGED;
    if (grid) {
        In k(s, grid, base);
        const int a = k.b(), e = k.b(); k.b(); k.b();
        k.skip(16); k.l();
        for (uint32_t n = k.x(); n-- && !k.bad;) k.skip(8);
        // Widths are on paper there, and here they're in letters.
        auto wide = [](uint32_t w) { return uint16_t(std::clamp<uint32_t>(w * 2 / 21, 20, 600)); };
        const uint16_t each = wide(k.l());
        int rows_, columns_; table.size(rows_, columns_);
        std::map<int, uint16_t> own;
        for (uint32_t n = k.x(); n-- && !k.bad;) { const uint32_t c = k.l(), w = k.l(); if (c < B::COLUMNS) own[int(c)] = wide(w); }
        if (!k.bad) { if (std::abs(each - B::USUAL_WIDTH) > 4) for (int c = 0; c < columns_; c++) table.widths[c] = each; for (auto& [c, w] : own) table.widths[c] = w; }
        table.paper.grid = a & 12; table.paper.heads = false;
        if ((a & 0x80) || (e & 1)) {
            k.w(); for (int j = 0; j < 2; j++) for (uint32_t n = k.x(); n-- && !k.bad;) k.l();
            k.skip(14 + 8); const uint32_t r = k.l(), c = k.l();
            if (!k.bad) { table.stillRows = int(std::min<uint32_t>(r, 4)); table.stillColumns = int(std::min<uint32_t>(c, 3)); }
        }
    }
    return nullptr;
}

std::string area(const std::string& own, uint32_t r, uint32_t c, uint32_t y, uint32_t x) {
    if (r >= B::ROWS || y >= B::ROWS || c >= B::COLUMNS || x >= B::COLUMNS) return "";
    const std::string a = B::quoted(own) + "!$" + B::columnName(int(c)) + "$" + std::to_string(r + 1);
    return r == y && c == x ? a : a + ":$" + B::columnName(int(x)) + "$" + std::to_string(y + 1);
}
void graphs(const std::string& s, size_t base, uint32_t at, B& b) {
    In f(s, at, base); f.b();
    const uint32_t many = f.x(); f.x();
    int rows, columns; b.tables[0].size(rows, columns);
    for (uint32_t i = 0; i < many && !f.bad && i < B::GRAPHS; i++) {
        In g(s, f.l(), base); g.b();
        const uint32_t about = g.l(), regions = g.l(), kind = g.l();
        B::Graph o;
        static const uint8_t KIND[7] = {B::Graph::LINES, B::Graph::UPRIGHT, B::Graph::UPRIGHT, B::Graph::SIDEWAYS, B::Graph::SIDEWAYS, B::Graph::POINTS, B::Graph::PIE};
        o.kind = KIND[std::min<uint32_t>(kind, 6)]; o.heap = kind == 2 || kind == 4 ? B::Graph::PILED : B::Graph::APART;
        std::string along;
        { In a(s, about, base); a.skip(2 + 40); if (std::string w = words(a.take(a.c())); !a.bad) o.title = w; for (int k = 0; k < 2; k++) {
            a.skip(1 + 3 + 5); std::string w = words(a.take(a.c())); a.skip(24 + 8 + 3); const uint32_t r = a.l(), c = a.l(), y = a.l(), x = a.l();
            if (a.bad) break;
            if (a.p < s.size() && !s[a.p]) a.b();
            (k ? o.up : o.along) = w; if (!k && y >= r && x >= c && (y > r || x > c)) along = area(b.tables[0].name, r, c, y, x);
        } }
        for (uint32_t n = 0; n < regions && !g.bad; n++) {
            In r(s, g.l(), base); r.b();
            const bool shown = r.b(); uint32_t v[8]; for (uint32_t& k : v) k = r.l();
            r.b(); const int labels = r.b(); r.skip(3 + 1 + 3 + 1 + 1 + 3 + 1);
            std::string name = words(r.take(r.c()));
            if (r.bad || !shown || o.series.size() >= B::SERIES) continue;
            B::Series e; e.values = area(b.tables[0].name, v[0], v[1], v[2], v[3]); e.name = name; e.labels = along;
            if (labels == 1 && along.empty() && v[6] >= v[4] && v[7] >= v[5]) e.labels = area(b.tables[0].name, v[4], v[5], v[6], v[7]);
            if (!e.values.empty()) o.series.push_back(e);
        }
        g.w(); font(g); g.l(); g.b(); g.skip(3); font(g); g.l(); g.b(); g.skip(3);
        o.key = g.b(); if (g.bad) o.key = true;
        o.r = std::min(rows + 1 + int(i) * 16, B::ROWS - 20); o.c = 0;
        if (!o.series.empty()) b.tables[0].graphs.push_back(std::move(o)); else lose(b, "graphs");
    }
    if (many > B::GRAPHS) lose(b, "graphs");
}

void settle(B& b) {
    auto& t = b.tables[0];
#ifdef PSION_CHECK
    struct Check { uint32_t k; B::Type type; double n; std::string w; }; std::vector<Check> checks;
#endif
    for (auto& [k, c] : t.cells) if (c.text.size() > 1 && c.text[0] == '=' && !(c.type == B::WORDS && c.answer.empty())) {
        c.kept = c.type != B::EMPTY;
#ifdef PSION_CHECK
        checks.push_back({k, c.type, c.n, c.answer});
#endif
        b.prepare(0, c);
        if (c.kept) lose(b, "some of the sums");
    }
    b.workOut();
#ifdef PSION_CHECK
    for (auto& q : checks) { const B::Cell& c = t.cells.find(q.k)->second; if ((c.type != q.type && !(q.type == B::EMPTY && c.answer.empty() && c.type == B::WORDS)) || (c.type == B::WORDS ? c.answer != q.w : !(std::fabs(c.n - q.n) <= 1e-9 * std::max(1.0, std::fabs(q.n))))) if (differ++ < 5) printf("DIFFERS %s %s%s: there %d %.12g '%s', here %d %.12g '%s'\n", B::cellName(B::rowOf(q.k), B::columnOf(q.k)).c_str(), c.kept ? "(kept) " : "", c.text.c_str(), q.type, q.n, q.w.c_str(), c.type, c.n, c.answer.c_str()); }
#endif
}
}

const char* read(const std::string& s, Book& b) {
    b.fresh();
    Sections all;
    if (kindOf(s) != SHEET || !all.read(s, 0, 16)) return DAMAGED;
    if (all[0x100000CD]) return LOCKED;
    if (const char* why = sheet(s, 0, all, b)) { b.fresh(); return why; }
    if (const uint32_t g = all[0x10000121]) graphs(s, 0, g, b);
    if (const uint32_t p = all[0x10000105]) {
        Document d; Reader r{s, d, 0, {}}; r.page(p, 0);
        B::Paper& a = b.tables[0].paper;
        a.left = d.page.left; a.right = d.page.right; a.top = d.page.top; a.bottom = d.page.bottom; a.wide = d.page.w > d.page.h; a.w = std::min(d.page.w, d.page.h); a.h = std::max(d.page.w, d.page.h);
        for (int k = 0; k < 2; k++) {
            std::string o;
            for (auto& q : k ? d.footer : d.header) {
                if (q.text.empty()) continue;
                const uint8_t way = d.shapeOf(q).align;
                o += way == D::CENTRE ? "&C" : way == D::RIGHT ? "&R" : "&L";
                for (size_t i = 0; i < q.text.size(); i++) {
                    if (q.text.compare(i, 3, letter(uint32_t(D::PAGE))) == 0) { o += "&P"; i += 2; } else if (q.text.compare(i, 3, letter(uint32_t(D::PAGES))) == 0) { o += "&N"; i += 2; } else if (q.text.compare(i, 3, letter(uint32_t(D::DATE))) == 0) { o += "&D"; i += 2; }
                    else if (q.text[i] == '&') o += "&&"; else o += q.text[i];
                }
            }
            (k ? a.under : a.over) = o;
        }
    }
    settle(b);
    return nullptr;
}

// A sheet that's in the middle of a document, as a table.
std::shared_ptr<Document::Object> Reader::table(size_t from, const Sections& all) {
    Book b;
    if (sheet(s, from, all, b)) return nullptr;
    settle(b);
    if (const uint32_t g = all[0x10000121]) { In f(s, g, from); f.b(); if (f.x()) lose("graphs"); }
    int rows, columns; b.tables[0].size(rows, columns);
    if (!rows || !columns) return nullptr;
    if (rows > 60 || columns > 12) lose("some of a sheet in it");
    rows = std::min(rows, 60); columns = std::min(columns, 12);
    auto o = std::make_shared<D::Object>();
    const auto& t = b.tables[0];
    int sum = 0;
    for (int c = 0; c < columns; c++) { auto i = t.widths.find(c); const int w = (i == t.widths.end() ? B::USUAL_WIDTH : i->second) * 21 / 2; o->table.widths.push_back(uint16_t(w)); sum += w; }
    if (const int room = std::max(1440, d.page.w - d.page.left - d.page.right); sum > room) for (auto& w : o->table.widths) w = uint16_t(int64_t(w) * room / sum);
    for (int r = 0; r < rows; r++) {
        o->table.rows.emplace_back();
        for (int c = 0; c < columns; c++) {
            D::Cell k; k.paras.emplace_back();
            D::Para& p = k.paras[0];
            if (const B::Cell* x = t.at(r, c)) {
                p.text = b.show(*x); total += p.text.size();
                const uint8_t has = d.styles[D::BODY].all.on, on = uint8_t((x->look.bold ? D::BOLD : 0) | (x->look.slope ? D::SLOPE : 0) | (x->look.under ? D::UNDER : 0));
                p.marks.assign(p.text.size(), char16_t((on ^ has) & D::MARKS));
                const bool number = x->type == B::NUMBER;
                if (x->look.align == B::RIGHT || (x->look.align == B::USUAL && number)) p.own.align = D::RIGHT; else if (x->look.align == B::CENTRE) p.own.align = D::CENTRE;
                if (x->look.shade) k.shade = B::colours[x->look.shade];
            }
            p.own.after = 0;
            o->table.rows.back().push_back(std::move(k));
        }
    }
    return o;
}
}
