// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Psiren in a web page: Kilobyte Pocket's Series 5mx, for psiren.js to run. build.sh makes it.
#include "../system/disks.h"
#include "psion5mx.h"
#include <cstring>
#include <emscripten.h>
#include <memory>

namespace {
constexpr size_t PIECE = 65536;                      // the card's kept in these, so that only what's changed is written down
std::unique_ptr<Psion5mx> psion;
std::vector<uint8_t> was;                            // the card, as it was last kept
std::vector<int16_t> sound;
uint32_t dots[Psion5mx::WIDTH * Psion5mx::HEIGHT];
size_t looking = 0;
uint64_t cards = 1;

std::vector<uint8_t> desk;
std::vector<uint8_t>* disk;
bool sector(uint32_t n, uint8_t* p, bool write) {
    if ((n + 1ull) * 512 > disk->size()) return false;
    if (write) memcpy(&(*disk)[size_t(n) * 512], p, 512); else memcpy(p, &(*disk)[size_t(n) * 512], 512);
    return true;
}
}

extern "C" {
EMSCRIPTEN_KEEPALIVE uint8_t* room(size_t n) { return static_cast<uint8_t*>(malloc(n)); }
EMSCRIPTEN_KEEPALIVE void done(uint8_t* p) { free(p); }

// now: local time. Whatever's on the card is as it was last kept, unless fresh.
EMSCRIPTEN_KEEPALIVE bool start(const uint8_t* image, size_t n, const uint8_t* card, size_t cn, uint32_t now) {
    psion = std::make_unique<Psion5mx>();
    psion->setClock(now);
    if (!psion->startImage({image, image + n}, 0x20000)) return false;
    was.assign(card, card + cn);
    return psion->insertCard(was, cards++);
}
EMSCRIPTEN_KEEPALIVE void shades(uint32_t light, uint32_t dark) { psion->setShades(light, dark); }
EMSCRIPTEN_KEEPALIVE void passed(uint32_t seconds) { psion->passTime(seconds); }
// Sixtieths of a second. Returns how many samples of sound there are, at 44,100 a second.
EMSCRIPTEN_KEEPALIVE size_t run(int frames) { sound.clear(); while (frames-- > 0) psion->runFrame(sound); return sound.size(); }
EMSCRIPTEN_KEEPALIVE const int16_t* heard() { return sound.data(); }
EMSCRIPTEN_KEEPALIVE const uint32_t* screen() {
    const uint32_t* f = psion->frame();
    for (size_t i = 0; i < std::size(dots); i++) { const uint32_t c = f[i]; dots[i] = 0xFF000000 | (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF); }
    return dots;
}
EMSCRIPTEN_KEEPALIVE bool asleep() { return psion->asleep(); }
EMSCRIPTEN_KEEPALIVE void key(int code, bool down) { psion->key(code, down); }
EMSCRIPTEN_KEEPALIVE void pen(int x, int y, bool down) { psion->pen(x, y, down); }

EMSCRIPTEN_KEEPALIVE const uint8_t* card() { return psion->card.image.data(); }
EMSCRIPTEN_KEEPALIVE size_t cardSize() { return psion->card.image.size(); }
EMSCRIPTEN_KEEPALIVE bool written() { const bool w = psion->card.dirty; psion->card.dirty = false; return w; }
// The next piece that isn't as it was, or -1 when there are no more.
EMSCRIPTEN_KEEPALIVE int changed() {
    const auto& c = psion->card.image;
    for (; looking * PIECE < c.size() && c.size() == was.size(); looking++)
        if (const size_t at = looking * PIECE, n = std::min(PIECE, c.size() - at); memcmp(&c[at], &was[at], n)) { memcpy(&was[at], &c[at], n); return int(looking++); }
    looking = 0;
    return -1;
}
// Puts a file on the card, which is out of its slot for a moment while that's done.
EMSCRIPTEN_KEEPALIVE bool give(const char* folder, const char* name, const char* data, size_t n, uint32_t when) {
    std::vector<uint8_t> c = psion->card.image;
    psion->removeCard();
    sound.clear();
    for (int i = 0; i < 40; i++) psion->runFrame(sound);
    std::vector<uint8_t> d = c;
    disk = &d;
    Fat own, files;
    disks::find(own, files, sector);
    std::vector<Fat::Entry> l;
    bool good = files.ready() && files.list("", l);
    if (good && *folder) { bool there = false; for (auto& e : l) there |= e.folder && e.name == folder; good = there || files.makeFolder(folder, when); }
    good = good && files.write(folder, name, std::string(data, n), when);
    psion->insertCard(good ? d : c, cards++);
    return good;
}

// For Psiren Studio, which gets a card ready and then starts from the beginning with it. card: what's on it, or nothing for the one that's in now.
EMSCRIPTEN_KEEPALIVE void lay(const uint8_t* card, size_t n) { if (n) desk.assign(card, card + n); else if (psion) desk = psion->card.image; }
EMSCRIPTEN_KEEPALIVE bool put(const char* folder, const char* name, const char* data, size_t n, uint32_t when) {
    disk = &desk;
    Fat own, files;
    disks::find(own, files, sector);
    std::vector<Fat::Entry> l;
    if (!files.ready() || !files.list("", l)) return false;
    if (*folder) { bool there = false; for (auto& e : l) there |= e.folder && e.name == folder; if (!there && !files.makeFolder(folder, when)) return false; }
    return files.write(folder, name, std::string(data, n), when);
}
EMSCRIPTEN_KEEPALIVE bool begin(const uint8_t* image, size_t n, uint32_t now) {
    psion = std::make_unique<Psion5mx>();
    psion->setClock(now);
    if (!psion->startImage({image, image + n}, 0x20000)) return false;
    if (was.size() != desk.size()) was = desk;
    looking = 0;
    return psion->insertCard(desk, cards++);
}
// A file that's on the card now, as words, or nothing.
EMSCRIPTEN_KEEPALIVE const char* get(const char* folder, const char* name) {
    static std::string s;
    s.clear();
    std::vector<uint8_t> c = psion->card.image;
    disk = &c;
    Fat own, files;
    disks::find(own, files, sector);
    if (files.ready()) files.read(folder, name, s);
    return s.c_str();
}
}
