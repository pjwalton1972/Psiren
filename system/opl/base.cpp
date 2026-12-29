// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "base.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace opl {
namespace {
using std::string;
constexpr char MAGIC[] = "PSIDB001";
string low(string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
struct In {
    const string& d; size_t p; bool bad = false;
    In(const string& d, size_t p = 0) : d(d), p(p) {}
    uint32_t n(int z) { uint32_t v = 0; if (p + size_t(z) > d.size()) { bad = true; p = d.size(); return 0; } for (int i = 0; i < z; i++) v |= uint32_t(uint8_t(d[p++])) << i * 8; return v; }
    string s(size_t z) { if (p + z > d.size()) { bad = true; p = d.size(); return ""; } p += z; return d.substr(p - z, z); }
    uint32_t card() { const uint32_t v = n(1); if (!(v & 1)) return v >> 1; if (!(v & 2)) return (v | n(1) << 8) >> 2; if (!(v & 4)) return (v | n(3) << 8) >> 3; bad = true; return 0; }
    uint32_t length() { const uint32_t v = n(1); if ((v & 3) == 2) return v >> 2; if ((v & 7) != 6) { bad = true; return 0; } return (v | n(1) << 8) >> 3; }
};
void put(string& o, uint32_t v, int z) { for (int i = 0; i < z; i++) o += char(v >> i * 8); }
void cell(string& o, int type, const Cell& c) {
    if (type == 3) { const string s = c.s.substr(0, 255); o += char(s.size()); o += s; }
    else if (type == 2) { char b[8]; memcpy(b, &c.n, 8); o.append(b, 8); }
    else put(o, uint32_t(int32_t(c.n)), type ? 4 : 2);
}
bool cell(In& i, int type, Cell& c) {
    if (type == 3) c.s = i.s(i.n(1)); else if (type == 2) { const string s = i.s(8); if (i.bad) return false; memcpy(&c.n, s.data(), 8); } else c.n = type ? int32_t(i.n(4)) : int16_t(i.n(2));
    return !i.bad;
}
std::vector<Cell> cells(const Table& t, const string& r) { std::vector<Cell> v(t.fields.size()); In i(r); for (size_t k = 0; k < v.size(); k++) if (!cell(i, t.fields[k].type, v[k])) break; return v; }

// WHERE: worked out for one record.
struct Where {
    const Table& t; const std::vector<Cell>& r; const string& q; size_t p = 0; bool bad = false;
    void space() { while (p < q.size() && uint8_t(q[p]) <= 32) p++; }
    bool word(const char* w) { space(); const size_t z = strlen(w); if (low(q.substr(p, z)) != w || (p + z < q.size() && (isalnum(uint8_t(q[p + z])) || q[p + z] == '_'))) return false; p += z; return true; }
    struct V { bool words = false; double n = 0; string s; };
    V one() {
        space(); V v;
        if (p >= q.size()) { bad = true; return v; }
        if (q[p] == '\'') { v.words = true; for (p++; p < q.size(); p++) { if (q[p] == '\'') { if (p + 1 < q.size() && q[p + 1] == '\'') p++; else break; } v.s += q[p]; } p++; return v; }
        if (isdigit(uint8_t(q[p])) || q[p] == '-' || q[p] == '.') { char* e; v.n = strtod(q.c_str() + p, &e); p = size_t(e - q.c_str()); return v; }
        size_t e = p; while (e < q.size() && (isalnum(uint8_t(q[e])) || strchr("_$%&.", q[e]))) e++;
        const string n = low(q.substr(p, e - p)); if (e == p) { bad = true; return v; }
        p = e;
        for (size_t k = 0; k < t.fields.size(); k++) if (low(t.fields[k].name) == n) { v.words = t.fields[k].type == 3; v.n = r[k].n; v.s = r[k].s; return v; }
        bad = true; return v;
    }
    bool test() {
        space(); if (word("not")) return !test();
        if (p < q.size() && q[p] == '(') { p++; const bool v = either(); space(); if (p < q.size() && q[p] == ')') p++; else bad = true; return v; }
        const V a = one(); const bool no = word("not");
        if (word("like")) return like(a.s, one().s) != no;
        if (word("is")) { const bool n = word("not"); if (!word("null")) bad = true; return (a.words ? a.s.empty() : a.n == 0) != n; }
        space(); string o; while (p < q.size() && strchr("<>=", q[p])) o += q[p++];
        const V b = one(); const int c = a.words ? low(a.s).compare(low(b.s)) : a.n < b.n ? -1 : a.n > b.n;
        if (o == "=") return !c;
        if (o == "<>") return c;
        if (o == "<") return c < 0;
        if (o == ">") return c > 0;
        if (o == "<=") return c <= 0;
        if (o == ">=") return c >= 0;
        bad = true; return false;
    }
    bool both() { bool v = test(); while (!bad && word("and")) { const bool w = test(); v = v && w; } return v; }
    bool either() { bool v = both(); while (!bad && word("or")) { const bool w = both(); v = v || w; } return v; }
};
std::vector<string> commas(const string& s) { std::vector<string> l(1); int in = 0; for (char c : s) { if (c == '(') in++; if (c == ')') in--; if (c == ',' && !in) l.emplace_back(); else l.back() += c; } for (string& x : l) { x.erase(0, std::min(x.find_first_not_of(' '), x.size())); while (!x.empty() && x.back() == ' ') x.pop_back(); } return l; }
}

bool like(const string& s0, const string& p0, bool exact) {
    const string s = exact ? s0 : low(s0), p = exact ? p0 : low(p0);
    size_t i = 0, j = 0, star = string::npos, at = 0;
    while (i < s.size()) { if (j < p.size() && p[j] == '*') { star = j++; at = i; } else if (j < p.size() && (p[j] == '?' || p[j] == s[i])) { i++; j++; } else if (star != string::npos) { j = star + 1; i = ++at; } else return false; }
    while (j < p.size() && p[j] == '*') j++;
    return j == p.size();
}
Table* File::find(const string& n) { for (Table& t : tables) if (low(t.name) == low(n)) return &t; return nullptr; }
string File::whole() const {
    string o(MAGIC, 8); put(o, uint32_t(tables.size()), 2);
    for (const Table& t : tables) {
        o += char(t.name.size()); o += t.name; put(o, uint32_t(t.fields.size()), 2);
        for (const Field& f : t.fields) { o += char(f.name.size()); o += f.name; o += char(f.type); }
        put(o, uint32_t(t.records.size()), 4); for (const string& r : t.records) { put(o, uint32_t(r.size()), 4); o += r; }
    }
    return o;
}
bool File::read(const string& d) {
    tables.clear(); foreign = false;
    if (!d.compare(0, 8, MAGIC)) {
        In i(d, 8);
        for (uint32_t n = i.n(2); n-- && !i.bad;) {
            Table t; t.name = i.s(i.n(1));
            for (uint32_t k = i.n(2); k-- && !i.bad;) { Field f; f.name = i.s(i.n(1)); f.type = int(i.n(1)) & 3; t.fields.push_back(f); }
            for (uint32_t k = i.n(4); k-- && !i.bad;) t.records.push_back(i.s(i.n(4)));
            tables.push_back(std::move(t));
        }
        return !i.bad;
    }
    foreign = true;
    if (!d.compare(0, 15, "OPLDatabaseFile")) {          // a Series 3's
        Table t; t.name = "Table1"; In i(d, 22);
        while (i.p < d.size() && !i.bad) {
            const uint32_t h = i.n(2), z = h & 0xFFF, next = uint32_t(i.p) + z;
            if (h >> 12 == 2 && t.fields.empty()) for (uint32_t k = 0; k < z; k++) t.fields.push_back({"Field" + std::to_string(k + 1), int(i.n(1)) & 3});
            else if (h >> 12 == 1) t.records.push_back(i.s(z));
            i.p = next;
        }
        if (t.fields.empty()) return false;
        tables.push_back(std::move(t)); return true;
    }
    if (d.size() < 40 || uint8_t(d[0]) != 0x50 || uint8_t(d[3]) != 0x10) return false;
    // The Psion's own: in pages, with two bytes between each, and a list of where each stream in it is.
    string b = d.substr(0, 0x20); for (size_t p = 0x20; p < d.size(); p += 0x4002) b += d.substr(p, 0x4000);
    In i(b, 16); const uint32_t backup = i.n(4), handle = i.n(4), ref = i.n(4);
    i.p = handle ? b.size() - std::min(b.size(), size_t(12 + 5 * size_t(handle))) : ref + 0x14 >= b.size() ? (backup >> 1) + 0x14 : ref + 0x14;
    i.n(4); i.n(4); const uint32_t n = i.n(4); if (i.bad || n < 2 || n > 100000) return false;
    std::vector<size_t> toc(1); for (uint32_t k = 0; k < n && !i.bad; k++) { i.n(1); const uint32_t o = i.n(4); toc.push_back(o ? o + 0x20 : 0); }
    i.p = toc[2]; if (i.n(4) != 0x10000069) return false;
    i.p = toc[2] + 9;
    static const int8_t TYPE[17] = {-1, -1, -1, 0, -1, 1, -1, -1, -1, 2, -1, 3, -1, -1, -1, -1, -1};
    struct Raw { int type; }; 
    for (uint32_t tn = i.card(); tn-- && !i.bad;) {
        Table t; t.name = i.s(i.length()); std::vector<int> raw;
        for (uint32_t fn = i.card(); fn-- && !i.bad;) { Field f; f.name = i.s(i.length()); const uint32_t r = i.n(1); i.n(1); if (r == 11) i.n(1); raw.push_back(int(r)); f.known = r < 17 && TYPE[r] >= 0; f.type = f.known ? TYPE[r] : 0; t.fields.push_back(f); }
        i.n(1); uint32_t at = i.n(4) - 1; i.n(1); if (i.bad) return false;
        bool first = true;
        for (int limit = 0; at && at < toc.size() && toc[at] && limit < 100000; limit++) {
            In j(b, toc[at]); uint32_t next = j.n(4), bits = j.n(2);
            if (!(bits & 1) && next && first) { first = false; at = next; continue; }
            first = false; std::vector<uint32_t> z; for (int k = 0; k < 16; k++) if (bits >> k & 1) z.push_back(j.card());
            for (uint32_t len : z) {
                std::vector<Cell> c(t.fields.size()); const size_t end = j.p + len; size_t f = 0;
                while (j.p < end && !j.bad) {
                    const uint32_t m = j.n(1);
                    for (int bit = 0; bit < 8 && f < raw.size(); bit++, f++) {
                        const bool on = m >> bit & 1; const int r = raw[f];
                        if (r == 0) { if (on) bit++; continue; }
                        if (!on) continue;
                        if (r == 10) j.n(4), j.n(4);
                        else if (r == 14 || r == 16) { bit++; if (m >> bit & 1) j.s(j.length()); else { j.n(4); if (r == 14) j.n(4); } }
                        else cell(j, t.fields[f].type, c[f]);
                    }
                }
                j.p = end; if (end > b.size()) break;
                string rec; for (size_t k = 0; k < c.size(); k++) cell(rec, t.fields[k].type, c[k]); t.records.push_back(std::move(rec));
            }
            at = next;
        }
        tables.push_back(std::move(t));
    }
    return !tables.empty();
}

bool spec(const string& s0, Spec& o) {
    string s = s0; s.erase(0, std::min(s.find_first_not_of(' '), s.size())); size_t e;
    if (!s.empty() && s[0] == '"') { e = s.find('"', 1); o.file = s.substr(1, e == s.npos ? s.npos : e - 1); s = e == s.npos ? "" : s.substr(e + 1); }
    else {          // names can have spaces in them, so it ends where one of these begins
        const string l = low(s); e = std::min(l.find(" select "), l.find(" fields ")); o.file = s.substr(0, e); s = e == s.npos ? "" : s.substr(e);
    }
    while (!o.file.empty() && o.file.back() == ' ') o.file.pop_back();
    if (s.find_first_not_of(' ') == s.npos) return !o.file.empty();
    string l = low(s) + " "; bool in = false; for (char& c : l) { if (c == '\'') in = !in; else if (in) c = 'x'; }
    static const char* const K[6] = {" select ", " fields ", " from ", " to ", " where ", " order by "}; size_t at[6];
    for (int k = 0; k < 6; k++) at[k] = l.find(K[k]);
    auto part = [&](int k) { if (at[k] == l.npos) return string(); const size_t b = at[k] + strlen(K[k]); size_t z = s.size(); for (size_t a : at) if (a != l.npos && a > at[k]) z = std::min(z, a); string p = b < z ? s.substr(b, z - b) : ""; p.erase(0, std::min(p.find_first_not_of(' '), p.size())); while (!p.empty() && p.back() == ' ') p.pop_back(); return p; };
    const string f = at[0] != l.npos ? part(0) : part(1); if (f.empty()) return false;
    if (f != "*") { o.some = true; for (string x : commas(f)) { if (auto b = x.find('('); b != x.npos) x.erase(b); while (!x.empty() && x.back() == ' ') x.pop_back(); o.fields.push_back(x); } }
    const string t = at[2] != l.npos ? part(2) : part(3); if (!t.empty()) o.table = t;
    o.where = part(4);
    if (at[5] != l.npos) for (string x : commas(part(5))) { bool up = true; const string y = low(x); if (y.size() > 5 && y.ends_with(" desc")) { up = false; x.erase(x.size() - 5); } else if (y.ends_with(" asc")) x.erase(x.size() - 4); while (!x.empty() && x.back() == ' ') x.pop_back(); o.order.push_back({x, up}); }
    return true;
}

int View::choose(const Spec& s) {
    Table& b = t(); size_t next = 0;
    for (size_t k = 0; k < vars.size(); k++) {
        int f = -1;
        if (s.some) { if (k >= s.fields.size()) return -2; for (size_t i = 0; i < b.fields.size(); i++) if (low(b.fields[i].name) == low(s.fields[k])) f = int(i); }
        else { while (next < b.fields.size() && !b.fields[next].known) next++; if (next < b.fields.size()) f = int(next++); }
        if (f < 0) return -100;
        if (b.fields[size_t(f)].type != vars[k].type) return -2;
        vars[k].field = f;
    }
    rows.clear();
    for (size_t i = 0; i < b.records.size(); i++) {
        if (!s.where.empty()) { const auto c = cells(b, b.records[i]); Where w{b, c, s.where}; const bool v = w.either(); if (w.bad) return -77; if (!v) continue; }
        rows.push_back(int(i));
    }
    for (size_t k = s.order.size(); k--;) {
        int f = -1; for (size_t i = 0; i < b.fields.size(); i++) if (low(b.fields[i].name) == low(s.order[k].first)) f = int(i);
        if (f < 0) return -100;
        std::vector<Cell> c(b.records.size()); for (int r : rows) c[size_t(r)] = cells(b, b.records[size_t(r)])[size_t(f)];
        const bool words = b.fields[size_t(f)].type == 3, up = s.order[k].second;
        std::stable_sort(rows.begin(), rows.end(), [&](int x, int y) { if (!up) std::swap(x, y); const Cell &p = c[size_t(x)], &q = c[size_t(y)]; return words ? low(p.s) < low(q.s) : p.n < q.n; });
    }
    return go(1);
}
int View::go(int to) {
    pos = to < 1 ? 1 : std::min(to, int(rows.size()) + 1); state = LOOKING;
    std::vector<Cell> c; if (!eof()) c = cells(t(), t().records[size_t(rows[size_t(pos - 1)])]);
    for (Var& v : vars) v.now = c.empty() ? Cell() : c[size_t(v.field)];
    return 0;
}
View::Var* View::var(const string& n) { for (Var& v : vars) if (low(v.name) == low(n)) return &v; return nullptr; }
string View::pack(const string* was) const {
    const Table& b = t(); auto c = was ? cells(b, *was) : std::vector<Cell>(b.fields.size());
    for (const Var& v : vars) c[size_t(v.field)] = v.now;
    string o; for (size_t k = 0; k < c.size(); k++) cell(o, b.fields[k].type, c[k]); return o;
}
int View::add(bool replace) {
    if (onlyRead) return -44;
    if (state == INSERTING || state == MODIFYING) return -125;
    Table& b = t(); if (replace && eof()) return -36;
    const string s = pack(replace ? &b.records[size_t(rows[size_t(pos - 1)])] : nullptr);
    if (replace) { state = LOOKING; if (int e = erase()) return e; }
    b.records.push_back(s); rows.push_back(int(b.records.size()) - 1); file->changed = true;
    return go(int(rows.size()));
}
int View::put() {
    if (onlyRead) return -44;
    if (state != INSERTING && state != MODIFYING) return -125;
    Table& b = t(); file->changed = true;
    if (state == INSERTING) { b.records.push_back(pack(nullptr)); rows.push_back(int(b.records.size()) - 1); return go(int(rows.size())); }
    if (eof()) return -36;
    string& r = b.records[size_t(rows[size_t(pos - 1)])]; r = pack(&r); return go(pos);
}
int View::erase() {
    if (onlyRead) return -44;
    if (eof()) return -36;
    const int r = rows[size_t(pos - 1)]; rows.erase(rows.begin() + pos - 1); for (int& x : rows) if (x > r) x--;
    t().records.erase(t().records.begin() + r); file->changed = true; return go(pos);
}
int View::find(const string& what, int from, int count, int how) {
    const Table& b = t(); const int way = how & 3, step = way & 1 ? 1 : -1;
    for (int p = way == 2 ? int(rows.size()) : way == 3 ? 1 : pos; p >= 1 && p <= int(rows.size()); p += step) {
        const auto c = cells(b, b.records[size_t(rows[size_t(p - 1)])]); int n = 0;
        for (size_t k = 0; k < c.size(); k++) { if (b.fields[k].type != 3) continue; n++; if (n < from || (count > 0 && n >= from + count)) continue; if (like(c[k].s, what, how & 16)) { go(p); return p; } }
    }
    return 0;
}
}
