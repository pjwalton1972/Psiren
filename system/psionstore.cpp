// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "psionstore.h"
#include "ebook.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace psion {
namespace {
constexpr const char* DAMAGED = "It's damaged, or it's a kind that can't be read here";

// Anything past the end is nought, and says so.
struct In {
    const std::string& s; size_t p; bool bad = false;
    explicit In(const std::string& f, size_t at = 0) : s(f), p(at) {}
    uint8_t b() { if (p >= s.size()) { bad = true; return 0; } return uint8_t(s[p++]); }
    uint32_t w() { const uint32_t v = b(); return v | uint32_t(b()) << 8; }
    uint32_t l() { const uint32_t v = w(); return v | w() << 16; }
    int64_t q() { const uint64_t v = l(); return int64_t(v | uint64_t(l()) << 32); }
    uint32_t count() { uint32_t v = b(); if (!(v & 1)) return v >> 1; v |= uint32_t(b()) << 8; if (!(v & 2)) return v >> 2; v |= w() << 16; return v >> 3; }
    std::string take(size_t n) { if (n > s.size() - std::min(p, s.size())) { bad = true; return ""; } std::string o = s.substr(p, n); p += n; return o; }
    // Its length says how many bytes there are to a letter, too.
    std::string words() { uint32_t v = b(); if ((v & 3) == 2) v >>= 2; else { v |= uint32_t(b()) << 8; if ((v & 7) == 5) v >>= 3; else if ((v & 3) == 1) v >>= 2; else { bad = true; return ""; } } return take(v); }
};

// In the Psion's letters, with what it has for new lines.
std::string plain(const std::string& s, bool one) {
    std::string o;
    for (char c : s) if (c == 6 || c == 7 || c == 8 || c == '\n') o += one ? ' ' : '\n'; else if (c == 9 || c == 16) o += ' '; else if (c == 11) o += '-'; else if (uint8_t(c) >= 32) o += c;
    while (!o.empty() && (o.back() == ' ' || o.back() == '\n')) o.pop_back();
    return ebook::utf8(std::move(o));
}
// From millionths of a second. The 1st of January 1999 is as good a place as any to count from.
int dayFrom(int64_t t) { const int64_t DAY = 86400000000LL, n = t - 0x00E01E05BE538000LL; return calendar::dayOf(1999, 0, 1) + int(n >= 0 ? n / DAY : -((-n + DAY - 1) / DAY)); }
std::string sayDay(int day, bool dashes) { const calendar::Date d = calendar::dateOf(day); char b[48]; if (dashes) snprintf(b, sizeof b, "%04d-%02d-%02d", d.year, d.month + 1, d.day); else snprintf(b, sizeof b, "%02d/%02d/%04d", d.day, d.month + 1, d.year); return b; }
}

// ------------------------------------------------------------ the store

// There are two bytes at every 16 KB that aren't counted.
static uint32_t really(uint32_t at) { return 0x1E + at + 2 * (at / 0x4000); }

