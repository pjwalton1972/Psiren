// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "download.h"
#include "fat.h"
#include "files.h"
#include "link.h"
#include "ui.h"
#include "zip.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace {
constexpr const char* HALF = "DOWN$$$.TMP";
bool fine(const std::string& s, bool folder) {       // it's a name for DOS, and nothing else
    const size_t dot = s.find('.'), a = std::min(dot, s.size());
    if (!a || a > 8 || (dot != std::string::npos && (folder || s.size() - dot > 4 || s.size() - dot < 2))) return false;
    for (size_t i = 0; i < s.size(); i++) if (i != dot && !strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-~", s[i])) return false;
    return true;
}
// The name with a number in it, if there's one like it already.
std::string unused(const std::string& name, const std::vector<Fat::Entry>& there) {
    const size_t dot = std::min(name.find('.'), name.size());
    std::string s = name;
    for (int n = 1; std::any_of(there.begin(), there.end(), [&](const Fat::Entry& f) { return f.name == s; }); n++) {
        const std::string k = "~" + std::to_string(n);
        s = name.substr(0, std::min(dot, 8 - k.size())) + k + name.substr(dot);
    }
    return s;
}
}

void Download::stop() { if (on) card.remove(folder, HALF); on = false; data = std::string(); }

bool Download::begin(const std::string& m) {
    auto word = [&](size_t i, size_t n) { uint32_t v = 0; while (n--) v = v << 8 | uint8_t(m[i + n]); return v; };
    const size_t a = m.size() > 14 ? m.find('\0', 12) : std::string::npos, b = a == std::string::npos ? a : m.find('\0', a + 1);
    if (b == std::string::npos) return failed("That file came damaged");
    const std::string plain = m.substr(12, a - 12), into = m.substr(a + 1, b - a - 1), was = on ? folder : "";
    std::string full;                                // its own name, if the server says
    if (const size_t e = m.find('\0', b + 1); e != std::string::npos) full = m.substr(b + 1, e - b - 1);
    data = std::string(); got = 0;
    size = word(0, 4); check = word(4, 4); number = int(word(8, 2)); count = int(word(10, 2));
    if (!fine(plain, false) || (!into.empty() && !fine(into, true)) || size > MOST) return failed("That file can't go on the card");
    if (card.freeKB() < size / 1024 + 64) return failed("There isn't room on the card for " + plain);
    const ui::Now t = ui::now();
    std::vector<Fat::Entry> there;
    if (into.empty()) { folder = "DOWNLOAD"; card.makeFolder(folder, t.dos); }                      // if there isn't one
    else if (number) folder = was;
    else { card.list("", there); folder = unused(into, there); there.clear(); if (!card.makeFolder(folder, t.dos)) return failed("The folder couldn't be made on the card"); }
    if (!card.list(folder, there)) return failed("The card can't be written to");
    name = unused(plain, there);
    if (const size_t dot = full.rfind('.'); dot != std::string::npos && dot && full.size() - dot < 7) { there.clear(); name = freshName(card, folder, full.substr(0, dot), full.substr(dot)); }
    if (!card.create(folder, HALF, size, t.dos, file)) return failed("The card can't be written to");
    on = true; sum = ~0u;
    return size ? true : finish();
}

std::string Download::progress() const { return (count > 1 ? std::to_string(number + 1) + " of " + std::to_string(count) + ": " : "") + name + "    " + std::to_string((got + 1023) / 1024) + " of " + std::to_string((size + 1023) / 1024) + " KB"; }

bool Download::more(const std::string& m) {
    std::string s;
    if (!on) return true;
    if (!unpack(m, 0, 16384, s) || s.size() > size - got) return failed(name + " came damaged");
    data += s;
    for (char c : s) { sum ^= uint8_t(c); for (int k = 0; k < 8; k++) sum = sum & 1 ? sum >> 1 ^ 0xEDB88320 : sum >> 1; }
    if (!flush(got + s.size() == size)) return failed(name + " couldn't be saved: is the card there, and not locked?");
    got += uint32_t(s.size());
    return got < size || finish();
}
// Whole sectors of what's come; and the end of it, if there's no more.
bool Download::flush(bool last) {
    uint32_t sector = got / 512;
    size_t at = 0;
    if (last && data.size() % 512) data.append(512 - data.size() % 512, 0);
    for (; at + 512 <= data.size(); at += 512, sector++) {
        const uint32_t q = file.at(sector);
        if (!q || !card.raw(q, reinterpret_cast<uint8_t*>(data.data()) + at, true)) return false;
    }
    data.erase(0, at);
    return true;
}
bool Download::finish() {
    if (~sum != check) return failed(name + " came damaged");
    if (!card.move(folder, HALF, folder, name)) return failed(name + " couldn't be saved: is the card full, or locked?");
    data = std::string();                            // it's still on until whoever's getting it has said so
    return true;
}
