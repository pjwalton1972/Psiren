// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "machine.h"
#include "compiler.h"
#include "../zip.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace opl {
namespace {
#include "codes.inc"
#include "includes.inc"
using std::string;
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
constexpr int PENDING = -46, STOPPED = -999;
constexpr uint32_t FIELD = 0x80000000;               // not in memory: a database's field. The letter, and then which of what was opened
struct Why { int16_t n; const char* s; };
const Why WHYS[] = {{-1, "General failure"}, {-2, "Invalid arguments"}, {-3, "O/S error"}, {-4, "Not supported"}, {-5, "Underflow"}, {-6, "Overflow"}, {-7, "Out of range"}, {-8, "Divide by zero"}, {-9, "In use"}, {-10, "No system memory"},
    {-21, "Font not loaded"}, {-22, "Too wide"}, {-23, "Too many items"}, {-32, "File already exists"}, {-33, "File does not exist"}, {-34, "Write failed"}, {-35, "Read failed"}, {-36, "End of file"}, {-37, "Disk full"}, {-38, "Invalid name"},
    {-39, "Access denied"}, {-40, "File or device in use"}, {-41, "Device does not exist"}, {-42, "Directory does not exist"}, {-43, "Record too large"}, {-44, "Read only file"}, {-45, "Invalid I/O request"}, {-46, "I/O operation pending"},
    {-47, "Invalid volume"}, {-48, "I/O cancelled"}, {-62, "Drive not ready"}, {-77, "Syntax error"}, {-85, "Structure fault"}, {-87, "Syntax error"}, {-96, "Illegal opcode"}, {-97, "Wrong number of arguments"}, {-98, "Undefined externals"}, {-99, "Procedure not found"},
    {-100, "Field not found"}, {-101, "File already open"}, {-102, "File not open"}, {-103, "Record too big"}, {-104, "Module already loaded"}, {-105, "Maximum modules loaded"}, {-106, "Module does not exist"}, {-107, "Incompatible translator version"}, {-108, "Module not loaded"},
    {-109, "Bad file type"}, {-110, "Type violation"}, {-111, "Subscript or dimension error"}, {-112, "String too long"}, {-113, "Device already open"}, {-114, "Escape key pressed"}, {-117, "Too many windows or bitmaps"}, {-118, "Drawable not open"}, {-119, "Invalid window"},
    {-120, "Screen access denied"}, {-121, "OPX not found"}, {-122, "Incompatible OPX version"}, {-123, "OPX procedure not found"}, {-124, "STOP used in callback"}, {-125, "Incompatible update mode"}, {-126, "In database transaction"}};
uint32_t u2(const string& d, size_t i) { return i + 2 <= d.size() ? uint8_t(d[i]) | uint8_t(d[i + 1]) << 8 : 0; }
uint32_t u4(const string& d, size_t i) { return u2(d, i) | u2(d, i + 2) << 16; }
uint8_t up1(uint8_t c) { return (c >= 'a' && c <= 'z') || (c >= 0xE0 && c != 0xF7 && c < 0xFF) ? uint8_t(c - 32) : c; }
uint8_t low1(uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c != 0xD7 && c < 0xDF) ? uint8_t(c + 32) : c; }
string upper(string s) { for (char& c : s) c = char(up1(uint8_t(c))); return s; }
string lower(string s) { for (char& c : s) c = char(low1(uint8_t(c))); return s; }
int64_t daysOf(int y, int mo, int d) { y -= mo <= 2; const int64_t e = (y >= 0 ? y : y - 399) / 400; const unsigned yo = unsigned(y - e * 400), doy = unsigned((153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1), doe = yo * 365 + yo / 4 - yo / 100 + doy; return e * 146097 + int64_t(doe) - 719468; }          // from 1970
void dateOf(int64_t z, int& y, int& mo, int& d) { z += 719468; const int64_t e = (z >= 0 ? z : z - 146096) / 146097; const unsigned doe = unsigned(z - e * 146097), yo = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yo + yo / 4 - yo / 100), mp = (5 * doy + 2) / 153; d = int(doy - (153 * mp + 2) / 5 + 1); mo = int(mp < 10 ? mp + 3 : mp - 9); y = int(yo + e * 400) + (mo <= 2); }
constexpr int FROM1900 = 25567;                      // days from then to 1970
int64_t secondsOf(const Time& t) { return daysOf(t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.minute * 60 + t.second; }
Time timeOf(int64_t s) { Time t{}; int64_t d = s / 86400; int r = int(s % 86400); if (r < 0) { r += 86400; d--; } dateOf(d, t.year, t.month, t.day); t.hour = r / 3600; t.minute = r / 60 % 60; t.second = r % 60; t.weekday = int(((d + 3) % 7 + 7) % 7); return t; }
int weekOf(int y, int mo, int d) { const int64_t n = daysOf(y, mo, d), th = n - ((n + 3) % 7 + 7) % 7 + 3; int ty, a, b; dateOf(th, ty, a, b); return int((th - daysOf(ty, 1, 1)) / 7) + 1; }
bool dateOk(int y, int mo, int d) { if (mo < 1 || mo > 12 || d < 1) return false; const int n = int(daysOf(mo == 12 ? y + 1 : y, mo == 12 ? 1 : mo + 1, 1) - daysOf(y, mo, 1)); return d <= n; }
const char* const DAYS_[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
const char* const MONTHS_[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
}
const char* meaning(int e) { for (const Why& w : WHYS) if (w.n == e) return w.s; return "Unknown error"; }

bool included(const string& name, string& t) {
    string all(INCLUDES_WHOLE, 0); if (!inflate(INCLUDES, sizeof INCLUDES, reinterpret_cast<uint8_t*>(all.data()), all.size())) return false;
    const size_t a = all.find("\f" + name + "\n"); if (a == all.npos) return false;
    const size_t b = a + name.size() + 2, e = all.find('\f', b); t = all.substr(b, e == all.npos ? e : e - b); return true;
}

// What was in Z:\\System\\Opl on a Psion. It's made here, when it's wanted.
static bool part(const string& name, string& d) { string t; About a; Mistake w; return included(lower(name) + ".opl", t) && compile("Z:\\System\\Opl\\" + name, t, d, a, w); }

Machine::Machine(Host& h, uint32_t memory) : host(h), m(memory), heap(memory & ~3u), s(600), text(24000) { }
double Machine::rd8(uint32_t a) { double d = 0; if (ok(a, 8)) memcpy(&d, &m[a], 8); return d; }
void Machine::wr8(uint32_t a, double d) { if (ok(a, 8)) memcpy(&m[a], &d, 8); }
void Machine::pushS(const char* p, size_t n) {
    if (n > 255) { fail(-112); n = 255; }
    if (sp >= int(s.size()) || size_t(tp) + n + 1 > text.size()) { fail(-10); return; }
    s[size_t(sp)].i = tp; s[size_t(sp++)].more = 0; text[size_t(tp)] = char(n); memmove(&text[size_t(tp) + 1], p, n); tp += int(n) + 1;
}
string Machine::popS() { if (sp <= 0) { fail(-10); return ""; } const int a = s[size_t(--sp)].i; if (a < 0 || a >= int(text.size())) { fail(-110); return ""; } tp = a; return string(&text[size_t(a) + 1], uint8_t(text[size_t(a)])); }
void Machine::pushSubstring(size_t from, size_t n) { char* p = &text[size_t(s[size_t(sp - 1)].i)]; const size_t z = uint8_t(*p); from = std::min(from, z); n = std::min(n, z - from); if (from) memmove(p + 1, p + 1 + from, n); *p = char(n); tp = s[size_t(sp - 1)].i + int(n) + 1; }

// What ALLOC gives: each has how long it is in front of it, with 1 added while it's used. They go from heap up to the end.
uint32_t Machine::alloc(uint32_t was, uint32_t n) {
    if (was && (was < heap + 4 || was >= m.size() || (was & 3) || !(rd4(was - 4) & 1))) { fail(-2); return 0; }
    if (n > m.size()) return 0;
    uint32_t have = was ? allocated(was) : 0;
    if (!n) { if (was) wr4(was - 4, int32_t(have)); while (heap < m.size() && !(rd4(heap) & 1)) heap += 4 + uint32_t(rd4(heap)); return 0; }
    n = (n + 3) & ~3u;
    if (was && n <= have) return was;                // (it stays as long as it was: LENALLOC says so)
    for (uint32_t a = heap; a < m.size();) {
        uint32_t z = uint32_t(rd4(a)); if (z & 1) { a += 4 + (z & ~1u); continue; }
        while (a + 4 + z < m.size() && !(rd4(a + 4 + z) & 1)) z += 4 + uint32_t(rd4(a + 4 + z));          // with those after it that are free
        wr4(a, int32_t(z));
        if (z >= n) { if (z >= n + 16) { wr4(a + 4 + n, int32_t(z - n - 4)); z = n; } wr4(a, int32_t(z | 1)); if (was) { memcpy(&m[a + 4], &m[was], have); wr4(was - 4, int32_t(have)); } return a + 4; }
        a += 4 + z;
    }
    if (heap < top + n + 4 + 2048) return 0;
    heap -= n + 4; wr4(heap, int32_t(n | 1)); memset(&m[heap + 4], 0, n);
    if (was) { memcpy(&m[heap + 4], &m[was], have); wr4(was - 4, int32_t(have)); }
    return heap + 4;
}

// ---- programs
bool Machine::check(const string& d) { if (d.size() < 40 || u4(d, 0) != 0x10000037) return false; const uint32_t r = u4(d, 16); return r + 20 < d.size() && u4(d, r) == 0x10000168 && u2(d, r + 6) == 0x200A; }
int Machine::load(const string& p, const string& d, Module*& out) {
    if (!check(d)) return d.compare(0, 13, "OPLObjectFile") ? -109 : -107;
    for (auto& x : modules) if (upper(x->path) == upper(p)) return -104;
    if (modules.size() >= 16) return -105;
    auto n = std::make_unique<Module>(); n->path = p; n->d = d; const string& f = n->d;
    const uint32_t r = u4(f, 16), name = u4(f, r + 8), table = u4(f, r + 12), opxs = u4(f, r + 16);
    if (name && name < f.size()) n->source = f.substr(name + 1, uint8_t(f[name]));
    for (size_t i = table; i < f.size() && f[i];) { const size_t z = uint8_t(f[i]); auto q = std::make_unique<Proc>(); q->name = f.substr(i + 1, z); q->in = n.get(); q->head = u4(f, i + 1 + z); q->line = int(u2(f, i + 5 + z)) + 1; i += z + 7; if (q->head < f.size()) n->procs.push_back(std::move(q)); }
    if (opxs) { size_t i = opxs + 2; for (uint32_t k = u2(f, opxs); k-- && i < f.size();) { const size_t z = uint8_t(f[i]); n->opxs.push_back({upper(f.substr(i + 1, z)), u4(f, i + 1 + z)}); i += z + 7; } }
    out = n.get(); modules.push_back(std::move(n)); generation++; return 0;
}
void Machine::ready(Proc& p) {
    const string& f = p.in->d; size_t i = p.head + 2; const size_t code = i + u2(f, p.head);
    p.data = u2(f, i); p.size = u2(f, i + 2); i += 6; const int n = uint8_t(f[std::min(i, f.size() - 1)]); i++;
    for (int k = 0; k < n; k++) p.takes.insert(p.takes.begin(), uint8_t(f[std::min(i++, f.size() - 1)]));
    auto name = [&] { const size_t z = i < f.size() ? uint8_t(f[i]) : 0; i += z + 1; return i <= f.size() ? f.substr(i - z, z) : string(); };
    auto byte = [&] { return i < f.size() ? uint8_t(f[i++]) : 0; };
    uint32_t z = u2(f, i); i += 2; const size_t from = i; size_t e = i + z;
    while (i < e && i < f.size()) { Global g_; g_.name = name(); g_.type = byte(); g_.at = u2(f, i); i += 2; p.globals.push_back(std::move(g_)); }
    p.table = z; z = u2(f, i); i += 2; e = i + z; p.table += z;
    while (i < e && i < f.size()) { Sub q; q.at = uint32_t(i - from + 16); q.name = name(); q.count = byte(); p.subs.push_back(std::move(q)); }
    while (i < f.size() && f[i]) { Global g_; g_.name = name(); g_.type = byte(); g_.at = 0; p.others.push_back(std::move(g_)); }
    i++;
    while (uint32_t a = u2(f, i)) { i += 2; p.words.push_back({a, byte()}); }
    i += 2; while (uint32_t a = u2(f, i)) { p.arrays.push_back({a, int(u2(f, i + 2))}); i += 4; }
    p.code = uint32_t(code); if (code + p.size > f.size()) { p.size = 0; fail(-109); }
    p.ready = true;
}
Machine::Proc* Machine::findProc(const string& n) { for (auto& x : modules) for (auto& p : x->procs) if (p->name == n) return p.get(); return nullptr; }
// What it's given is on the stack, each with its type on top of it.
void Machine::call(Proc* p, int count) {
    if (!p) { fail(-99); return; }
    if (!p->ready) ready(*p);
    if (int(p->takes.size()) != count) { fail(-97); return; }
    if (err) return;
    uint32_t need = (p->data + 7) & ~3u, a = top; const int first = sp - count * 2;
    if (first < 0) { fail(-10); return; }
    for (int k = 0; k < count; k++) need += p->takes[size_t(k)] == 3 ? 260 : 8;
    if (frames.size() > 400 || a + need + 64 > heap) { fail(-10); return; }
    memset(&m[a], 0, need);
    Frame_ f; f.p = p; f.at = a; f.end = top; f.ip = ip; f.trap = -1; f.outer = outer.size(); int low = tp;
    uint32_t q = a + ((p->data + 7) & ~3u);
    for (int k = 0; k < count; k++) {
        const int t = p->takes[size_t(k)], given = s[size_t(first + k * 2 + 1)].i; const V v = s[size_t(first + k * 2)];
        if (t != given) { fail(-110); return; }
        if (t == 3) { low = std::min(low, int(v.i)); const uint8_t z = uint8_t(text[size_t(v.i)]); m[q] = z; memcpy(&m[q + 1], &text[size_t(v.i)], z + 1u); outer.push_back(q + 1); q += 260; }
        else { if (t == 2) wr8(q, v.d); else if (t) wr4(q, v.i); else wr2(q, v.i); outer.push_back(q); q += 8; }
    }
    sp = first; tp = low; f.sp = sp; f.tp = tp;
    for (const Global& o : p->others) {
        uint32_t at = 0;
        for (size_t k = frames.size(); k-- && !at;) for (const Global& h : frames[k].p->globals) if (h.name == o.name && h.type == o.type) { at = frames[k].at + h.at; break; }
        if (!at) { outer.resize(f.outer); lastWhere = o.name; fail(-98); return; }
        outer.push_back(at);
    }
    for (auto& w : p->words) if (w.first < p->data) m[a + w.first] = uint8_t(w.second);
    for (auto& w : p->arrays) wr2(a + w.first, w.second);
    // Each of an array of words has how many it can have only once, in front.
    top = a + need; frames.push_back(f);
    c = reinterpret_cast<const uint8_t*>(p->in->d.data()) + p->code; size = p->size; ip = 0;
}
void Machine::leave(int type) {
    const Frame_ f = frames.back(); V v{}; string w; if (type == 3) w = popS(); else v = popV();
    outer.resize(f.outer); top = f.end; frames.pop_back(); sp = f.sp; tp = f.tp;
    if (type == 3) pushS(w); else if (sp < int(s.size())) s[size_t(sp++)] = v;
    if (frames.empty()) { over = true; return; }
    ip = f.ip; const Proc* p = frames.back().p; c = reinterpret_cast<const uint8_t*>(p->in->d.data()) + p->code; size = p->size;
}
bool Machine::caught() {
    const int e = err; err = 0;
    if (e == STOPPED) { err = e; return false; }
    last = e;
    const Proc* p = frames.back().p; const string more = e == -98 ? "," + lastWhere : ""; string f = p->in->path; if (auto q = f.rfind('\\'); q != f.npos) f.erase(0, q + 1); if (auto q = f.rfind('.'); q != f.npos) f.erase(q);
    lastWhere = "Error in " + f + "\\" + p->name + more;
    if (trap) { trap = false; sp = frames.back().sp; tp = frames.back().tp; return true; }
    while (!frames.empty()) {
        Frame_& r = frames.back();
        if (r.trap >= 0) { sp = r.sp; tp = r.tp; ip = uint32_t(r.trap); const Proc* q = r.p; c = reinterpret_cast<const uint8_t*>(q->in->d.data()) + q->code; size = q->size; return true; }
        if (frames.size() == 1) break;
        outer.resize(r.outer); top = r.end; frames.pop_back();
    }
    err = e; return false;
}
Ending Machine::run(const string& p, const string& opo, const string& doc) {
    g.fonts = nullptr; static Host* its; its = &host; g.fonts = [](int f, int st, int z) -> const Font& { return its->font(f, st, z); };
    g.begin(); setFont(0x10000263, 0);
    memset(m.data(), 0, m.size()); program = p; document = doc; folder = p.substr(0, p.rfind('\\') + 1);
    const Time t = host.now(); seed = uint32_t(secondsOf(t)) ^ host.ms() * 7919;
    Ending r; Module* q = nullptr; const Proc* at = nullptr;
    err = load(p, opo, q);
    if (!err && q->procs.empty()) err = -99;
    if (!err) { call(q->procs[0].get(), 0); frames.empty() ? void() : void(frames.back().end = 16); }
    uint32_t n = 0;
    while (!over) {
        if (err) { at = frames.empty() ? nullptr : frames.back().p; if (!at || !caught()) break; }
        step();
        if (!(++n & 1023)) { const uint32_t now = host.ms(); if (now - shownAt > 60) { flush(update); if (!pump(0)) err = STOPPED; } }
    }
    for (auto& v : views) if (v) { keep(*v); v.reset(); }
    for (auto& f : files) if (f.second.dirty) host.write(card(f.second.path), f.second.d);
    if (err == STOPPED) { r.stopped = true; return r; }
    if (err) { r.error = err; r.why = meaning(err); if (err == -98) { auto k = lastWhere.rfind(','); if (k != string::npos) r.why += ": " + lastWhere.substr(k + 1); } if (at) { r.procedure = at->name; r.file = at->in->source; r.line = at->line; } }
    return r;
}

// ---- what's in variables
void Machine::fetch(uint32_t a, int type) { if (!type) push(rd2(a)); else if (type == 3) { if (ok(a, 1) && ok(a, 1u + m[a])) pushS(reinterpret_cast<char*>(&m[a + 1]), m[a]); } else if (type == 2) pushF(rd8(a)); else push(rd4(a)); }
void Machine::store(const V& to, int type) {          // what's on top goes there
    const uint32_t a = uint32_t(to.i);
    if (a & FIELD) {
        View* v = views[a >> 16 & 31].get(); const size_t k = a & 0xFFFF; if (!v || k >= v->vars.size()) { fail(-102); return; }
        Cell& o = v->vars[k].now; if (type == 3) o.s = popS(); else o.n = type == 2 ? popF() : pop();
        if (v->state == View::LOOKING) v->state = View::CHANGED;
        return;
    }
    if (type == 3) { const string w = popS(); if (int(w.size()) > to.more) { fail(-112); return; } if (ok(a, uint32_t(w.size()) + 1)) { m[a] = uint8_t(w.size()); memcpy(&m[a + 1], w.data(), w.size()); } }
    else if (type == 2) wr8(a, popF()); else if (type) wr4(a, pop()); else wr2(a, pop());
}
uint32_t Machine::indirect(int at) { const Frame_& f = frames.back(); const size_t k = f.outer + (uint32_t(at) - 18 - f.p->table) / 2; if (k >= outer.size()) { fail(-98); return 16; } return outer[k]; }

// ---- numbers as words
string Machine::number(double d) const { if (d == 0) return "0"; char b[40]; snprintf(b, sizeof b, "%.12g", d); string o = b; for (char& x : o) if (x == 'e') x = 'E'; return o; }
string Machine::fixed(double d, int places, int wide, char how) {
    char b[400]; const int w = std::min(abs(wide), 255); string o;
    if (how == 'n') { snprintf(b, sizeof b, "%.0f", d < 0 ? -std::floor(-d + .5) : std::floor(d + .5)); o = b; if (o == "-0") o = "0"; }
    else if (how == 'f') { snprintf(b, sizeof b, "%.*f", std::clamp(places, 0, 60), d); o = b; }
    else if (how == 'e') { snprintf(b, sizeof b, "%.*E", std::clamp(places, 0, 20), d); o = b; }
    else { for (int k = 15; k > 0; k--) { snprintf(b, sizeof b, "%.*g", k, d); o = b; if (k == 15) if (double q = strtod(b, nullptr); q != d && fabs(d) < 1e15) { snprintf(b, sizeof b, "%.15g", d); o = b; } if (int(o.size()) <= w) break; } for (char& x : o) if (x == 'e') x = 'E'; }
    if (int(o.size()) > w) o = string(size_t(w), '*');
    if (wide < 0) o.insert(0, size_t(w) - o.size(), ' ');
    return o;
}
void Machine::eval() {
    const string e = popS(); if (err) return;
    string made; About a; Mistake why;
    if (!compile("", "PROC EVALUATE:\nRETURN " + e + "\nENDP\n", made, a, why)) { fail(-87); return; }
    for (size_t i = 0; i < modules.size(); i++) if (modules[i]->path == "*") {          // the last one's done with, unless it's what's asking
        bool going = false; for (auto& f : frames) going |= f.p->in == modules[i].get();
        if (going) modules[i]->path = "**"; else { modules.erase(modules.begin() + long(i)); generation++; } break; }
    Module* q; if (int k = load("*", made, q)) { fail(k); return; }
    call(q->procs[0].get(), 0);
}

// ---- names of files. Which drive it is makes no difference: they're all on the card
string Machine::path(const string& p) const {
    if (p.empty()) return folder;
    if (p.size() > 1 && p[1] == ':') return p.size() > 2 && p[2] == '\\' ? p : p.substr(0, 2) + folder.substr(2) + p.substr(2);
    return p[0] == '\\' ? folder.substr(0, 2) + p : folder + p;
}
string Machine::card(const string& p) { string o = p.size() > 1 && p[1] == ':' ? p.substr(2) : p; for (char& x : o) if (x == '\\') x = '/'; while (!o.empty() && o[0] == '/') o.erase(0, 1); while (!o.empty() && o.back() == '/') o.pop_back(); return utf(o); }
int Machine::exists(const string& p0) {              // 0 no, 1 a file, 2 a folder
    const string p = there(p0); if (p.empty()) return 2;
    std::vector<Found> l; const size_t k = p.rfind('/'); if (!host.list(k == p.npos ? "" : p.substr(0, k), l)) return 0;
    const string n = lower(k == p.npos ? p : p.substr(k + 1)); for (Found& f : l) if (lower(f.name) == n) return f.folder ? 2 : 1;
    return 0;
}
string Machine::module(const string& n) const { string p = path(n); const size_t k = p.rfind('\\'); if (p.find('.', k == p.npos ? 0 : k) == p.npos) p += ".opo"; return p; }

// ---- the screen, and what people do
void Machine::flush(bool now) { shownAt = host.ms(); if (!now) return; clocks(); const Rect r = g.show(host.screen(), shownAt); if (r.any()) host.shown(r); }
int Machine::small(int k) { switch (k) { case 4103: return 259; case 4104: return 258; case 4105: return 256; case 4106: return 257; case 4098: return 262; case 4099: return 263; case 4100: return 260; case 4101: return 261; case 4150: case 10000: return 290; default: return k > 255 ? 0 : k; } }
bool Machine::pump(int ms) {
    Input in; bool any = false;
    // It wakes for whatever's due.
    const uint32_t now = host.ms(); auto due = [&](uint32_t t) { const int d = std::max(int(t - now), 0); if (ms < 0 || d < ms) ms = d; };
    if (ms) { for (const Request& r : asked) if (r.what == TIMER || r.what == SOUND) due(r.due); if (g.moving()) due(now + 50); if (!g.message.empty()) due(g.messageUntil); if (g.cursor.window) due(now + 400); for (int id : g.order) if (g.d[id]->clock) due(now + 1000); if (!g.busy.empty() && int32_t(g.busyFrom - now) > 0) due(g.busyFrom); }
    if (host.wait(in, ms)) {
        if (in.kind == Input::STOP) { err = STOPPED; return false; }
        if (in.kind != Input::NOTHING) { any = true; mods = in.mods; if (inputs.size() < 64 && !(in.kind == Input::MOVE && !inputs.empty() && inputs.back().kind == Input::MOVE && (inputs.back() = in, true))) inputs.push_back(in); }
    }
    if (g.cursor.window && ms) { g.cursor.lit = any || !g.cursor.lit; if (const Drawable* p = g.at(g.cursor.window)) { const int was = g.now; g.now = g.cursor.window; g.touch(g.cursor.x, g.cursor.y, g.cursor.w, g.cursor.h); g.now = was; (void)p; } }
    serve(); return true;
}
void Machine::done(const Request& r, int code) { wr2(r.stat, code); signals++; }
bool Machine::take(Input& in, bool keys) {
    while (!inputs.empty()) {
        in = inputs.front(); inputs.erase(inputs.begin());
        if (in.kind == Input::KEY) return true;
        if (keys) continue;
        if (in.kind == Input::WOKE) return true;
        const int w = in.kind == Input::DOWN ? g.windowAt(in.x, in.y) : penWindow; if (in.kind == Input::DOWN) penWindow = w;
        const Drawable* d = g.at(w); if (!d || (in.kind == Input::MOVE && d->filter & 4)) continue;
        return true;
    }
    return false;
}
void Machine::fill(uint32_t a, const Input& in) {
    const int32_t t = int32_t(host.ms() * 1000u);
    if (in.kind == Input::KEY) { wr4(a, in.key); wr4(a + 4, t); wr4(a + 8, in.scan); wr4(a + 12, in.mods); wr4(a + 16, in.again); return; }
    if (in.kind == Input::WOKE) { wr4(a, 0x403); wr4(a + 4, t); return; }
    const Drawable* d = g.at(penWindow); wr4(a, 0x408); wr4(a + 4, t); wr4(a + 8, penWindow); wr4(a + 12, in.kind == Input::DOWN ? 0 : in.kind == Input::UP ? 1 : 6); wr4(a + 16, in.mods); wr4(a + 20, in.x - (d ? d->x : 0)); wr4(a + 24, in.y - (d ? d->y : 0)); wr4(a + 28, in.x); wr4(a + 32, in.y);
}
void Machine::serve() {
    const uint32_t now = host.ms();
    for (size_t i = 0; i < asked.size();) {
        const Request r = asked[i]; Input in;
        if (r.what == TIMER || r.what == SOUND ? int32_t(now - r.due) < 0 : !take(in, r.what == KEYS)) { i++; continue; }
        asked.erase(asked.begin() + long(i));
        if (r.what == EVENT) fill(r.out, in); else if (r.what == KEYS) { wr2(r.out, small(in.key)); wr2(r.out + 2, in.mods | (in.again ? 256 : 0)); }
        done(r, 0);
    }
}
void Machine::event(uint32_t a) { Input in; flush(); while (!take(in, false)) { if (!pump(-1)) return; flush(); } fill(a, in); }
void Machine::waitStat(uint32_t a) {
    flush();
    while (!err && rd2(a) == PENDING) { bool any = false; for (const Request& r : asked) any |= r.stat == a; if (!any) { fail(-2); return; } if (!pump(-1)) return; flush(); }
    if (signals) signals--;
}
int Machine::key(bool wait) { Input in; for (;;) { if (take(in, true)) { mods = in.mods; if (const int k = small(in.key)) return k; continue; } if (!wait) { if (!pump(0)) return 0; if (!take(in, true)) return 0; mods = in.mods; return small(in.key); } flush(); if (!pump(-1)) return 0; } }
void Machine::clocks() {
    const Time t = host.now(); const int now = t.hour * 60 + t.minute;
    for (int id : g.order) {
        Drawable& d = *g.d[id]; if (!d.clock || d.clockWas == now) continue;
        d.clockWas = now; const int was = g.now; g.now = id; const Drawable keep_ = [&] { Drawable k; k.px = d.px; k.py = d.py; k.gmode = d.gmode; k.ink = d.ink; k.paper = d.paper; return k; }();
        d.gmode = 0; d.ink = 3; d.paper = 0; const int x = d.clockX, y = d.clockY;
        if (d.clock == 7 || d.clock == 9 || d.clock == 6) {
            const int r = d.clock == 9 ? 38 : 22; g.box(x, y, r * 2 + 1, r * 2 + 1, 1, 0); d.px = x + r; d.py = y + r; g.ellipse(r, r, false);
            for (int k = 0; k < 12; k++) { const double a = k * M_PI / 6; g.line(x + r + int(std::lround(sin(a) * (r - 3))), y + r - int(std::lround(cos(a) * (r - 3))), x + r + int(std::lround(sin(a) * (r - 1))), y + r - int(std::lround(cos(a) * (r - 1)))); }
            auto hand = [&](double a, double z) { d.pen = 2; g.line(x + r, y + r, x + r + int(std::lround(sin(a) * z)), y + r - int(std::lround(cos(a) * z))); d.pen = 1; };
            hand((t.hour % 12 + t.minute / 60.0) * M_PI / 6, r * .5); hand(t.minute * M_PI / 30, r * .8);
        } else { char b[8]; snprintf(b, sizeof b, "%02d:%02d", t.hour, t.minute); g.words(b, x, y, 3, d.clock == 8 ? 0x100001F6 : d.font, 1, 3, 0); }
        d.px = keep_.px; d.py = keep_.py; d.gmode = keep_.gmode; d.ink = keep_.ink; d.paper = keep_.paper; g.now = was;
    }
}

// ---- PRINT's part of the first window
void Machine::setFont(uint32_t uid, int style) { int up, l; g.sizes(uid, style | 16, up, l); con.font = uid; con.style = style; con.cw = g.width("M", uid, style | 16); con.ch = l; const Bits& b = g.d[1]->b; con.w = b.w / con.cw; con.h = b.h / con.ch; con.x = b.w % con.cw / 2; con.y = b.h % con.ch / 2; con.cx = con.cy = 0; }
void Machine::scrollCon() { const int was = g.now; g.now = 1; const int p = g.cur().paper; g.cur().paper = 0; g.scroll(0, -con.ch, con.x, con.y, con.w * con.cw, con.h * con.ch); g.cur().paper = p; g.now = was; con.cy--; }
void Machine::print(const string& x) {
    host.said(x.data(), x.size()); const int was = g.now; g.now = 1; string run; int from = con.cx;
    auto out = [&] { if (!run.empty()) { while (con.cy >= con.h) scrollCon(); g.words(run, con.x + from * con.cw, con.y + con.cy * con.ch, 3, con.font, con.style | 16, 3, 0); run.clear(); } from = con.cx; };
    for (char q : x) {
        if (q == '\n') { out(); con.cx = from = 0; con.cy++; continue; }
        if (q == '\r') { out(); con.cx = from = 0; continue; }
        if (q == 8) { out(); if (con.cx) con.cx--; from = con.cx; continue; }
        if (q == 12) { out(); g.box(con.x, con.y, con.w * con.cw, con.h * con.ch, 0, 0); con.cx = con.cy = from = 0; continue; }
        if (q == 7) { host.beep(800, 100); continue; }
        if (con.cx >= con.w) { out(); con.cx = from = 0; con.cy++; }
        run += q == 9 ? ' ' : q; con.cx++;
    }
    out(); g.now = was; if (con.cursor) showCursor(true);
}
void Machine::showCursor(bool on) { while (on && con.cy >= con.h) scrollCon(); g.moveCursor(on ? 1 : 0, con.x + std::min(con.cx, con.w - 1) * con.cw, con.y + con.cy * con.ch, 2, con.ch); }
// Typing on the screen. False if it was left with Esc.
bool Machine::line(string& x, size_t most, bool numbers) {
    while (con.cy >= con.h) scrollCon();
    size_t at = x.size(), was = 0; int cx = con.cx, cy = con.cy; const bool old = con.cursor;
    auto draw = [&] {
        con.cursor = false; con.cx = cx; con.cy = cy; const size_t n = std::max(was, x.size()); string w = x; w.resize(n + 1, ' '); was = x.size();
        const int lines = (cx + int(w.size()) - 1) / con.w; while (cy + lines >= con.h) { con.cy = cy; scrollCon(); cy--; }
        con.cy = cy; const int p = g.now; g.now = 1;
        for (size_t i = 0; i < w.size();) { const int col = (cx + int(i)) % con.w, r = cy + (cx + int(i)) / con.w; const size_t k = std::min(w.size() - i, size_t(con.w - col)); g.words(w.substr(i, k), con.x + col * con.cw, con.y + r * con.ch, 3, con.font, con.style | 16, 3, 0); i += k; }
        g.now = p; con.cx = (cx + int(at)) % con.w; con.cy = cy + (cx + int(at)) / con.w; showCursor(true);
    };
    (void)numbers; Input in;
    for (draw();;) {
        while (!take(in, true)) { flush(); if (!pump(-1)) return false; }
        const int k = in.key;
        if (k == 13) break;
        if (k == 27) { if (x.empty()) { con.cursor = old; showCursor(old); return false; } x.clear(); at = 0; }
        else if (k == 8) { if (in.mods & 2) { if (at < x.size()) x.erase(at, 1); } else if (at) x.erase(--at, 1); }
        else if (k == 4103) { if (at) at--; } else if (k == 4104) { if (at < x.size()) at++; } else if (k == 4098) at = 0; else if (k == 4099) at = x.size();
        else if (k >= 32 && k < 256 && !(in.mods & 4)) { if (x.size() < most) x.insert(at++, 1, char(k)); }
        draw();
    }
    at = x.size(); draw(); con.cursor = old; con.cx = 0; con.cy = cy + (cx + int(x.size())) / con.w + 1; showCursor(old); host.said(x.data(), x.size()); host.said("\n", 1); return true;
}
void Machine::input(int type, bool edit) {
    const V to = popV(); const bool trapped = trap; string x;
    if (edit && ok(uint32_t(to.i), 1)) x.assign(reinterpret_cast<char*>(&m[uint32_t(to.i) + 1]), m[uint32_t(to.i)]);
    for (;;) {
        if (!line(x, type == 3 ? size_t(to.more) : 40, type != 3)) { if (err) return; if (trapped) { fail(-114); return; } continue; }
        if (type == 3) { pushS(x); store(to, 3); return; }
        const size_t b = x.find_first_not_of(' '); char* e = nullptr; const char* p = b == x.npos ? "" : x.c_str() + b; const double d = strtod(p, &e); while (*e == ' ') e++;
        const double most = type ? 2147483647.0 : 32767.0; const bool good = e != p && !*e && (type == 2 || (d <= most && d >= -most - 1));
        if (good) { if (type == 2) pushF(d); else push(int32_t(d)); store(to, type); return; }
        if (trapped) { fail(e != p && !*e ? -6 : -1); return; }
        print("?"); x.clear();
    }
}

// ---- files
int Machine::openFile(const string& n0, int mode, string* unique) {
    if (upper(n0) == "TIM:") { int h = 1; while (files.count(h)) h++; files[h].timer = true; return h; }
    if (upper(n0) == "SND:" || upper(n0) == "TTY:A" || upper(n0) == "PAR:A") return -4;
    string n = path(n0); const int how = mode & 15;
    if (how == 4) { for (int i = 0; i < 1000; i++) { char b[16]; snprintf(b, sizeof b, "temp%03d", i); n = n.substr(0, n.rfind('\\') + 1) + b; if (!exists(n)) break; } if (unique) *unique = n; }
    Open f; f.path = n; f.words = mode & 0x20; f.changes = (mode & 0x100) || how; const int is = how == 4 ? 0 : exists(n);
    if (is == 2) return -39;
    if (how == 1 && is) return -32;
    if ((how == 0 || how == 3) && !is) return -33;
    if (how == 0 || how == 3) { if (!host.read(card(n), f.d)) return -35; } else { const size_t k = n.rfind('\\'); if (k > 2 && exists(n.substr(0, k)) != 2) return -42; if (!host.write(card(n), "")) return -34; }
    if (how == 3) f.at = f.d.size();
    int h = 1; while (files.count(h)) h++;
    if (h > 32) return -117;
    files[h] = std::move(f); return h;
}
int Machine::io(int h, int fn, uint32_t stat, uint32_t a, uint32_t b) {
    if (h == -2) {
        if (fn == 1) { wr2(stat, PENDING); asked.push_back({KEYS, stat, b ? b : a, 0, h}); return 0; }          // a key
        if (fn == 8) { wr2(a, 0); wr2(a + 2, 0); wr2(a + 4, con.w); wr2(a + 6, con.h); wr2(a + 8, con.cx); wr2(a + 10, con.cy); }
        else if (fn == 12) { wr2(a, 1); wr2(a + 2, 0); wr2(a + 4, con.ch); wr2(a + 6, con.cw); } else if (fn != 7 && fn != 10) return -4;
        wr2(stat, 0); signals++; return 0;
    }
    auto i = files.find(h); if (i == files.end()) return -2;
    if (!i->second.timer) return -4;
    const uint32_t now = host.ms(); uint32_t due;
    if (fn == 1) due = now + uint32_t(rd4(a)) * 100; else if (fn == 2) due = now + uint32_t(std::max<int64_t>(int64_t(uint32_t(rd4(a))) - secondsOf(host.now()), 0)) * 1000; else return -4;
    wr2(stat, PENDING); asked.push_back({TIMER, stat, 0, due, h}); return 0;
}

// ---- databases
void Machine::openBase(int op) {
    const int letter = b1(); std::vector<View::Var> vars;
    for (int t; (t = b1()) != 255 && !err;) { View::Var v; v.type = t & 3; v.field = 0; v.name = codeS(); vars.push_back(std::move(v)); }
    const string q = popS(); Spec z; if (err) return;
    if (letter > 25) { fail(-2); return; }
    if (views[letter]) { fail(-101); return; }
    if (!spec(q, z)) { fail(-77); return; }
    const string p = path(z.file); auto v = std::make_unique<View>(); v->table = z.table; v->vars = std::move(vars); v->onlyRead = op == O_OpenR;
    for (auto& o : views) if (o && upper(o->file->path) == upper(p)) v->file = o->file;
    if (!v->file) {
        v->file = std::make_shared<File>(); v->file->path = p; string d; const int is = exists(p);
        if (is == 2) { fail(-39); return; }
        if (!is && op != O_Create) { fail(-33); return; }
        if (is) { if (!host.read(card(p), d)) { fail(-35); return; } if (!v->file->read(d)) { fail(-109); return; } }
    }
    if (op == O_Create) {
        if (v->file->find(z.table)) { fail(-32); return; }
        Table t; t.name = z.table; for (size_t k = 0; k < v->vars.size(); k++) t.fields.push_back({z.some && k < z.fields.size() ? z.fields[k] : v->vars[k].name, v->vars[k].type}); v->file->tables.push_back(std::move(t)); v->file->changed = true; z.where.clear();
    } else if (!v->file->find(z.table)) { fail(-33); return; }
    if (int e = v->choose(z)) { fail(e); return; }
    if (op == O_Create) { keep(*v); if (err) return; }
    views[letter] = std::move(v); base = letter;
}
void Machine::keep(View& v) {
    if (!v.file->changed || v.trying) return;
    const string p = card(v.file->path);
    if (v.file->foreign) { host.rename(p, p + ".old"); v.file->foreign = false; }          // the Psion's own sort, which this isn't: what was there is kept
    if (!host.write(p, v.file->whole())) { fail(-34); return; }
    v.file->changed = false;
}

// ---- dialogs and menus
void Machine::item() {
    const int k = b1(); const int extra = k == 0 ? b1() : k == 10 ? b1() : 0;
    if (!box_) { fail(-85); return; }
    Dialog::Item i; auto var = [&](int type) { const V v = popV(); i.at = uint32_t(v.i); i.room = uint32_t(v.more); if (type == 3) { if (ok(i.at, 1)) i.text.assign(reinterpret_cast<char*>(&m[i.at + 1]), m[i.at]); } else i.n = type == 2 ? rd8(i.at) : type ? rd4(i.at) : rd2(i.at); };
    switch (k) {
    case 0: if (extra) i.flags = pop2(); i.text = popS(); i.prompt = popS(); if (i.prompt.empty() && i.text.empty() && i.flags & 0x800) i.kind = Dialog::LINE; break;
    case 1: {
        const string l = popS(); i.kind = Dialog::CHOICE; i.prompt = popS(); var(0);
        std::vector<string> n; for (size_t b = 0; b <= l.size();) { size_t e = l.find(',', b); if (e == l.npos) e = l.size(); if (e > b) n.push_back(l.substr(b, e - b)); b = e + 1; }
        bool more = false; if (!n.empty() && n.back() == "...") { n.pop_back(); more = true; }
        if (!box_->items.empty() && box_->items.back().going && box_->items.back().at == i.at) { auto& o = box_->items.back(); for (auto& x : n) o.names.push_back(x); o.going = more; return; }
        i.names = n; i.going = more; break; }
    case 2: i.kind = Dialog::LONG; i.top = pop(); i.least = pop(); i.prompt = popS(); var(1); break;
    case 3: i.kind = Dialog::FLOAT; i.top = popF(); i.least = popF(); i.prompt = popS(); var(2); break;
    case 4: i.kind = Dialog::TIME; i.top = pop(); i.least = pop(); i.flags = pop2(); i.prompt = popS(); var(1); break;
    case 5: i.kind = Dialog::DATE; i.top = pop(); i.least = pop(); i.prompt = popS(); var(1); break;
    case 6: case 7: i.kind = Dialog::EDIT; if (k == 7) i.lines = pop2(); i.prompt = popS(); var(3); i.most = int(i.room); break;
    case 8: i.kind = Dialog::SECRET; i.prompt = popS(); var(3); i.text.clear(); i.most = int(i.room); break;
    case 9: pop(); pop(); pop(); i.kind = Dialog::FILE; i.flags = pop2(); { const string p = popS(); const size_t c_ = p.find(','); i.prompt = p.substr(0, c_); } var(3); i.most = 255; if (!i.text.empty()) i.text = path(i.text); break;
    case 10: { std::vector<std::pair<string, int>> b; for (int n = extra; n--;) { const int q = pop2(); b.insert(b.begin(), {popS(), q}); } box_->buttons = b; return; }
    case 11: box_->y = pop2(); box_->x = pop2(); return;
    default: fail(-96); return;
    }
    if (i.top < i.least) fail(-2);
    box_->items.push_back(std::move(i));
}

// ---- drawing
int Machine::loadBit(const string& n0, int n, bool mask) {
    string d; string p = there(n0);
    if (!host.read(p, d) && !host.read(p + ".mbm", d)) { fail(-33); return 0; }
    Bits b; if (!picture(d, n, b, mask)) { fail(d.size() < 20 || u4(d, 0) != 0x10000037 ? -109 : -33); return 0; }
    const int id = g.make(b.w, b.h, false); if (id < 0) { fail(id); return 0; }
    g.d[id]->b = std::move(b); return id;
}

void Machine::step() {
    const int op0 = b1(); int op = op0;
    if (op0 == O_NextOpcodeTable) op = 256 + b1();
    if (err) return;
    if (op < 0x20) {
        const int type = op & 3; uint32_t a; int most = 0; const int at = b2(); if (err) return;
        a = op & 8 ? indirect(at) : frames.back().at + uint32_t(at);
        if (type == 3 && ok(a - 1, 1)) most = m[a - 1];
        if (op & 16) { const int k = pop2(), n = uint16_t(rd2(a - (type == 3 ? 3 : 2))); if (k < 1 || k > n) { fail(-111); return; } a += uint32_t(k - 1) * uint32_t(type == 3 ? most + 1 : type == 2 ? 8 : type ? 4 : 2); }
        if (op & 4) ref(a, most); else fetch(a, type);
        return;
    }
    const int type = op & 3; Drawable& w = g.cur();
    switch (op) {
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: {
        const int l = b1(); const string n = popS(); View* v = l < 26 ? views[l].get() : nullptr; if (!v) { fail(-102); return; }
        View::Var* q = v->var(n); if (!q || q->type != type) { fail(q ? -110 : -100); return; }
        if (op & 4) push(int32_t(FIELD | uint32_t(l) << 16 | uint32_t(q - v->vars.data()))); else if (type == 3) pushS(q->now.s); else if (type == 2) pushF(q->now.n); else push(int32_t(q->now.n));
        break; }
    case O_ConstantInt: push(int16_t(b2())); break;
    case O_ConstantLong: { const uint32_t v = uint32_t(b2()); push(int32_t(v | uint32_t(b2()) << 16)); break; }
    case O_ConstantFloat: { if (ip + 8 > size) { fail(-96); break; } double d; memcpy(&d, c + ip, 8); ip += 8; pushF(d); break; }
    case O_ConstantString: { const int n = b1(); if (ip + uint32_t(n) > size) { fail(-96); break; } pushS(reinterpret_cast<const char*>(c + ip), size_t(n)); ip += uint32_t(n); break; }
    case O_StackByteAsWord: case O_StackByteAsLong: push(int8_t(b1())); break;
    case O_StackWordAsLong: push(int16_t(b2())); break;
    case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35: case 0x36: case 0x37: case 0x38: case 0x39: case 0x3A: case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F:
    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: {
        int k; if (type == 3) { const string b = popS(), a = popS(); k = a.compare(b); } else if (type == 2) { const double b = popF(), a = popF(); k = a < b ? -1 : a > b; } else { const int32_t b = pop(), a = pop(); k = a < b ? -1 : a > b; }
        bool v = false; switch ((op - 0x30) >> 2) { case 0: v = k < 0; break; case 1: v = k <= 0; break; case 2: v = k > 0; break; case 3: v = k >= 0; break; case 4: v = !k; break; default: v = k; } push(v ? -1 : 0); break; }
    case O_AddString: { if (sp < 2) { fail(-10); break; } const size_t b = size_t(s[size_t(sp - 1)].i), a = size_t(s[size_t(sp - 2)].i), n = uint8_t(text[a]), k = uint8_t(text[b]); if (n + k > 255) { fail(-112); break; } memmove(&text[a + 1 + n], &text[b + 1], k); text[a] = char(n + k); tp = int(a + 1 + n + k); sp--; break; }
    case O_AddInt: case O_SubtractInt: case O_MultiplyInt: { const int b = pop(), a = pop(), v = op == O_AddInt ? a + b : op == O_SubtractInt ? a - b : a * b; if (v != int16_t(v)) fail(-6); push(int16_t(v)); break; }
    case O_AddLong: case O_SubtractLong: case O_MultiplyLong: { const int64_t b = pop(), a = pop(), v = op == O_AddLong ? a + b : op == O_SubtractLong ? a - b : a * b; if (v != int32_t(v)) fail(-6); push(int32_t(v)); break; }
    case O_AddFloat: { const double b = popF(); pushF(popF() + b); break; }
    case O_SubtractFloat: { const double b = popF(); pushF(popF() - b); break; }
    case O_MultiplyFloat: { const double b = popF(), v = popF() * b; if (std::isinf(v)) fail(-6); pushF(v); break; }
    case O_DivideInt: case O_DivideLong: { const int64_t b = pop(), a = pop(); if (!b) { fail(-8); break; } const int64_t v = a / b; if (op == O_DivideInt ? v != int16_t(v) : v != int32_t(v)) fail(-6); push(int32_t(v)); break; }
    case O_DivideFloat: { const double b = popF(), a = popF(); if (b == 0) { fail(-8); break; } pushF(a / b); break; }
    case O_PowerOfInt: case O_PowerOfLong: { const int32_t b = pop(), a = pop(); if (b <= 0 && !a) { fail(-2); break; } const double v = std::trunc(std::pow(double(a), double(b))); if (std::fabs(v) > (op == O_PowerOfInt ? 32767 : 2147483647.0)) { fail(-6); break; } push(int32_t(v)); break; }
    case O_PowerOfFloat: { const double b = popF(), a = popF(); if ((a == 0 && b <= 0) || (a < 0 && b != std::floor(b))) { fail(-2); break; } const double v = std::pow(a, b); if (std::isinf(v)) fail(-6); pushF(v); break; }
    case O_AndInt: case O_AndLong: { const int32_t b = pop(); push(pop() & b); break; }
    case O_OrInt: case O_OrLong: { const int32_t b = pop(); push(pop() | b); break; }
    case O_AndFloat: { const double b = popF(), a = popF(); push(a != 0 && b != 0 ? -1 : 0); break; }
    case O_OrFloat: { const double b = popF(), a = popF(); push(a != 0 || b != 0 ? -1 : 0); break; }
    case O_NotInt: case O_NotLong: push(~pop()); break;
    case O_NotFloat: push(popF() == 0 ? -1 : 0); break;
    case O_UnaryMinusInt: { const int v = -pop(); if (v != int16_t(v)) fail(-6); push(v); break; }
    case O_UnaryMinusLong: { const int32_t v = pop(); if (v == INT32_MIN) fail(-6); else push(-v); break; }
    case O_UnaryMinusFloat: pushF(-popF()); break;
    case O_PercentLessThan: { const double b = popF(), a = popF(); pushF(a - a / (1 + b / 100)); break; }
    case O_PercentGreaterThan: { const double b = popF(), a = popF(); pushF(a / (1 + b / 100)); break; }
    case O_PercentAdd: { const double b = popF(), a = popF(); pushF(a + b / 100 * a); break; }
    case O_PercentSubtract: { const double b = popF(), a = popF(); pushF(a - b / 100 * a); break; }
    case O_PercentMultiply: { const double b = popF(), a = popF(); pushF(a * b / 100); break; }
    case O_PercentDivide: { const double b = popF(), a = popF(); if (b == 0) { fail(-8); break; } pushF(a / (b / 100)); break; }
    case O_RunProcedure: {
        const uint32_t k = uint32_t(b2()); Sub* q = nullptr; for (Sub& x : frames.back().p->subs) if (x.at == k) { q = &x; break; }
        if (!q) { fail(-96); break; }
        if (q->when != generation) { q->to = findProc(q->name); q->when = generation; }
        call(q->to, q->count); break; }
    case O_CallProcByStringExpr: {
        const int n = b1(), t = b1(), k = sp - n * 2 - 1; if (k < 0) { fail(-10); break; }
        const int at = s[size_t(k)].i; string name = upper(string(&text[size_t(at) + 1], uint8_t(text[size_t(at)]))); if (!name.empty() && !strchr("%&$", name.back()) && t) name += char(t);
        call(findProc(name), n); if (!err) { sp--; tp = at; frames.back().sp = sp; frames.back().tp = tp; } break; }
    case O_CallFunction: function(b1()); break;
    case O_BranchIfFalse: { const uint32_t at = ip - 1; const int r = int16_t(b2()); if (!pop()) ip = at + uint32_t(r); break; }
    case O_GoTo: { const uint32_t at = ip - 1; ip = at + uint32_t(int16_t(b2())); break; }
    case O_Vector: { const uint32_t at = ip - 1; const int n = b2(), k = pop2(); if (k < 1 || k > n) ip += uint32_t(n) * 2; else { ip += uint32_t(k - 1) * 2; ip = at + uint32_t(int16_t(b2())); } break; }
    case O_OnErr: { const uint32_t at = ip - 1; const int r = int16_t(b2()); frames.back().trap = r ? int(at) + r : -1; break; }
    case O_Statement16: b2(); break;
    case O_Statement32: b2(); b2(); break;
    case O_ZeroReturnInt: case O_ZeroReturnLong: push(0); leave(0); break;
    case O_ZeroReturnFloat: pushF(0); leave(2); break;
    case O_NullReturnString: pushS(""); leave(3); break;
    case O_Return: { const string& n = frames.back().p->name; leave(!n.empty() && n.back() == '$' ? 3 : 0); break; }
    case O_LongToInt: { const int32_t v = pop(); if (v != int16_t(v)) fail(-6); push(int16_t(v)); break; }
    case O_LongToUInt: push(int16_t(pop())); break;
    case O_IntToLong: break;
    case O_IntToFloat: case O_LongToFloat: pushF(pop()); break;
    case O_FloatToInt: case O_FloatToUInt: { const double v = std::trunc(popF()); if (!(v >= -32768 && v <= (op == O_FloatToInt ? 32767 : 65535))) { fail(-6); break; } push(int16_t(int32_t(v))); break; }
    case O_FloatToLong: { const double v = std::trunc(popF()); if (!(v >= -2147483648.0 && v <= 2147483647.0)) { fail(-6); break; } push(int32_t(v)); break; }
    case O_DropInt: case O_DropLong: case O_DropFloat: popV(); break;
    case O_DropString: popS(); break;
    case O_AssignInt: case O_AssignLong: case O_AssignFloat: case O_AssignString: {
        if (sp < 2) { fail(-10); break; }
        const V to = s[size_t(sp - 2)]; store(to, type); pop(); break; }
    case O_PrintInt: case O_PrintLong: print(std::to_string(pop())); break;
    case O_PrintFloat: print(number(popF())); break;
    case O_PrintString: { string x = popS(); for (char& q : x) if (q == 6 || q == 7) q = '\n'; print(x); break; }
    case O_PrintSpace: print(" "); break;
    case O_PrintCarriageReturn: print("\n"); break;
    case O_LPrintInt: case O_LPrintLong: case O_LPrintFloat: case O_LPrintString: case O_LPrintSpace: case O_LPrintCarriageReturn: {
        const string x = op == O_LPrintString ? popS() : op == O_LPrintFloat ? number(popF()) : op == O_LPrintSpace ? " " : op == O_LPrintCarriageReturn ? "\r\n" : std::to_string(pop());
        auto f = files.find(printer); if (!printer || f == files.end()) { fail(-102); break; } f->second.d += x; f->second.dirty = true; break; }
    case O_LOpen: { const string n = popS(); if (printer) { fail(-113); break; } const int h = openFile(n, 0x102, nullptr); if (h < 0) fail(h == -4 ? -41 : h); else printer = h; break; }
    case O_LClose: if (printer) { auto& f = files[printer]; if (!host.write(card(f.path), f.d)) fail(-34); files.erase(printer); printer = 0; } break;
    case O_InputInt: case O_InputLong: case O_InputFloat: case O_InputString: input(type, false); break;
    case O_Edit: input(3, true); break;
    case O_PokeW: { const int v = pop(); wr2(uint32_t(pop()), v); break; }
    case O_PokeL: { const int v = pop(); wr4(uint32_t(pop()), v); break; }
    case O_PokeB: { const int v = pop(); const uint32_t a = uint32_t(pop()); if (ok(a, 1)) m[a] = uint8_t(v); break; }
    case O_PokeD: { const double v = popF(); wr8(uint32_t(pop()), v); break; }
    case O_PokeStr: { const string v = popS(); const uint32_t a = uint32_t(pop()); if (ok(a, uint32_t(v.size()) + 1)) { m[a] = uint8_t(v.size()); memcpy(&m[a + 1], v.data(), v.size()); } break; }
    case O_FreeAlloc: if (const uint32_t a = uint32_t(pop())) alloc(a, 0); break;

    case O_At: { const int y = pop2(), x = pop2(); if (x < 1 || y < 1 || x > con.w || y > con.h) { fail(-2); break; } con.cx = x - 1; con.cy = y - 1; if (con.cursor) showCursor(true); break; }
    case O_Cls: { const int was = g.now; g.now = 1; g.box(con.x, con.y, con.w * con.cw, con.h * con.ch, 0, 0); g.now = was; con.cx = con.cy = 0; if (con.cursor) showCursor(true); break; }
    case O_Screen2: case O_Screen4: {
        int x = 0, y = 0; if (op == O_Screen4) { y = pop2(); x = pop2(); } const int h = pop2(), wd = pop2(), W_ = g.d[1]->b.w / con.cw, H_ = g.d[1]->b.h / con.ch;
        if (!x && !y) { x = (W_ - wd) / 2 + 1; y = (H_ - h) / 2 + 1; }
        if (x < 1 || y < 1 || wd < 1 || h < 1 || x - 1 + wd > W_ || y - 1 + h > H_) { fail(-2); break; }
        con.w = wd; con.h = h; con.x = g.d[1]->b.w % con.cw / 2 + (x - 1) * con.cw; con.y = g.d[1]->b.h % con.ch / 2 + (y - 1) * con.ch; con.cx = std::min(con.cx, wd - 1); con.cy = std::min(con.cy, h - 1); break; }
    case O_Font: { const int st = pop2(); setFont(uint32_t(pop()), st); break; }
    case O_Style: con.style = pop2(); break;
    case O_ScreenInfo: { const uint32_t a = uint32_t(pop()); const int v[10] = {con.x, con.y, con.w, con.h, 1, 0, con.cw, con.ch, int(con.font & 0xFFFF), int(con.font >> 16)}; for (uint32_t i = 0; i < 10; i++) wr2(a + i * 2, v[i]); break; }
    case O_Beep: { const int p = pop2(), t = pop2(); if (t < 0 || p < 0) { fail(-2); break; } flush(); host.beep(512000 / (p + 1), t * 1000 / 32); break; }
    case O_Pause: {
        const int t = pop2(); flush();
        if (!t) { Input in; while (!take(in, true)) { if (!pump(-1)) return; flush(); } inputs.insert(inputs.begin(), in); }
        else for (const uint32_t end = host.ms() + uint32_t(abs(t)) * 50; int32_t(end - host.ms()) > 0;) { if (!pump(int(end - host.ms()))) return; flush(); if (t < 0) { bool k = false; for (Input& i : inputs) k |= i.kind == Input::KEY; if (k) break; } }
        break; }
    case O_Escape: b1(); break;
    case O_Lock: b1(); break;
    case O_Off: case O_OffFor: if (op == O_OffFor) pop(); flush(); host.off(); break;
    case O_Randomize: seed = uint32_t(pop()) * 2654435761u + 1; break;
    case O_Raise: { const int e = pop2(); if (e) fail(e); else last = 0; break; }
    case O_Stop: over = true; break;
    case O_Trap: trap = true; return;

    case O_Cursor: {
        const int q = b1(); if (q < 2) { con.cursor = q; showCursor(q); break; }
        if (q == 4) pop();
        int up, l; g.sizes(w.font, w.style, up, l); int wd = 2, h = l, a = up; if (q > 2) { h = pop2(); wd = pop2(); a = pop2(); }
        const Drawable* d = drawable(pop2()); if (!d) break; if (!d->window) { fail(-119); break; } for (int i = 1; i <= Drawings::MOST; i++) if (g.at(i) == d) g.moveCursor(i, d->px, d->py - a, wd, h); break; }

    // ---- databases
    case O_Create: case O_Open: case O_OpenR: openBase(op); break;
    case O_Close: { View* v = view(); if (!v) break; keep(*v); views[base].reset(); for (int k = 0; k < 26; k++) if (views[k]) { base = k; break; } break; }
    case O_Use: { const int k = b1(); if (k > 25 || !views[k]) { fail(-102); break; } base = k; break; }
    case O_First: if (View* v = view()) v->go(1); break;
    case O_Last: if (View* v = view()) v->go(int(v->rows.size())); break;
    case O_Next: if (View* v = view()) v->go(v->pos + 1); break;
    case O_Back: if (View* v = view()) v->go(v->pos - 1); break;
    case O_Position: case O_GotoMark: { const int32_t p = pop(); if (View* v = view()) v->go(op == O_Position ? int(uint16_t(p)) : p); break; }
    case O_KillMark: pop(); break;
    case O_Append: case O_Update: if (View* v = view()) { if (int e = v->add(op == O_Update)) fail(e); else keep(*v); } break;
    case O_Erase: if (View* v = view()) { if (int e = v->erase()) fail(e); else keep(*v); } break;
    case O_Modify: if (View* v = view()) { if (v->state != View::LOOKING) fail(-125); else v->state = View::MODIFYING; } break;
    case O_Insert: if (View* v = view()) { if (v->state != View::LOOKING) { fail(-125); break; } v->state = View::INSERTING; for (auto& q : v->vars) q.now = {}; } break;
    case O_Cancel: if (View* v = view()) v->go(v->pos); break;
    case O_Put: if (View* v = view()) { if (int e = v->put()) fail(e); else keep(*v); } break;
    case O_BeginTrans: if (View* v = view()) { if (v->trying) { fail(-126); break; } v->trying = true; v->before = v->t().records; v->rowsBefore = v->rows; } break;
    case O_CommitTrans: case O_Rollback: if (View* v = view()) { if (!v->trying) { fail(-2); break; } v->trying = false; if (op == O_Rollback) { v->t().records = v->before; v->rows = v->rowsBefore; v->go(v->pos); } v->before.clear(); v->rowsBefore.clear(); keep(*v); } break;
    case O_DeleteTable: { const string t = popS(), p = path(popS()); string d; File f; f.path = p; if (!host.read(card(p), d)) { fail(-33); break; } if (!f.read(d)) { fail(-109); break; } Table* q = f.find(t); if (!q) { fail(-33); break; } f.tables.erase(f.tables.begin() + (q - f.tables.data())); if (!host.write(card(p), f.whole())) fail(-34); break; }
    case O_Compact: popS(); break;

    // ---- files
    case O_Copy: {
        string to = path(popS()); const string from = path(popS()); string d; if (err) break;
        const size_t k = from.rfind('\\'); const string pat = from.substr(k + 1);
        if (pat.find_first_of("*?") != pat.npos) { std::vector<Found> l; if (!host.list(card(from.substr(0, k)), l)) { fail(-42); break; } if (to.back() != '\\') to += '\\'; bool any = false; for (Found& f : l) if (!f.folder && like(psion(f.name), pat)) { any = true; if (!host.read(card(from.substr(0, k + 1) + psion(f.name)), d) || !host.write(card(to + psion(f.name)), d)) { fail(-34); break; } } if (!any) fail(-33); break; }
        if (to.back() == '\\' || exists(to) == 2) { if (to.back() != '\\') to += '\\'; to += pat; }
        if (!host.read(card(from), d)) fail(-33); else if (!host.write(card(to), d)) fail(-34);
        break; }
    case O_Delete: {
        const string p = path(popS()); const size_t k = p.rfind('\\'); const string pat = p.substr(k + 1); if (pat.empty()) { fail(-38); break; }
        for (auto& f : files) if (upper(f.second.path) == upper(p)) fail(-9);
        if (err) break;
        if (pat.find_first_of("*?") != pat.npos) { std::vector<Found> l; host.list(card(p.substr(0, k)), l); bool any = false; for (Found& f : l) if (!f.folder && like(psion(f.name), pat)) any |= host.remove(card(p.substr(0, k + 1) + psion(f.name))); if (!any) fail(-33); break; }
        const int is = exists(p); if (is != 1) fail(is ? -39 : -33); else if (!host.remove(card(p))) fail(-39); break; }
    case O_Rename: { const string to = path(popS()), from = path(popS()); if (!exists(from)) fail(-33); else if (exists(to)) fail(-32); else if (!host.rename(card(from), card(to))) fail(-34); break; }
    case O_MkDir: { string p = path(popS()); while (p.size() > 3 && p.back() == '\\') p.pop_back(); if (exists(p)) { fail(-32); break; } const string f = card(p); for (size_t i = 0; (i = f.find('/', i)) != f.npos; i++) host.folder(f.substr(0, i), true); if (!host.folder(f, true)) fail(-34); break; }
    case O_RmDir: { const string p = path(popS()); if (exists(p) != 2) fail(-42); else if (!host.folder(card(p), false)) fail(-9); break; }
    case O_SetPath: { const string p = path(popS()); folder = p.substr(0, p.rfind('\\') + 1); break; }
    case O_LoadM: { const string n = popS(), p = module(n); string d; if (upper(p.substr(0, 2)) == "Z:") { if (!part(upper(p.substr(p.rfind('\\') + 1, p.rfind('.') - p.rfind('\\') - 1)), d)) { fail(-106); break; } } else if (!host.read(card(p), d)) { string q = upper(p.substr(p.rfind('\\') + 1)); if (!part(q.substr(0, q.rfind('.')), d)) { fail(-106); break; } } Module* q; if (int e = load(p, d, q)) fail(e); break; }
    case O_UnLoadM: { const string p = upper(module(popS())); bool found = false; for (size_t i = 1; i < modules.size(); i++) if (upper(modules[i]->path) == p) { found = true; bool going = false; for (auto& f : frames) going |= f.p->in == modules[i].get(); if (going) fail(-9); else { modules.erase(modules.begin() + long(i)); generation++; } break; } if (!found) fail(-108); break; }
    case O_IoSignal: signals++; break;
    case O_IoYield: if (pump(0)) flush(); break;
    case O_IoWaitStat: case O_IoWaitStat32: waitStat(uint32_t(pop())); break;
    case O_GetEvent32: event(uint32_t(pop())); break;
    case O_GetEventA32: { const uint32_t a = uint32_t(pop()), st = uint32_t(pop()); for (size_t i = 0; i < asked.size(); i++) if (asked[i].what == EVENT) { done(asked[i], -48); asked.erase(asked.begin() + long(i--)); } wr2(st, PENDING); asked.push_back({EVENT, st, a, 0, 0}); flush(); serve(); break; }
    case O_GetEvent: { const uint32_t a = uint32_t(pop()); Input in; flush(); while (!take(in, false)) { if (!pump(-1)) return; flush(); } if (in.kind == Input::KEY) { wr2(a, small(in.key)); wr2(a + 2, in.mods | (in.again ? 256 : 0)); } else wr2(a, in.kind == Input::WOKE ? 0x403 : 0x408); break; }
    case O_PointerFilter: { const int mask = pop2(), f = pop2(); w.filter = (w.filter & ~mask) | (f & mask); break; }
    case O_SetFlags: case O_ClearFlags: pop(); break;
    case O_SetDoc: document = popS(); break;
    case O_SetHelp: case O_ShowHelp: case O_SetHelpUid: fail(-4); break;

    // ---- dates
    case O_SecsToDate: { uint32_t a[7]; for (int i = 7; i--;) a[i] = uint32_t(pop()); const Time t = timeOf(uint32_t(pop())); const int v[7] = {t.year, t.month, t.day, t.hour, t.minute, t.second, int(daysOf(t.year, t.month, t.day) - daysOf(t.year, 1, 1)) + 1}; for (int i = 0; i < 7; i++) wr2(a[i], v[i]); break; }
    case O_DaysToDate: { uint32_t a[3]; for (int i = 3; i--;) a[i] = uint32_t(pop()); int y, mo, d; dateOf(pop() - FROM1900, y, mo, d); wr2(a[0], y); wr2(a[1], mo); wr2(a[2], d); break; }

    // ---- menus and dialogs
    case O_mInit: cards.clear(); cascades.clear(); break;
    case O_mCard: case O_mCasc: { const int n = b1(); MenuItem k; for (int i = 0; i < n; i++) { MenuItem x; x.key = pop2(); x.text = popS(); if (!x.text.empty() && x.text.back() == '>') { for (MenuItem& q : cascades) if (q.text + ">" == x.text) x.more = q.more; if (!x.more.empty()) x.text.pop_back(); } k.more.insert(k.more.begin(), std::move(x)); } k.text = popS(); (op == O_mCard ? cards : cascades).push_back(std::move(k)); break; }
    case O_dInit: { const int n = b1(); box_ = std::make_unique<Dialog>(); if (n > 1) box_->flags = pop2(); if (n) box_->title = popS(); break; }
    case O_dItem: item(); break;
    case O_dEditCheckbox: { if (!box_) { fail(-85); break; } Dialog::Item i; i.kind = Dialog::CHECK; i.prompt = popS(); const V v = popV(); i.at = uint32_t(v.i); i.n = rd2(i.at); box_->items.push_back(std::move(i)); break; }
    case O_dEditMulti: { if (!box_) { fail(-85); break; } Dialog::Item i; i.kind = Dialog::MANY; i.most = pop(); i.lines = pop2(); pop(); i.prompt = popS(); i.at = uint32_t(pop()); const uint32_t n = uint32_t(rd4(i.at)); if (ok(i.at + 4, n)) i.text.assign(reinterpret_cast<char*>(&m[i.at + 4]), n); for (char& q : i.text) if (q == 6 || q == 7) q = '\n'; box_->items.push_back(std::move(i)); break; }
    case O_Busy: { const int n = b1(); int d = 0, at = 1; if (n > 2) d = pop2(); if (n > 1) at = pop2(); g.dirtyAll(); g.busy = n ? popS() : ""; g.busyAt = at; g.busyFrom = host.ms() + uint32_t(d) * 500; flush(); break; }
    case O_gIPrint: { const int n = b1(); g.messageAt = n ? pop2() : 3; g.dirtyAll(); g.message = popS(); g.messageUntil = host.ms() + 2000; flush(); break; }

    // ---- windows and drawing
    case O_gClose: { const int id = pop2(); if (id == 1) { fail(-2); break; } if (drawable(id)) g.close(id); break; }
    case O_gUse: { const int id = pop2(); if (drawable(id)) g.now = id; break; }
    case O_gSetWin: { const int n = b1(); int h = 0, wd = 0; if (n == 4) { h = pop2(); wd = pop2(); } const int y = pop2(), x = pop2(); if (!w.window) { fail(-119); break; } g.touchAll(g.now); w.x = x; w.y = y; if (n == 4 && (wd != w.b.w || h != w.b.h)) { Bits o; if (!o.make(wd, h)) { fail(-10); break; } std::swap(o, w.b); g.copy(o, 0, 0, o.w, o.h, 0, 0, 3); } g.touchAll(g.now); if (g.now == 1 && n == 4) { con.w = std::max(1, wd / con.cw); con.h = std::max(1, h / con.ch); con.x = wd % con.cw / 2; con.y = h % con.ch / 2; } break; }
    case O_gVisible: { const bool on = b1(); if (!w.window) { fail(-119); break; } w.visible = on; g.touchAll(g.now); break; }
    case O_gOrder: { const int p = pop2(), id = pop2(); if (const Drawable* d = drawable(id)) { if (!d->window) fail(-119); else g.toFront(id, p); } break; }
    case O_gFont: w.font = uint32_t(pop()); break;
    case O_gUnloadFont: pop(); break;
    case O_gGMode: w.gmode = pop2() & 3; break;
    case O_gTMode: w.tmode = pop2() & 3; break;
    case O_gStyle: w.style = pop2(); break;
    case O_gGrey: w.ink = pop2() == 1 ? 1 : 3; break;
    case O_gColor: { const int b = pop2() & 255, gr = pop2() & 255, r = pop2() & 255; w.ink = shade(r, gr, b); break; }
    case O_gColorBackground: { const int b = pop2() & 255, gr = pop2() & 255, r = pop2() & 255; w.paper = shade(r, gr, b); break; }
    case O_gSetPenWidth: w.pen = std::clamp(pop2(), 1, 64); break;
    case O_DefaultWin: pop(); break;
    case O_gCls: g.box(0, 0, w.b.w, w.b.h, 1, 0); w.px = w.py = 0; break;
    case O_gAt: w.py = pop2(); w.px = pop2(); break;
    case O_gMove: w.py += pop2(); w.px += pop2(); break;
    case O_gPrintWord: case O_gPrintLong: case O_gPrintDbl: case O_gPrintStr: case O_gPrintSpace: { const string x = op == O_gPrintStr ? popS() : op == O_gPrintDbl ? number(popF()) : op == O_gPrintSpace ? " " : std::to_string(pop()); int up, l; g.sizes(w.font, w.style, up, l); w.px += g.words(x, w.px, w.py - up, w.tmode, w.font, w.style, w.ink, w.paper); break; }
    case O_gPrintBoxText: {
        const int n = b1(); int margin = 0, below = 0, above = 0, align = 2; if (n > 4) margin = pop2(); if (n > 3) below = pop2(); if (n > 2) above = pop2(); if (n > 1) align = pop2(); const int wd = pop2(); const string x = popS();
        int up, l; g.sizes(w.font, w.style, up, l); const int t = g.width(x, w.font, w.style); g.box(w.px, w.py - up - above, wd, above + l + below, 1, 0);
        g.words(x, align == 1 ? w.px + wd - margin - t : align == 3 ? w.px + (wd - t) / 2 + margin : w.px + margin, w.py - up, 0, w.font, w.style, w.ink, w.paper); break; }
    case O_gXPrint: {
        const int how = pop2(); const string x = popS(); int up, l; g.sizes(w.font, w.style, up, l); const int t = g.width(x, w.font, w.style), y = w.py - up;
        if (how == 1 || how == 2) { g.box(w.px - 1, y - 1, t + 2, l + 2, 0, w.ink); g.words(x, w.px, y, 0, w.font, w.style, w.paper, w.ink); if (how == 2) for (int k = 0; k < 4; k++) w.b.set(k & 1 ? w.px + t : w.px - 1, k & 2 ? y + l : y - 1, w.paper); }
        else if (how == 3 || how == 4) { g.box(w.px, y, t, l, 0, w.ink); g.words(x, w.px, y, 0, w.font, w.style, w.paper, w.ink); if (how == 4) for (int k = 0; k < 4; k++) w.b.set(k & 1 ? w.px + t - 1 : w.px, k & 2 ? y + l - 1 : y, w.paper); }
        else { g.words(x, w.px, y, 3, w.font, w.style, w.ink, w.paper); if (how) g.box(w.px, w.py + (how == 5 ? 2 : 1), t, 1, 0, w.ink); } break; }
    case O_gLineBy: { const int dy = pop2(), dx = pop2(); g.line(w.px, w.py, w.px + dx, w.py + dy); w.px += dx; w.py += dy; break; }
    case O_gLineTo: { const int y = pop2(), x = pop2(); g.line(w.px, w.py, x, y); w.px = x; w.py = y; break; }
    case O_gBox: { const int h = pop2(), wd = pop2(); g.frame(w.px, w.py, wd, h); break; }
    case O_gCircle: { const bool f = b1() && pop2(); const int r = pop2(); g.ellipse(r, r, f); break; }
    case O_gEllipse: { const bool f = b1() && pop2(); const int ry = pop2(), rx = pop2(); g.ellipse(rx, ry, f); break; }
    case O_gPoly: { const uint32_t a = uint32_t(pop()); int x = rd2(a), y = rd2(a + 2); const int n = rd2(a + 4); for (int i = 0; i < n && !err; i++) { const int d = rd2(a + 6 + uint32_t(i) * 4), dy = rd2(a + 8 + uint32_t(i) * 4), dx = d >> 1; if (!(d & 1)) g.line(x, y, x + dx, y + dy); x += dx; y += dy; } w.px = x; w.py = y; break; }
    case O_gFill: { const int mode = pop2(), h = pop2(), wd = pop2(); g.box(w.px, w.py, wd, h, mode, w.ink); break; }
    case O_gInvert: { const int h = pop2(), wd = pop2(); w.b.invert(w.px + 1, w.py, wd - 2, 1); w.b.invert(w.px, w.py + 1, wd, h - 2); w.b.invert(w.px + 1, w.py + h - 1, wd - 2, 1); g.touch(w.px, w.py, wd, h); break; }
    case O_gPatt: { const int mode = pop2(), h = pop2(), wd = pop2(), id = pop2(); static const uint8_t DOTS[4] = {0x33, 0xCC, 0x33, 0xCC}; Bits dots; const Bits* f = nullptr; if (id == -1) { dots.make(4, 4); for (int i = 0; i < 4; i++) dots.d[size_t(i)] = DOTS[i]; f = &dots; } else if (const Drawable* d = drawable(id)) f = &d->b; if (!f || wd <= 0 || h <= 0) break;
        for (int y = 0; y < h && y < TALL * 2; y += f->h) { for (int x = 0; x < wd && x < WIDE * 2; x += f->w) g.copy(*f, 0, 0, std::min(f->w, wd - x), std::min(f->h, h - y), w.px + x, w.py + y, mode); }
        break; }
    case O_gCopy: { const int mode = pop2(), h = pop2(), wd = pop2(), y = pop2(), x = pop2(); if (const Drawable* d = drawable(pop2())) g.copy(d->b, x, y, wd, h, w.px, w.py, mode); break; }
    case O_gScroll: { const int n = b1(); int x = 0, y = 0, wd = w.b.w, h = w.b.h; if (n == 6) { h = pop2(); wd = pop2(); y = pop2(); x = pop2(); } const int dy = pop2(), dx = pop2(); g.scroll(dx, dy, x, y, wd, h); break; }
    case O_gUpdate: { const int k = b1(); if (k == 255) flush(); else { update = k; if (k) flush(); } break; }
    case O_gPeekLine: {
        const int mode = pop2(), n = pop2(); const uint32_t a = uint32_t(pop()); const int y = pop2(), x = pop2(), id = pop2(); Bits all; const Bits* f;
        if (!id) { flush(); all.make(WIDE, TALL); memcpy(all.d.data(), host.screen(), all.d.size()); f = &all; } else { const Drawable* d = drawable(id); if (!d) break; f = &d->b; }
        const int bits = mode < 1 ? 1 : mode == 1 ? 2 : 4; const uint32_t bytes = uint32_t((n * bits + 15) / 16 * 2); if (n < 1 || !ok(a, bytes)) break; memset(&m[a], 0, bytes);
        for (int i = 0; i < n; i++) { const int v = f->at(x + i, y), o = mode == -1 ? v == 3 : mode == 0 ? v < 3 : mode == 1 ? 3 - v : (3 - v) * 5; m[a + uint32_t(i * bits / 8)] |= uint8_t(o << (i * bits & 7)); } break; }
    case O_gSaveBit: { const int n = b1(); int h = w.b.h, wd = w.b.w; if (n) { h = pop2(); wd = pop2(); } string p = popS(); Bits o; if (!o.make(wd, h)) { fail(-10); break; } const int x = n ? w.px : 0, y = n ? w.py : 0; for (int j = 0; j < h; j++) for (int i = 0; i < wd; i++) if (const int v = w.b.at(x + i, y + j)) o.set(i, j, v); if (p.find('.', p.rfind('\\') == p.npos ? 0 : p.rfind('\\')) == p.npos) p += ".mbm"; if (!host.write(there(p), saved(o))) fail(-34); break; }
    case O_gBorder: case O_gXBorder: { const int n = b1(); int x = 0, y = 0, wd = w.b.w, h = w.b.h; if (n > (op == O_gBorder ? 1 : 2)) { h = pop2(); wd = pop2(); x = w.px; y = w.py; } const int f = pop2(), t = op == O_gXBorder ? pop2() : 0; g.border(t, f & ~0x400, x, y, wd, h); break; }
    case O_gButton: { const int n = b1(); int lay = 0, mask = 0, bmp = 0; if (n > 2) lay = pop2(); if (n > 1) mask = pop(); if (n) bmp = pop(); const int st = pop2(), h = pop2(), wd = pop2(); pop(); const string x = popS(); g.button(x, wd, h, st, bmp, mask, lay); break; }
    case O_gClock: { const int n = b1(); if (n > 5) pop(); if (n > 4) pop(); if (n > 3) popS(); if (n > 2) pop(); const int k = n > 1 ? pop2() : n ? 6 : 0; if (!w.window) { fail(-119); break; } w.clock = k; w.clockX = w.px; w.clockY = w.py; w.clockWas = -1; break; }
    case O_gInfo32: {
        const uint32_t a = uint32_t(pop()); int up, l; g.sizes(w.font, w.style, up, l); static const uint8_t G[4] = {255, 170, 85, 0};
        const int32_t v[36] = {0, 0, l, l - up, up, g.width("0", w.font, w.style), g.width("M", w.font, w.style), 17, int32_t(w.font), 0, 0, 0, 0, 0, 0, 0, 0, w.gmode, w.tmode, w.style, g.cursor.window != 0, g.cursor.window, g.cursor.w, g.cursor.h, 0, g.cursor.x, g.cursor.y, !w.window, 0, w.colours, G[w.ink], G[w.ink], G[w.ink], G[w.paper], G[w.paper], G[w.paper]};
        for (uint32_t i = 0; i < 36; i++) wr4(a + i * 4, v[i]);
        break; }
    case O_gColorInfo: { const uint32_t a = uint32_t(pop()); wr4(a, 2); wr4(a + 4, 0); wr4(a + 8, 4); break; }
    case O_CallOpxFunc: { const int k = b1(); opx(k, b2()); break; }
    default: fail(-4);
    }
    // TRAP is for one command, and if that's gone well there's no error.
    if (trap && !err && op != O_CallFunction && op >= 0x94 && op != O_CallProcByStringExpr) { trap = false; last = 0; }
    else if (trap && err && (op == O_CallFunction || op < 0x94)) trap = false;
}

void Machine::function(int f) {
    auto F1 = [&](double (*q)(double)) { const double v = q(popF()); if (std::isnan(v)) { fail(-2); return; } if (std::isinf(v)) { fail(-6); return; } pushF(v); };
    auto many = [&](std::vector<double>& v) { const int n = b1(); if (n) { v.resize(size_t(n)); for (int i = n; i--;) v[size_t(i)] = popF(); } else { const int k = pop2(); const uint32_t a = uint32_t(popV().i); if (k < 1) { fail(-2); return; } for (int i = 0; i < k && !err; i++) v.push_back(rd8(a + uint32_t(i) * 8)); } };
    Drawable& w = g.cur();
    switch (f) {
    case F_Addr: case F_SAddr: s[size_t(std::max(sp - 1, 0))].more = 0; break;
    case F_Asc: { const string x = popS(); push(x.empty() ? 0 : uint8_t(x[0])); break; }
    case F_Len: push(int(popS().size())); break;
    case F_Loc: case F_LocWithCase: { string b = popS(), a = popS(); if (f == F_Loc) { a = lower(a); b = lower(b); } const size_t k = a.find(b); push(k == a.npos ? 0 : int(k) + 1); break; }
    case F_ChrStr: { const char x = char(pop()); pushS(&x, 1); break; }
    case F_LeftStr: { const int n = pop2(); if (n < 0) { fail(-2); break; } pushSubstring(0, size_t(n)); break; }
    case F_RightStr: { const int n = pop2(); if (n < 0 || sp < 1) { fail(-2); break; } const size_t z = uint8_t(text[size_t(s[size_t(sp - 1)].i)]); pushSubstring(z - std::min(z, size_t(n)), size_t(n)); break; }
    case F_MidStr: { const int n = pop2(), at = pop2(); if (n < 0 || at < 1) { fail(-2); break; } pushSubstring(size_t(at - 1), size_t(n)); break; }
    case F_UpperStr: pushS(upper(popS())); break;
    case F_LowerStr: pushS(lower(popS())); break;
    case F_ReptStr: { const int n = pop2(); const string x = popS(); if (n < 0) { fail(-2); break; } if (x.size() * size_t(n) > 255) { fail(-112); break; } string o; for (int i = 0; i < n; i++) o += x; pushS(o); break; }
    case F_HexStr: { char b[12]; snprintf(b, sizeof b, "%X", unsigned(pop())); pushS(b); break; }
    case F_NumStr: { const int n = pop2(); pushS(fixed(popF(), 0, n, 'n')); break; }
    case F_GenStr: { const int n = pop2(); pushS(fixed(popF(), 0, n, 'g')); break; }
    case F_FixStr: { const int n = pop2(), p = pop2(); pushS(fixed(popF(), p, n, 'f')); break; }
    case F_SciStr: { const int n = pop2(), p = pop2(); pushS(fixed(popF(), p, n, 'e')); break; }
    case F_Val: { const string x = popS(); const size_t b = x.find_first_not_of(' '); if (b == x.npos) { fail(-2); break; } char* e; const double d = strtod(x.c_str() + b, &e); while (*e == ' ') e++; if (*e || x.find_first_of("xXnN") != x.npos) { fail(-2); break; } pushF(d); break; }
    case F_Eval: eval(); break;
    case F_Abs: pushF(std::fabs(popF())); break;
    case F_IAbs: { const int32_t v = pop(); if (v == INT32_MIN) fail(-6); else push(abs(v)); break; }
    case F_IntLong: { const double v = std::trunc(popF()); if (!(v >= -2147483648.0 && v <= 2147483647.0)) { fail(-6); break; } push(int32_t(v)); break; }
    case F_Intf: pushF(std::trunc(popF())); break;
    case F_Flt: pushF(pop()); break;
    case F_ACos: F1(std::acos); break; case F_ASin: F1(std::asin); break; case F_ATan: F1(std::atan); break; case F_Cos: F1(std::cos); break; case F_Sin: F1(std::sin); break; case F_Tan: F1(std::tan); break;
    case F_Exp: F1(std::exp); break; case F_Ln: case F_Log: { const double v = popF(); if (v <= 0) fail(-2); else pushF(f == F_Ln ? std::log(v) : std::log10(v)); break; } case F_Sqr: F1(std::sqrt); break;
    case F_Deg: pushF(popF() * 180 / M_PI); break; case F_Rad: pushF(popF() * M_PI / 180); break; case F_Pi: pushF(M_PI); break;
    case F_Rnd: { auto r = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; if (!seed) seed = 88172645; return seed; }; const double a = r(); pushF((a + r() / 4294967296.0) / 4294967296.0); break; }
    case F_Max: case F_Min: case F_Sum: case F_Mean: case F_Std: case F_Var: {
        std::vector<double> v; many(v); if (err || v.empty()) break; double t = 0, a = v[0], b = v[0]; for (double x : v) { t += x; a = std::max(a, x); b = std::min(b, x); } const double n = double(v.size());
        if (f == F_Max) pushF(a); else if (f == F_Min) pushF(b); else if (f == F_Sum) pushF(t); else if (f == F_Mean) pushF(t / n); else { double q = 0; for (double x : v) q += (x - t / n) * (x - t / n); q = n > 1 ? q / (n - 1) : 0; pushF(f == F_Var ? q : std::sqrt(q)); } break; }
    case F_Uadd: { const int b = pop(); push(int16_t(pop() + b)); break; } case F_Usub: { const int b = pop(); push(int16_t(pop() - b)); break; }
    case F_PeekB: { const uint32_t a = uint32_t(pop()); push(ok(a, 1) ? m[a] : 0); break; } case F_PeekW: push(rd2(uint32_t(pop()))); break; case F_PeekL: push(rd4(uint32_t(pop()))); break; case F_PeekF: pushF(rd8(uint32_t(pop()))); break; case F_PeekStr: fetch(uint32_t(pop()), 3); break;
    case F_Alloc: { const int32_t n = pop(); if (n < 0) fail(-2); else push(int32_t(alloc(0, uint32_t(std::max(int32_t(n), int32_t(1)))))); break; }
    case F_ReAlloc: { const uint32_t n = uint32_t(pop()), a = uint32_t(pop()); push(int32_t(alloc(a, n))); break; }
    case F_LenAlloc: { const uint32_t a = uint32_t(pop()); push(a > heap && a < m.size() ? int32_t(allocated(a)) : 0); break; }
    case F_AdjustAlloc: { const int32_t by = pop(); const uint32_t at = uint32_t(pop()), a = uint32_t(pop()); if (a <= heap || a >= m.size()) { fail(-2); break; } const uint32_t n = allocated(a); if (at > n || int64_t(n) + by < at) { fail(-2); break; }
        if (by < 0) { memmove(&m[a + at], &m[a + at - uint32_t(by)], n - at + uint32_t(by)); push(int32_t(a)); } else { const uint32_t q = alloc(a, n + uint32_t(by)); if (q) { memmove(&m[q + at + uint32_t(by)], &m[q + at], n - at); memset(&m[q + at], 0, uint32_t(by)); } push(int32_t(q)); } break; }
    case F_Space: push(int32_t(heap - top)); break; case F_Size: push(int(popS().size())); break;
    case F_Err: push(last); break; case F_ErrStr: pushS(string(meaning(pop2()))); break; case F_ErrxStr: pushS(lastWhere.substr(0, 255)); break;

    case F_Year: push(host.now().year); break; case F_Month: push(host.now().month); break; case F_Day: push(host.now().day); break; case F_Hour: push(host.now().hour); break; case F_Minute: push(host.now().minute); break; case F_Second: push(host.now().second); break;
    case F_DatimStr: { const Time t = host.now(); char b[40]; snprintf(b, sizeof b, "%s %02d %s %d %02d:%02d:%02d", DAYS_[t.weekday % 7], t.day, MONTHS_[(t.month + 11) % 12], t.year, t.hour, t.minute, t.second); pushS(b); break; }
    case F_DayNameStr: { const int d = pop2(); if (d < 1 || d > 7) fail(-2); else pushS(DAYS_[d - 1]); break; } case F_MonthStr: { const int d = pop2(); if (d < 1 || d > 12) fail(-2); else pushS(MONTHS_[d - 1]); break; }
    case F_Dow: case F_Week: case F_Days: { const int y = pop2(), mo = pop2(), d = pop2(); if (!dateOk(y, mo, d)) { fail(-2); break; } const int64_t n = daysOf(y, mo, d); push(f == F_Days ? int32_t(n + FROM1900) : f == F_Dow ? int32_t(((n + 3) % 7 + 7) % 7 + 1) : weekOf(y, mo, d)); break; }
    case F_DateToSecs: { Time t{}; t.second = pop2(); t.minute = pop2(); t.hour = pop2(); t.day = pop2(); t.month = pop2(); t.year = pop2(); if (!dateOk(t.year, t.month, t.day) || t.hour > 23 || t.minute > 59 || t.second > 59 || t.hour < 0 || t.minute < 0 || t.second < 0) { fail(-2); break; } push(int32_t(uint32_t(secondsOf(t)))); break; }

    case F_Get: push(key(true)); break; case F_Key: push(key(false)); break; case F_Kmod: push(mods); break; case F_TestEvent: if (!pump(0)) break; push(inputs.empty() ? 0 : -1); break;
    case F_GetStr: case F_KeyStr: { const int k = key(f == F_GetStr); const char x = char(k); pushS(&x, k ? 1 : 0); break; }
    case F_KeyA: { const uint32_t a = uint32_t(pop()), st = uint32_t(pop()); wr2(st, PENDING); asked.push_back({KEYS, st, a, 0, 0}); flush(); push(0); break; }
    case F_KeyC: case F_GetEventC: { const uint32_t st = uint32_t(pop()); for (size_t i = 0; i < asked.size(); i++) if (asked[i].stat == st) { wr2(st, -48); asked.erase(asked.begin() + long(i)); break; } push(0); break; }
    case F_IoWait: flush(); while (!signals && !err) { if (!pump(-1)) return; flush(); } if (signals) signals--; push(0); break;
    case F_IoOpen: case F_IoOpenUnique: { const int mode = pop2(); string n, u; uint32_t at = 0; if (f == F_IoOpen) n = popS(); else { at = uint32_t(pop()); if (at && ok(at, 1)) n.assign(reinterpret_cast<char*>(&m[at + 1]), m[at]); } const uint32_t h = uint32_t(pop()); if (err) break; const int r = openFile(n, mode, &u); wr2(h, r > 0 ? r : -1); if (r > 0 && at && !u.empty()) { m[at] = uint8_t(u.size()); memcpy(&m[at + 1], u.data(), u.size()); } push(r > 0 ? 0 : r); break; }
    case F_IoClose: { const int h = pop2(); auto i = files.find(h); if (i == files.end()) { push(-2); break; } int e = 0; if (i->second.dirty && !host.write(card(i->second.path), i->second.d)) e = -34; for (size_t k = 0; k < asked.size(); k++) if (asked[k].handle == h && asked[k].what == TIMER) { done(asked[k], -48); asked.erase(asked.begin() + long(k--)); } files.erase(i); push(e); break; }
    case F_IoRead: {
        const int n = uint16_t(pop()); const uint32_t a = uint32_t(pop()); auto i = files.find(pop2()); if (i == files.end() || i->second.timer) { push(-2); break; } Open& o = i->second; if (o.at >= o.d.size()) { push(-36); break; }
        if (!o.words) { const size_t k = std::min(size_t(n), o.d.size() - o.at); if (ok(a, uint32_t(k))) memcpy(&m[a], &o.d[o.at], k); o.at += k; push(int32_t(k)); break; }
        size_t e = o.d.find_first_of("\r\n", o.at); if (e == o.d.npos) e = o.d.size(); size_t next = e; if (next < o.d.size()) next += o.d[next] == '\r' && next + 1 < o.d.size() && o.d[next + 1] == '\n' ? 2 : 1;
        const size_t k = std::min(e - o.at, size_t(n)); if (ok(a, uint32_t(k))) memcpy(&m[a], &o.d[o.at], k); const bool cut = k < e - o.at; o.at = next; push(cut ? -43 : int32_t(k)); break; }
    case F_IoWrite: { const int n = uint16_t(pop()); const uint32_t a = uint32_t(pop()); auto i = files.find(pop2()); if (i == files.end() || i->second.timer) { push(-2); break; } Open& o = i->second; if (!o.changes) { push(-39); break; } if (!ok(a, uint32_t(n))) break; string x(reinterpret_cast<char*>(&m[a]), size_t(n)); if (o.words) x += "\r\n"; if (o.d.size() + x.size() > 1000000) { push(-37); break; } if (o.at > o.d.size()) o.d.resize(o.at); o.d.replace(o.at, x.size(), x); o.at += x.size(); o.dirty = true; push(0); break; }
    case F_IoSeek: { const uint32_t a = uint32_t(pop()); const int mode = pop2(); auto i = files.find(pop2()); if (i == files.end() || i->second.timer) { push(-2); break; } Open& o = i->second; const int64_t v = rd4(a), at = mode == 1 ? v : mode == 2 ? int64_t(o.d.size()) + v : mode == 3 ? int64_t(o.at) + v : 0; if (at < 0) { push(-2); break; } o.at = size_t(at); wr4(a, int32_t(at)); push(0); break; }
    case F_Ioa: case F_Ioc: { const int n = f == F_Ioc ? b1() : 5; uint32_t b = 0, a = 0; if (n > 4) b = uint32_t(pop()); if (n > 3) a = uint32_t(pop()); const uint32_t st = uint32_t(pop()); const int fn = pop2(), h = pop2(), e = io(h, fn, st, a, b); if (f == F_Ioc) { if (e) { wr2(st, e); signals++; } push(0); } else push(e); break; }
    case F_Iow: { const uint32_t b = uint32_t(pop()), a = uint32_t(pop()); const int fn = pop2(), h = pop2(); const uint32_t st = top + 8; const int e = io(h, fn, st, a, b); if (!e) { waitStat(st); push(rd2(st)); } else push(e); break; }
    case F_IoCancel: { const int h = pop2(); for (size_t k = 0; k < asked.size(); k++) if (asked[k].handle == h) { done(asked[k], -48); asked.erase(asked.begin() + long(k--)); } push(0); break; }
    case F_Exist: { const string p = popS(); push(p.empty() ? 0 : exists(p) == 1 || (p.back() == '\\' && exists(p) == 2) || (upper(p).find("Z:\\SYSTEM\\OPL\\") == 0) ? -1 : 0); break; }
    case F_DirStr: {
        const string p0 = popS(); if (p0.empty()) { pushS(dirAt < dir.size() ? dir[dirAt++] : ""); break; }
        const string p = path(p0); const size_t k = p.rfind('\\'); const string pat = p.substr(k + 1); std::vector<Found> l; dir.clear(); dirAt = 0; if (!host.list(card(p.substr(0, k)), l)) { fail(-42); break; }
        for (Found& e : l) { const string n = psion(e.name); if (!e.folder && (pat.empty() || like(n, pat))) dir.push_back(p.substr(0, k + 1) + n); } pushS(dirAt < dir.size() ? dir[dirAt++] : ""); break; }
    case F_ParseStr: {
        const uint32_t a = uint32_t(pop()); const string r = path(popS()); string n = popS(); const size_t rk = r.rfind('\\'); const string base_ = r.substr(0, rk + 1), rn = r.substr(rk + 1); const auto dot = [](const string& x) { const size_t q = x.rfind('.'); return q == x.npos ? x.size() : q; };
        if (n.size() > 1 && n[1] == ':') { if (n.size() < 3 || n[2] != '\\') n = n.substr(0, 2) + base_.substr(2) + n.substr(2); } else n = !n.empty() && n[0] == '\\' ? r.substr(0, 2) + n : base_ + n;
        size_t k = n.rfind('\\') + 1; string nm = n.substr(k); if (nm.empty()) nm = rn; else { if (!dot(nm)) nm = rn.substr(0, dot(rn)) + nm; if (dot(nm) == nm.size()) nm += rn.substr(dot(rn)); } n = n.substr(0, k) + nm; const size_t d = dot(nm);
        const int v[6] = {1, 1, 3, int(k) + 1, int(k + d) + 1, (nm.substr(0, d).find_first_of("*?") != nm.npos ? 1 : 0) | (nm.substr(d).find_first_of("*?") != nm.npos ? 2 : 0)}; for (uint32_t i = 0; i < 6; i++) wr2(a + i * 2, v[i]); pushS(n); break; }
    case F_CmdStr: { const int k = pop2(); pushS(k == 1 ? program : k == 2 ? document.empty() ? program : document : k == 3 ? document.empty() ? "R" : "O" : ""); break; }
    case F_WCmd: pushS(""); break; case F_GetDocStr: pushS(document); break;

    case F_Count: if (View* v = view()) { if (v->state != View::LOOKING) fail(-125); else push(int(v->rows.size())); } break;
    case F_Pos: case F_Bookmark: if (View* v = view()) push(v->pos); break; case F_Eof: if (View* v = view()) push(v->eof() ? -1 : 0); break;
    case F_Find: { const string x = popS(); if (View* v = view()) push(v->find(x, 1, 0, 1)); break; } case F_FindField: { const int how = pop2(), n = pop2(), from = pop2(); const string x = popS(); if (View* v = view()) push(v->find(x, from, n, how)); break; }
    case F_InTrans: if (View* v = view()) push(v->trying ? -1 : 0); break;

    case F_Menu: case F_MenuWithMemory: {
        const uint32_t a = f == F_MenuWithMemory ? uint32_t(pop()) : 0; if (cards.empty()) { fail(-85); break; } int on = a ? std::max(rd2(a), 0) : 0; flush(); auto c_ = std::move(cards); cards.clear();
        const int r = host.menu(c_, on); if (r == STOPPED) { fail(r); break; } g.dirtyAll(); flush(); if (a) wr2(a, on); push(r); break; }
    case F_mPopup: { const int n = b1(); std::vector<MenuItem> l; for (int i = 3; i < n; i += 2) { MenuItem x; x.key = pop2(); x.text = popS(); l.insert(l.begin(), std::move(x)); } const int at = pop2(), y = pop2(), x = pop2(); flush(); const int r = host.popup(x, y, at, l); if (r == STOPPED) { fail(r); break; } g.dirtyAll(); flush(); push(r); break; }
    case F_Alert: { const int n = b1(); string t[5]; for (int i = n; i--;) t[i] = popS(); Dialog d; d.title = "Information"; Dialog::Item i; i.flags = 2; i.text = t[0]; d.items.push_back(i); if (!t[1].empty()) { i.text = t[1]; d.items.push_back(i); } d.buttons = {{n > 2 ? t[2] : "Continue", 27}}; if (n > 4) d.buttons.push_back({t[4], 32}); if (n > 3) d.buttons.push_back({t[3], 13}); flush(); const int k = host.dialog(d); if (k == STOPPED) { fail(k); break; } g.dirtyAll(); flush(); push(k == 13 ? 2 : k == 32 ? 3 : 1); break; }
    case F_Dialog: {
        if (!box_) { fail(-85); break; } auto d = std::move(box_); flush(); const int k = host.dialog(*d); if (k == STOPPED) { fail(k); break; } g.dirtyAll(); flush();
        if (k > 0) for (auto& i : d->items) switch (i.kind) {
            case Dialog::CHOICE: case Dialog::CHECK: wr2(i.at, int(i.n)); break; case Dialog::LONG: case Dialog::TIME: case Dialog::DATE: wr4(i.at, int32_t(i.n)); break; case Dialog::FLOAT: wr8(i.at, i.n); break;
            case Dialog::EDIT: case Dialog::SECRET: case Dialog::FILE: if (i.text.size() > i.room) i.text.resize(i.room); if (ok(i.at, uint32_t(i.text.size()) + 1)) { m[i.at] = uint8_t(i.text.size()); memcpy(&m[i.at + 1], i.text.data(), i.text.size()); } break;
            case Dialog::MANY: { for (char& q : i.text) if (q == '\n') q = 6; if (int(i.text.size()) > i.most) i.text.resize(size_t(i.most)); wr4(i.at, int32_t(i.text.size())); if (ok(i.at + 4, uint32_t(i.text.size()))) memcpy(&m[i.at + 4], i.text.data(), i.text.size()); break; }
            default: break; }
        push(std::max(k, 0)); break; }

    case F_gCreate: case F_gCreateEnhanced: { const int fl = f == F_gCreateEnhanced ? pop2() : 0, vis = pop2(), h = pop2(), wd = pop2(), y = pop2(), x = pop2(); const int id = g.make(wd, h, true); if (id < 0) { fail(id); break; } Drawable& d = *g.d[id]; d.x = x; d.y = y; d.visible = vis; d.colours = fl & 15; g.touchAll(id); push(id); break; }
    case F_gCreateBit: { const int mode = b1() == 3 ? pop2() : 0, h = pop2(), wd = pop2(); const int id = g.make(wd, h, false); if (id < 0) { fail(id); break; } g.d[id]->colours = mode & 15; push(id); break; }
    case F_gLoadBit: { const int n = b1(), k = n > 2 ? pop2() : 0; if (n > 1) pop(); push(loadBit(popS(), k)); break; }
    case F_gLoadFont: popS(); fail(-4); break;
    case F_gRank: { if (!w.window) { fail(-119); break; } int k = 1; for (int id : g.order) { if (id == g.now) break; k++; } push(k); break; }
    case F_gIdentity: push(g.now); break; case F_gX: push(w.px); break; case F_gY: push(w.py); break; case F_gWidth: push(w.b.w); break; case F_gHeight: push(w.b.h); break;
    case F_gOriginX: case F_gOriginY: if (!w.window) fail(-119); else push(f == F_gOriginX ? w.x : w.y); break;
    case F_gTWidth: push(g.width(popS(), w.font, w.style)); break; case F_gPixel: { const int y = pop2(), x = pop2(); push(w.b.at(x, y)); break; }
    case F_gPrintClip: { const int wd = pop2(); string x = popS(); while (!x.empty() && g.width(x, w.font, w.style) > wd) x.pop_back(); int up, l; g.sizes(w.font, w.style, up, l); w.px += g.words(x, w.px, w.py - up, w.tmode, w.font, w.style, w.ink, w.paper); push(int(x.size())); break; }
    case F_UsrStr: default: fail(-4);
    }
}

// ---- OPXs: sets of procedures that the Series 5 had built in, or could have added. What they're given is taken off first, so that any of them can be missing without upsetting what's round it
void Machine::opx(int which, int fn) {
    const auto& l = frames.back().p->in->opxs; if (which >= int(l.size())) { fail(-121); return; }
    const string& n = l[size_t(which)].name; const char* p = nullptr; for (const Takes& t : OPXS) if (n == t.name) p = t.procedures;
    if (!p) { lastWhere = n; fail(-121); return; }
    for (int k = 1; k < fn && *p; p++) if (*p == ' ') k++;
    if (!*p || *p == '?') { fail(-123); return; }
    const char ret = *p++; string takes; while (*p && *p != ' ') takes += *p++;
    struct A { int32_t i = 0; double d = 0; string s; }; std::vector<A> a(takes.size()); for (size_t k = takes.size(); k--;) { if (takes[k] == '$') a[k].s = popS(); else if (takes[k] == 'f') a[k].d = popF(); else a[k].i = pop(); }
    if (err) return;
    int32_t r = 0; double rd = 0; string rs;
    auto num = [&](size_t k) { return a[k].i; };
    auto date = [&](size_t k) -> Time& { static Time none; const int h = num(k); if (h < 1 || h > int(dates.size()) || !dateThere[size_t(h - 1)]) { fail(-2); none = {1970, 1, 1, 0, 0, 0, 3}; return none; } return dates[size_t(h - 1)]; };
    auto keep_ = [&](const Time& t) { size_t k = 0; while (k < dates.size() && dateThere[k]) k++; if (k == dates.size()) { dates.push_back(t); dateThere.push_back(true); } dates[k] = t; dateThere[k] = true; return int(k) + 1; };
    if (n == "DATE") {
        const auto part = [&](Time& t, int k) -> int& { return k == 0 ? t.year : k == 1 ? t.month : k == 2 ? t.day : k == 3 ? t.hour : k == 4 ? t.minute : t.second; };
        if (fn == 1) { Time t{num(0), num(1), num(2), num(3), num(4), num(5), 0}; if (!dateOk(t.year, t.month, t.day)) { fail(-2); return; } r = keep_(t); }
        else if (fn == 2) { if (num(0) > 0 && num(0) <= int(dates.size())) dateThere[size_t(num(0) - 1)] = false; }
        else if (fn >= 3 && fn <= 8) r = part(date(0), fn - 3);
        else if (fn == 9 || fn == 16) r = 0;
        else if (fn >= 10 && fn <= 15) part(date(0), fn - 10) = num(1);
        else if (fn == 17) r = keep_(host.now());
        else if (fn == 18) { const Time x = date(0), y = date(1); int64_t d = secondsOf(y) - secondsOf(x); int mo = (y.year - x.year) * 12 + y.month - x.month; Time q = x; q.year = y.year; q.month = y.month; if (secondsOf(q) > secondsOf(y)) { mo--; q.month--; if (!q.month) { q.month = 12; q.year--; } } d = secondsOf(y) - secondsOf(q); const int32_t v[7] = {mo / 12, mo % 12, int32_t(d / 86400), int32_t(d / 3600 % 24), int32_t(d / 60 % 60), int32_t(d % 60), 0}; for (size_t k = 0; k < 7 && k + 2 < a.size(); k++) wr4(uint32_t(num(k + 2)), v[k]); }
        else if (fn == 19 || fn == 20) { const Time x = date(0), y = date(1); int mo = (y.year - x.year) * 12 + y.month - x.month; Time q = x; q.year = y.year; q.month = y.month; if (secondsOf(q) > secondsOf(y)) mo--; r = fn == 19 ? mo / 12 : mo; }
        else if (fn >= 21 && fn <= 25) { const int64_t d = secondsOf(date(1)) - secondsOf(date(0)); r = int32_t(fn == 21 ? d / 86400 : fn == 22 ? d / 3600 : fn == 23 ? d / 60 : fn == 24 ? d : d * 1000000); }
        else if (fn == 26) r = weekOf(date(0).year, date(0).month, date(0).day); else if (fn == 27) { const Time t = date(0); r = int32_t(daysOf(t.year, t.month, t.day) - daysOf(t.year, 1, 1)) + 1; }
        else if (fn == 28) { const Time t = date(0); r = int32_t((daysOf(t.year, t.month, t.day) + 3) % 7) + 1; } else if (fn == 29) { const Time t = date(0); r = int32_t(daysOf(t.month == 12 ? t.year + 1 : t.year, t.month == 12 ? 1 : t.month + 1, 1) - daysOf(t.year, t.month, 1)); }
        else if (fn == 31) r = 44; else if (fn == 32) rs = "."; else if (fn == 33) r = 0; else if (fn == 34) r = 1; else if (fn == 35) r = 1; else if (fn == 36) rs = ","; else { fail(-4); return; }
    } else if (n == "BMP") {
        auto spr = [&](int k) -> Sprite* { if (k < 1 || k >= int(g.sprites.size()) || !g.sprites[size_t(k)].there) { fail(-2); return nullptr; } return &g.sprites[size_t(k)]; };
        auto again = [&](Sprite& q) { if (q.drawn) g.touchAll(q.window); };
        if (fn == 1) { const int was = g.now; r = loadBit(a[0].s, num(1)); g.now = was; } else if (fn == 2) { if (num(0) > 1 && g.at(num(0)) && !g.at(num(0))->window) g.close(num(0)); } else if (fn == 3) { if (const Drawable* d = drawable(num(0))) r = d->colours; }
        else if (fn == 4) { size_t k = 1; while (k < g.sprites.size() && g.sprites[k].there) k++; if (k >= g.sprites.size()) g.sprites.resize(k + 1); Sprite q; q.there = true; q.window = num(0) ? num(0) : 1; q.x = num(1); q.y = num(2); g.sprites[k] = q; r = sprite = int(k); }
        else if (fn == 5 || fn == 6) { Sprite* q = spr(sprite); if (!q) return; const size_t o = fn == 6; const Frame z{num(o + 1), num(o + 2), num(o + 3) != 0, num(o + 4), num(o + 5), uint32_t(num(o)) / 1000}; again(*q); if (fn == 5) q->frames.push_back(z); else if (num(0) < 0 || num(0) >= int(q->frames.size())) { fail(-2); return; } else q->frames[size_t(num(0))] = z; again(*q); }
        else if (fn == 7) { if (Sprite* q = spr(sprite)) { q->drawn = true; q->since = host.ms(); again(*q); } } else if (fn == 8) { if (Sprite* q = spr(sprite)) { again(*q); q->x = num(0); q->y = num(1); again(*q); } }
        else if (fn == 9) { if (Sprite* q = spr(num(0))) { again(*q); *q = {}; } } else if (fn == 10) { if (spr(num(0))) sprite = num(0); }
    } else if (n == "SYSTEM") {
        switch (fn) {
        case 1: r = 0; break; case 5: r = 0; break; case 16: r = 15; break; case 10: flush(); host.off(); break;
        case 17: case 18: case 19: r = 0; break; case 23: case 24: r = int32_t(std::min(uint32_t(host.freeKB()), uint32_t(2000000))) * 1024; break; case 26: r = 5; break;
        case 41: if (!num(1)) { fail(-8); return; } r = num(0) % num(1); break; case 42: r = num(0) ^ num(1); break;
        case 27: { std::vector<Found> l_; date(1) = host.now(); break; }
        case 49: rs = "SERIES5mx"; break; case 69: r = 3; break; case 70: r = 3; break; case 78: r = 0; break;
        case 39: case 38: { if (fn == 39) { wr4(uint32_t(num(2)), -4); signals++; } break; }
        case 31: case 32: case 43: case 45: case 46: case 47: case 62: case 63: case 64: case 65: case 66: case 75: case 76: case 77: fail(-4); return;
        default: break;          // the rest are settings, which are Psiren's to change, or are about other programs, and there aren't any
        }
    } else if (n == "BUFFER") {
        const uint32_t at = uint32_t(num(0));
        if (fn == 1) { const uint32_t z = uint32_t(num(2)); if (ok(at, z) && ok(uint32_t(num(1)), z)) memmove(&m[at], &m[uint32_t(num(1))], z); } else if (fn == 2) { if (ok(at, uint32_t(num(1)))) memset(&m[at], num(2), uint32_t(num(1))); }
        else if (fn == 3) { const uint32_t z = uint32_t(std::min(int(num(1)), 255)); if (ok(at, z)) rs.assign(reinterpret_cast<char*>(&m[at]), z); } else if (fn == 4) { const string& x = a[2].s; if (int(x.size()) > num(1)) { fail(-112); return; } if (ok(at, uint32_t(x.size()))) memcpy(&m[at], x.data(), x.size()); r = int(x.size()); }
        else { const uint32_t z = uint32_t(num(1)); if (!ok(at, z)) return; string h(reinterpret_cast<char*>(&m[at]), z); const bool fold = num(3); if (fold) h = lower(h); string x = fn < 7 ? a[2].s : string(1, char(num(2))); if (fold) x = lower(x); if (fn == 5) r = like(h, x, true) ? 0 : -1; else { const size_t k = fn == 8 ? h.rfind(x) : h.find(x); r = k == h.npos ? -1 : int32_t(k); } }
    } else if (n == "SYSTINFO") {
        auto put = [&](size_t k, int32_t v) { wr4(uint32_t(num(k)), v); };
        switch (fn) { case 1: case 2: r = 0; break; case 11: r = exists(a[0].s) == 2; break; case 12: rs = "Card"; break; case 13: rs = a[0].s; break; case 15: rs = "D:\\Documents\\"; break; case 17: rs = ""; break; case 20: case 35: for (size_t k = 0; k < a.size(); k++) put(k, fn == 35 ? k ? TALL : WIDE : int32_t(m.size())); break; case 38: case 39: r = -1; break; case 40: r = 4; break; case 41: r = 36864000; break; case 43: rs = "Series 5mx"; break; default: if (ret == '$') break; fail(-4); return; }
    } else { fail(-121); return; }
    if (err) return;
    if (ret == '$') pushS(rs); else if (ret == 'f') pushF(rd); else push(r);
}
}