bool Store::from(uint32_t place, std::string& o, size_t most) const {
    o.clear();
    for (uint32_t p = really(place);;) {
        uint8_t h[2];
        if (!in.read(p, 2, reinterpret_cast<char*>(h))) return false;
        uint32_t n = (h[0] | uint32_t(h[1]) << 8) & 0x3FFF;
        const bool more = !n;                        // it goes on in the next 16 KB
        const uint32_t next = 0x1E + 0x4002 * ((p - 0x1E) / 0x4002 + 1);
        if (more) n = next - p - 2;
        if (o.size() + n > most) return false;
        const size_t was = o.size();
        o.resize(was + n);
        if (!in.read(p + 2, n, o.data() + was)) return false;
        if (!more) return true;
        p = next;
    }
}
bool Store::tryAt(uint32_t ref) {
    std::string s;
    places.clear();
    if (ref < 12 || !from(ref - 12, s, 400000)) return false;
    In r(s);
    root = r.l(); r.l();
    const uint32_t n = r.l();
    if (r.bad || !root || n > 80000 || root > n || s.size() < 12 + n * 5) return false;
    for (uint32_t i = 0; i < n; i++) { r.b(); places.push_back(r.l()); }
    return !dictionary().empty() || get(root, s);
}
bool Store::open() {
    char h[32];
    if (!in.read(0, 32, h)) return false;
    const std::string s(h, 32);
    In r(s, 16);
    const uint32_t before = r.l() >> 1; r.l();
    return tryAt(r.l()) || tryAt(before);
}
bool Store::get(uint32_t handle, std::string& o, size_t most) const {
    handle &= 0xFFFFFF;
    o.clear();
    return handle && handle <= places.size() && from(places[handle - 1], o, most);
}
std::map<uint32_t, uint32_t> Store::dictionary() const {
    std::map<uint32_t, uint32_t> m; std::string s;
    if (!get(root, s)) return m;
    In r(s);
    const uint32_t n = r.count();
    if (n > 200 || s.size() < n * 8) return m;
    for (uint32_t i = 0; i < n; i++) { const uint32_t what = r.l(); m[what] = r.l(); }
    return m;
}

// ------------------------------------------------------------ tables

namespace {
enum Type : uint8_t { BIT, INT8, UINT8, INT16, UINT16, INT32, UINT32, INT64, REAL32, REAL64, DATETIME, TEXT8, TEXT16, BINARY, LONG8, LONG16, LONGBINARY };
struct Column { std::string name; uint8_t type, how; };
struct Table { std::string name; std::vector<Column> columns; uint32_t rows; };
struct Value { bool there = false; std::string s; int64_t n = 0; double d = 0; };

bool tables(const Store& f, uint32_t handle, std::vector<Table>& out) {
    std::string s;
    if (!f.get(handle, s)) return false;
    In r(s);
    if (r.l() != 0x10000069) return false;
    r.b(); r.l();
    const uint32_t n = r.count();
    if (n > 100) return false;
    for (uint32_t i = 0; i < n && !r.bad; i++) {
        Table t;
        t.name = r.words();
        const uint32_t k = r.count();
        if (k > 400) return false;
        for (uint32_t c = 0; c < k && !r.bad; c++) { Column x; x.name = r.words(); x.type = r.b(); x.how = r.b(); if (x.type > LONGBINARY) return false; if (x.type == TEXT8 || x.type == TEXT16 || x.type == BINARY) r.b(); t.columns.push_back(std::move(x)); }
        r.b(); t.rows = r.l();
        const uint32_t indexes = r.count();
        if (indexes > 50) return false;
        for (uint32_t x = 0; x < indexes && !r.bad; x++) {
            r.words(); r.b(); r.b();
            const uint32_t keys = r.count();
            if (keys > 50) return false;
            for (uint32_t c = 0; c < keys && !r.bad; c++) { r.words(); r.b(); r.b(); }
            r.l();
        }
        if (r.bad) return false;
        out.push_back(std::move(t));
    }
    return !r.bad;
}

// Every row, one at a time.
template <class F> bool rows(const Store& f, const Table& t, F each) {
    std::string s, c;
    if (!f.get(t.rows, s)) return false;
    In head(s);
    uint32_t next = head.l();
    for (int most = 20000; next && most--;) {
        if (!f.get(next, c, 1000000)) return true;                          // what there is of it
        In r(c);
        next = r.l();
        const uint32_t there = r.w();
        std::vector<uint32_t> sizes;
        for (int i = 0; i < 16; i++) if (there >> i & 1) sizes.push_back(r.count());
        size_t at = r.p;
        for (uint32_t size : sizes) {
            if (r.bad || size > c.size() - std::min(at, c.size())) return true;
            const std::string row = c.substr(at, size);
            at += size;
            In x(row);
            // A bit for what might not be there, which come in eights just before they're wanted.
            uint32_t bits = 0; int left = 0;
            auto bit = [&] { if (!left) { bits = x.b(); left = 8; } const bool b = bits & 1; bits >>= 1; left--; return b; };
            std::vector<Value> v(t.columns.size());
            for (size_t i = 0; i < v.size() && !x.bad; i++) {
                const Column& k = t.columns[i]; Value& a = v[i];
                a.there = k.how & 1 || bit();
                if (!a.there) continue;
                switch (k.type) {
                    case BIT: a.n = bit(); break;
                    case INT8: a.n = int8_t(x.b()); break;
                    case UINT8: a.n = x.b(); break;
                    case INT16: a.n = int16_t(x.w()); break;
                    case UINT16: a.n = x.w(); break;
                    case INT32: a.n = int32_t(x.l()); break;
                    case UINT32: a.n = x.l(); break;
                    case INT64: case DATETIME: a.n = x.q(); break;
                    case REAL32: { const uint32_t n = x.l(); float g; memcpy(&g, &n, 4); a.d = double(g); break; }
                    case REAL64: { const int64_t n = x.q(); memcpy(&a.d, &n, 8); break; }
                    case TEXT8: case BINARY: a.s = x.take(x.b()); break;
                    case TEXT16: a.s = x.take(x.b() * 2u); break;
                    default:                         // kept here, or on its own if it's long
                        if (bit()) a.s = x.take(x.b() * (k.type == LONG16 ? 2u : 1u)); else { const uint32_t h = x.l(); x.l(); f.get(h, a.s); }
                }
            }
            if (!x.bad) each(v);
        }
    }
    return true;
}
std::string number(double d) { char b[40]; snprintf(b, sizeof b, "%.12g", d); return b; }
}

const char* read(const pdf::Input& f, cardfile::Index& c) {
    c = {};
    Store s(f);
    std::vector<Table> all;
    if (!s.open()) return DAMAGED;
    // The tables are the store's second stream, and what the columns are called is on its own.
    auto d = s.dictionary();
    if (!tables(s, 2, all) || all.empty()) { all.clear(); if (!tables(s, s.root, all) || all.empty()) return DAMAGED; }
    const Table& t = all[0];
    std::map<uint32_t, std::string> names;
    std::string l;
    if (d.count(0x1000012E) && s.get(d[0x1000012E], l)) {
        std::string mark = std::string(1, char(t.name.size() << 2 | 2)) + t.name;
        if (const size_t at = l.find(mark); at != l.npos) {
            In r(l, at + mark.size());
            r.l();
            for (uint32_t n = r.count(); n-- && !r.bad;) { std::string name = r.words(); r.b(); const uint32_t id = r.l(); r.take(20); if (!r.bad) names[id] = name; }
        }
    }
    std::vector<size_t> wanted;
    for (size_t i = 0; i < t.columns.size(); i++) {
        const Column& k = t.columns[i];
        if (k.type == LONGBINARY || k.type == BINARY) continue;             // how the words look, and pictures
        std::string name = k.name;
        if (k.name.compare(0, 4, "ColA") == 0) if (const auto n = names.find(uint32_t(atoi(k.name.c_str() + 4))); n != names.end()) name = n->second;
        name = plain(name, true);
        while (!name.empty() && (name.back() == ':' || name.back() == ' ')) name.pop_back();
        wanted.push_back(i);
        c.columns.push_back({name.empty() ? k.name : name, uint8_t(k.type == BIT ? cardfile::TICK : k.type == DATETIME ? cardfile::DATE : k.type >= INT8 && k.type <= REAL64 ? cardfile::NUMBER : k.type == LONG8 || k.type == LONG16 ? cardfile::LONG : cardfile::WORDS)});
    }
    if (wanted.empty()) return DAMAGED;
    size_t size = 0;
    rows(s, t, [&](const std::vector<Value>& v) {
        std::vector<std::string> card;
        for (size_t i : wanted) {
            const Value& a = v[i]; const uint8_t type = t.columns[i].type;
            card.push_back(!a.there ? "" : type == BIT ? (a.n ? "yes" : "no") : type == DATETIME ? sayDay(dayFrom(a.n), false) : type == REAL32 || type == REAL64 ? number(a.d) : type <= INT64 ? std::to_string(a.n) : plain(a.s, type != LONG8));
            size += card.back().size() + 24;
        }
        if (size < 900000) c.cards.push_back(std::move(card));
    });
    return size < 900000 ? nullptr : "It's too big to open here";
}

// ------------------------------------------------------------ Contacts

namespace {
struct Label { uint32_t what = 0; uint32_t hint = 0; bool home = false, work = false, mobile = false, fax = false, pager = false; };
// What each of a contact's parts is: from the one that the rest are made from.
bool blob(const std::string& s, std::vector<std::pair<uint32_t, uint32_t>>& parts, std::string& words) {
    In r(s);
    const uint32_t n = r.l();
    if (n < 4 || n > s.size()) return false;           // (that counts itself)
    words = r.take(n - 4);
    const uint32_t k = r.l();
    if (r.bad || k > 1000) return false;
    for (uint32_t i = 0; i < k; i++) { const uint32_t a = r.l(); parts.push_back({a, r.l()}); }
    return !r.bad;
}
Label labelAt(const std::string& words, uint32_t at, uint32_t how) {
    Label l; In r(words, at);
    l.hint = r.l() & 0xFFFF;
    for (uint32_t n = (how >> 18 & 15) + 1; n-- && !r.bad;) {
        const uint32_t u = r.l();
        switch (u) {
            case 0x100039DB: l.home = true; break; case 0x100039DA: l.work = true; break; case 0x10003E71: l.mobile = true; break;
            case 0x100039DE: l.fax = true; break; case 0x10003E72: l.pager = true; break;
            default: l.what = u;
        }
    }
    return l;
}
std::string escaped(const std::string& s) { std::string o; for (char c : s) { if (c == '\n') { o += "\\n"; continue; } if (c == ',' || c == ';' || c == '\\') o += '\\'; o += c; } return o; }
}

const char* read(const pdf::Input& f, vcard::Book& b) {
    b.cards.clear();
    Store s(f);
    std::vector<Table> all;
    if (!s.open() || !tables(s, s.root, all)) return DAMAGED;
    const Table* t = nullptr;
    for (auto& x : all) if (x.name == "CONTACTS") t = &x;
    if (!t) return DAMAGED;
    auto column = [&](const char* n) { for (size_t i = 0; i < t->columns.size(); i++) if (t->columns[i].name == n) return int(i); return -1; };
    const int type = column("CM_Type"), text = column("CM_TextBlob"), id = column("CM_Identifier");
    if (type < 0 || text < 0 || id < 0) return DAMAGED;
    std::vector<Label> labels;
    std::string out;
    rows(s, *t, [&](const std::vector<Value>& v) {
        const uint32_t kind = uint32_t(v[size_t(type)].n);
        std::vector<std::pair<uint32_t, uint32_t>> parts; std::string words;
        if (!blob(v[size_t(text)].s, parts, words)) return;
        if (kind == 0x1000130B) { if (labels.empty()) for (auto& [how, at] : parts) labels.push_back(labelAt(words, at, how)); return; }
        if ((kind != 0x10001309 && kind != 0x1000130C) || out.size() > 700000) return;
        std::string name[5], company, job, shown, rest, where[2][7];
        for (auto& [how, at] : parts) {
            Label l;
            if (how & 0x200) { const size_t n = how >> 22; if (n < labels.size()) l = labels[n]; } else l = labelAt(words, at, how);
            if (how >> 12 & 15) {                    // a date
                if (l.what != 0x1000401F || at < 4 || at + 4 > words.size()) continue;
                In r(words, at - 4);
                rest += "BDAY:" + sayDay(dayFrom(r.q()), true) + "\r\n";
                continue;
            }
            if (at < 4) continue;
            In r(words, at - 4);
            const uint32_t size = r.l();
            if (!size || size > words.size()) continue;
            const std::string x = plain(r.words(), false);
            if (r.bad || x.empty()) continue;
            const char* side = l.work ? "WORK" : "HOME";
            std::string (&place)[7] = where[l.work];
            switch (l.what) {
                case 0x1000402E: { const int n = l.hint & 0x10 ? 0 : l.hint & 0x20 ? 1 : l.hint & 0x80 ? 2 : l.hint & 0x200 ? 3 : 4; name[n] = x; break; }
                case 0x1000402A: rest += "TEL;TYPE=" + std::string(l.pager ? "PAGER" : l.mobile ? "CELL" : l.fax ? std::string(side) + ",FAX" : side) + ":" + escaped(x) + "\r\n"; break;
                case 0x10004020: rest += std::string("EMAIL;TYPE=INTERNET,") + side + ":" + escaped(x) + "\r\n"; break;
                case 0x1000402D: rest += "URL:" + x + "\r\n"; break;
                case 0x10004026: company = x; break;
                case 0x1000402C: job = x; break;
                case 0x10004025: rest += "NOTE:" + escaped(x) + "\r\n"; break;
                case 0x1000402F: shown = x; break;
                case 0x10004DEA: place[0] = x; break; case 0x10004DEB: place[1] = x; break; case 0x1000401D: place[2] = x; break;
                case 0x10004DEC: place[3] = x; break; case 0x10004DED: place[4] = x; break; case 0x10004DEE: place[5] = x; break; case 0x10004DEF: place[6] = x; break;
                default: rest += "NOTE:" + escaped(x) + "\r\n";
            }
        }
        std::string full;
        for (int i : {3, 1, 2, 0, 4}) if (!name[i].empty()) full += (full.empty() ? "" : " ") + name[i];
        if (full.empty()) full = !shown.empty() ? shown : company;
        if (full.empty() && rest.empty()) return;
        out += "BEGIN:VCARD\r\nVERSION:3.0\r\nN:" + escaped(name[0]) + ";" + escaped(name[1]) + ";" + escaped(name[2]) + ";" + escaped(name[3]) + ";" + escaped(name[4]) + "\r\nFN:" + escaped(full) + "\r\n";
        if (!company.empty()) out += "ORG:" + escaped(company) + "\r\n";
        if (!job.empty()) out += "TITLE:" + escaped(job) + "\r\n";
        for (int w = 0; w < 2; w++) if (std::any_of(where[w], where[w] + 7, [](const std::string& x) { return !x.empty(); })) { out += w ? "ADR;TYPE=WORK:" : "ADR;TYPE=HOME:"; for (int i = 0; i < 7; i++) out += (i ? ";" : "") + escaped(where[w][i]); out += "\r\n"; }
        out += rest + "END:VCARD\r\n";
    });
    return b.parse(out) ? nullptr : DAMAGED;
}

// ------------------------------------------------------------ Agenda

namespace {
using calendar::Entry;
constexpr uint32_t EVER = 0xAC00;                    // a day that's never
int dayOn(uint32_t n) { static const int from = calendar::dayOf(1980, 0, 1); return from + int(n); }

struct Item {
    int kind = 0; uint32_t flags = 0, id = 0; std::string text;
    int repeat = 0; uint32_t start = 0, end = 0, every = 1; bool ever = false; uint8_t on[5] = {}; std::vector<uint32_t> except;
    int alarm = Entry::NONE;
    uint32_t d0 = 0, t0 = 0, d1 = 0, t1 = 0, base = 0;
    uint32_t list = 0, due = 0xFFFF; int priority = 1;
};
// What's after its words. False if it can't be that.
bool after(In& r, Item& e) {
    switch (e.kind) {
        case 0: e.d0 = r.w(); e.t0 = r.w(); e.d1 = r.w(); e.t1 = r.w(); return !r.bad && e.d1 >= e.d0 && e.t0 <= 1440 && e.t1 <= 1440;
        case 1: e.list = r.l(); e.due = r.w(); if (e.due != 0xFFFF) r.w(); r.b(); r.w(); e.priority = r.b(); r.b(); return !r.bad && e.list < 0x1000000 && e.priority < 10;
        case 2: e.d0 = r.w(); e.d1 = r.w(); r.w(); return !r.bad && e.d1 >= e.d0;
        case 3: e.d0 = r.w(); e.d1 = r.w(); r.w(); e.base = r.w(); r.w(); return !r.bad && e.d1 >= e.d0 && e.base < 3000;
    }
    return false;
}
// Whether another one starts here; or after the last, whatever's there instead.
bool next(const std::string& s, size_t at, uint32_t chunk, uint32_t n, bool last) {
    In r(s, at);
    if (last) return r.b() == 0xF1 && !r.bad;
    if (r.b() > 3) return false;
    const uint32_t h = r.l();
    return !r.bad && (h & 0xFFFFFF) == chunk && h >> 28 == (n & 15);
}
bool wordsIn(const std::string& s) { return !s.empty() && s.back() == 6 && std::none_of(s.begin(), s.end(), [](char c) { return uint8_t(c) < 32 && c != 6 && c != 7 && c != 8 && c != 9 && c != 10 && c != 11 && c != 12 && c != 14 && c != 16; }); }

bool one(const Store& f, const std::string& s, In& r, uint32_t chunk, uint32_t n, bool last, Item& e) {
    if (!next(s, r.p, chunk, n, false)) return false;
    e.kind = r.b(); r.l();
    e.flags = r.w(); e.id = r.l(); r.w(); r.b(); r.l();
    const size_t from = r.p;
    // As it's thought to be made, and if that doesn't come out right, by looking for its words.
    bool good = true;
    if (e.flags & 2) {
        e.repeat = r.b(); e.start = r.w(); e.end = r.w(); e.every = r.w(); r.b(); e.ever = r.b();
        if (e.repeat == 2) { e.on[0] = r.b(); r.b(); }
        else if (e.repeat == 3 || e.repeat == 4) for (int i = 0; i < (e.repeat == 3 ? 4 : 5); i++) e.on[i] = r.b();
        else if (e.repeat == 6) { e.on[0] = r.b(); e.on[1] = r.b(); }
        else if (e.repeat < 1 || e.repeat > 6) good = false;
        if (good && r.b()) { const uint32_t k = r.count(); if (k > 2000) good = false; else for (uint32_t i = 0; i < k; i++) e.except.push_back(r.w()); }
        if (!good) e.repeat = 0;
    }
    if (e.flags & 0x80) r.w();                       // its own symbol
    if (good && e.flags & 0x10) { r.words(); const int a = int(r.w()), b = int(r.w()); if (!r.bad && b < 3) e.alarm = a - 1440 + b; }
    good &= !r.bad;
    if (good && !(e.flags & 8)) {
        r.b();
        const uint32_t h = r.l(); std::string t;
        In x(s, r.p);
        if (f.get(h, t) && after(x, e) && next(s, x.p, chunk, n + 1, last)) {
            const size_t k = t.find(std::string("\x64\0\0\x10", 4));
            if (k != t.npos) { In w(t, k + 4); e.text = w.take(w.count()); if (w.bad) e.text.clear(); }
            r.p = x.p; r.bad = false;
            return true;
        }
    }
    if (good) { In x(s, r.p + 3); e.text = x.take(x.count()); if (!x.bad && wordsIn(e.text) && after(x, e) && next(s, x.p, chunk, n + 1, last)) { r.p = x.p; return true; } }
    for (size_t at = good ? r.p : from; at + 8 < s.size(); at++) {
        In x(s, at);
        const uint32_t k = x.count();
        if (!k || k > s.size() - std::min(x.p, s.size()) || s[x.p + k - 1] != 6) continue;
        e.text = x.take(k);
        if (wordsIn(e.text) && after(x, e) && next(s, x.p, chunk, n + 1, last)) { r.p = x.p; r.bad = false; return true; }
    }
    return false;
}

std::string when(int day, int minutes) { const calendar::Date d = calendar::dateOf(day); char b[64]; if (minutes < 0) snprintf(b, sizeof b, "%04d%02d%02d", d.year, d.month + 1, d.day); else snprintf(b, sizeof b, "%04d%02d%02dT%02d%02d00", d.year, d.month + 1, d.day, minutes / 60, minutes % 60); return b; }

// As other calendars would have it, which is what the diary knows how to read.
void put(std::string& out, const Item& i) {
    static const char* const DAY[7] = {"MO", "TU", "WE", "TH", "FR", "SA", "SU"};
    std::string t = plain(i.text, true);
    if (t.empty()) t = "(No words)";
    if (i.kind == 3 && i.base > 1000 && int(i.base) != calendar::dateOf(dayOn(i.d0)).year) t += " (" + std::to_string(i.base) + ")";
    if (i.flags & 0x400) t += " (tentative)";
    if (i.flags & 1) t += " (crossed out)";
    const bool timed = i.kind == 0 && (i.flags >> 8 & 3) != 3;
    const int from = timed ? std::min(int(i.t0), 1439) : -1, begin = dayOn(i.d0), days = int(std::min<uint32_t>(i.d1 - i.d0, 999));
    int more = 0;
    auto add = [&](int day, const std::string& rule) {
        out += "BEGIN:VEVENT\r\nUID:psion-" + std::to_string(i.id) + (more++ ? "-" + std::to_string(more) : "") + "-" + std::to_string(i.d0) + "@agenda\r\n";
        out += (timed ? "DTSTART:" : "DTSTART;VALUE=DATE:") + when(day, from) + "\r\n";
        if (!timed) out += "DTEND;VALUE=DATE:" + when(day + days + 1, -1) + "\r\n";
        else if (days || i.t1 > i.t0) out += "DTEND:" + (i.t1 >= 1440 ? when(day + days + 1, 0) : when(day + days, int(i.t1))) + "\r\n";
        if (!rule.empty()) {
            out += "RRULE:" + rule + (!i.ever && i.end < EVER ? ";UNTIL=" + when(dayOn(i.end), timed ? 1439 : -1) : "") + "\r\n";
            for (uint32_t x : i.except) out += (timed ? "EXDATE:" : "EXDATE;VALUE=DATE:") + when(dayOn(x), from) + "\r\n";
        }
        out += "SUMMARY:" + escaped(t) + "\r\n";
        if (i.alarm != Entry::NONE) { const int m = i.alarm < 0 ? -i.alarm : i.alarm; out += std::string("BEGIN:VALARM\r\nTRIGGER:") + (i.alarm > 0 ? "-" : "") + "PT" + std::to_string(m) + "M\r\nACTION:DISPLAY\r\nDESCRIPTION:Reminder\r\nEND:VALARM\r\n"; }
        out += "END:VEVENT\r\n";
    };
    if (!i.repeat) { add(begin, ""); return; }
    auto rule = [&](const char* often, uint32_t every) { return std::string("FREQ=") + often + (every > 1 ? ";INTERVAL=" + std::to_string(every) : ""); };
    const uint32_t every = std::max(1u, unsigned(i.every));
    // One that's on several days of the month is several, and each starts on the first of its own.
    auto first = [&](const std::string& r, auto is) { for (int k = 0; k < 400; k++) if (is(begin + k)) { add(begin + k, r); return; } };
    switch (i.repeat) {
        case 1: add(begin, rule("DAILY", every)); return;
        case 2: { std::string on; for (int k = 0; k < 7; k++) if (i.on[0] >> k & 1) on += (on.empty() ? ";BYDAY=" : ",") + std::string(DAY[k]); add(begin, rule("WEEKLY", every) + on); return; }
        case 3: {
            const uint32_t on = i.on[0] | uint32_t(i.on[1]) << 8 | uint32_t(i.on[2]) << 16 | uint32_t(i.on[3]) << 24;
            for (int k = 0; k < 31; k++) if (on >> k & 1) first(rule("MONTHLY", every), [&](int day) { return calendar::dateOf(day).day == k + 1; });
            if (!more) add(begin, rule("MONTHLY", every));
            return;
        }
        case 4:
            for (int w = 0; w < 5; w++) for (int k = 0; k < 7; k++) if (i.on[w] >> k & 1)
                first(rule("MONTHLY", every) + ";BYDAY=" + (w < 4 ? std::to_string(w + 1) : "-1") + DAY[k], [&](int day) { const calendar::Date d = calendar::dateOf(day); return calendar::weekday(day) == k && (w < 4 ? (d.day - 1) / 7 == w : d.day + 7 > calendar::daysIn(d.year, d.month)); });
            if (!more) add(begin, rule("MONTHLY", every));
            return;
        case 5: add(begin, rule("YEARLY", every)); return;
        case 6: add(begin, rule("MONTHLY", every * 12) + ";BYDAY=" + (i.on[0] < 4 ? std::to_string(i.on[0] + 1) : "-1") + DAY[i.on[1] % 7]); return;
    }
}
}

const char* read(const pdf::Input& f, calendar::Diary& d, std::vector<ToDo>& todo, int& lost) {
    d = {}; todo.clear(); lost = 0;
    Store s(f);
    if (!s.open()) return DAMAGED;
    auto all = s.dictionary();
    std::string h, l, out = "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n";
    if (!all.count(0x100000F1) || !s.get(all[0x100000F1], h) || h.size() < 36) return DAMAGED;
    In r(h, 4);
    uint32_t in_[8]; for (uint32_t& x : in_) x = r.l();
    std::map<uint32_t, std::string> lists;
    if (s.get(in_[0], l)) { In x(l); for (uint32_t n = x.count(); n-- && !x.bad;) { const uint32_t k = x.l(); std::string t; if (!s.get(k, t)) continue; In y(t); for (uint32_t m = y.count(); m-- && !y.bad;) y.l(); y.l(); y.l(); const std::string name = y.words(); if (!y.bad) lists[k] = plain(name, true); } }
    if (!s.get(in_[2], l)) return DAMAGED;
    In x(l);
    for (uint32_t n = x.count(); n-- && !x.bad;) {
        const uint32_t chunk = x.l(); std::string c;
        if (x.bad) break;
        if (!s.get(chunk, c)) { lost++; continue; }
        In e(c, 1);
        const uint32_t many = e.b();
        for (uint32_t i = 0; i < many; i++) {
            Item t;
            if (one(s, c, e, chunk & 0xFFFFFF, i, i + 1 == many, t)) {
                if (t.kind != 1) { if (out.size() < 900000) put(out, t); else lost++; }
                else todo.push_back({plain(t.text, true), lists[t.list], t.priority, t.due < EVER ? dayOn(t.due) : -1000000, bool(t.flags & 1)});
                continue;
            }
            // On to the next that can be found.
            lost++;
            bool found = false;
            for (size_t p = e.p + 1; i + 1 < many && p < c.size(); p++) if (next(c, p, chunk & 0xFFFFFF, i + 1, false)) { e.p = p; e.bad = false; found = true; break; }
            if (!found) { lost += int(many - i - 1); break; }
        }
    }
    out += "END:VCALENDAR\r\n";
    return d.parse(out) ? nullptr : DAMAGED;
}
}
