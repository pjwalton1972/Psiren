// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#pragma once
#include <cstdint>
#include <cstring>

struct Aes {
    static inline uint8_t box[256], unbox[256];
    static inline uint32_t forth[256], back[256];
    uint32_t key[60], unkey[60];
    int rounds;
    static uint8_t twice(uint8_t x) { return uint8_t(x << 1 ^ (x & 128 ? 0x1B : 0)); }
    static uint8_t times(uint8_t a, uint8_t b) { uint8_t r = 0; for (; b; b >>= 1, a = twice(a)) if (b & 1) r ^= a; return r; }
    static uint32_t rol(uint32_t x, int n) { return n ? x << n | x >> (32 - n) : x; }
    static void tables() {
        if (box[0]) return;
        uint8_t p = 1, q = 1;
        do {                                         // p goes through everything, and q is what undoes it
            p = uint8_t(p ^ twice(p));
            q ^= uint8_t(q << 1); q ^= uint8_t(q << 2); q ^= uint8_t(q << 4); if (q & 128) q ^= 9;
            auto r = [&](int n) { return uint8_t(q << n | q >> (8 - n)); };
            box[p] = uint8_t(q ^ r(1) ^ r(2) ^ r(3) ^ r(4) ^ 0x63);
        } while (p != 1);
        box[0] = 0x63;
        for (int i = 0; i < 256; i++) unbox[box[i]] = uint8_t(i);
        for (int i = 0; i < 256; i++) {
            const uint8_t s = box[i], u = unbox[i];
            forth[i] = uint32_t(twice(s)) | uint32_t(s) << 8 | uint32_t(s) << 16 | uint32_t(uint8_t(twice(s) ^ s)) << 24;
            back[i] = uint32_t(times(u, 14)) | uint32_t(times(u, 9)) << 8 | uint32_t(times(u, 13)) << 16 | uint32_t(times(u, 11)) << 24;
        }
    }
    static uint32_t get(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
    static void put(uint8_t* p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = uint8_t(v >> (i * 8)); }
    Aes(const uint8_t* k, int bytes) {
        tables();
        const int n = bytes / 4;
        rounds = n + 6;
        for (int i = 0; i < n; i++) key[i] = get(k + i * 4);
        uint8_t r = 1;
        auto sub = [](uint32_t v) { return uint32_t(box[v & 255]) | uint32_t(box[v >> 8 & 255]) << 8 | uint32_t(box[v >> 16 & 255]) << 16 | uint32_t(box[v >> 24]) << 24; };
        for (int i = n; i < rounds * 4 + 4; i++) {
            uint32_t t = key[i - 1];
            if (i % n == 0) { t = sub(rol(t, 24)) ^ r; r = twice(r); } else if (n > 6 && i % n == 4) t = sub(t);
            key[i] = key[i - n] ^ t;
        }
        for (int i = 0; i <= rounds; i++) for (int j = 0; j < 4; j++) {
            const uint32_t v = key[(rounds - i) * 4 + j];
            unkey[i * 4 + j] = !i || i == rounds ? v : back[box[v & 255]] ^ rol(back[box[v >> 8 & 255]], 8) ^ rol(back[box[v >> 16 & 255]], 16) ^ rol(back[box[v >> 24]], 24);
        }
    }
    void block(uint8_t* b, bool lock) const {
        const uint32_t *k = lock ? key : unkey, *t = lock ? forth : back;
        const uint8_t* s = lock ? box : unbox;
        const int d = lock ? 1 : 3;                  // which way the rows go round
        uint32_t v[4], n[4];
        for (int i = 0; i < 4; i++) v[i] = get(b + i * 4) ^ k[i];
        for (int r = 1; r < rounds; r++) {
            for (int i = 0; i < 4; i++) n[i] = t[v[i] & 255] ^ rol(t[v[(i + d) & 3] >> 8 & 255], 8) ^ rol(t[v[(i + 2) & 3] >> 16 & 255], 16) ^ rol(t[v[(i + d * 3) & 3] >> 24], 24) ^ k[r * 4 + i];
            memcpy(v, n, sizeof v);
        }
        for (int i = 0; i < 4; i++) put(b + i * 4, (uint32_t(s[v[i] & 255]) | uint32_t(s[v[(i + d) & 3] >> 8 & 255]) << 8 | uint32_t(s[v[(i + 2) & 3] >> 16 & 255]) << 16 | uint32_t(s[v[(i + d * 3) & 3] >> 24]) << 24) ^ k[rounds * 4 + i]);
    }
    void unchain(uint8_t* p, size_t n, const uint8_t* iv) const {          // CBC
        uint8_t was[16], now[16];
        memcpy(was, iv, 16);
        for (; n >= 16; n -= 16, p += 16) { memcpy(now, p, 16); block(p, false); for (int i = 0; i < 16; i++) p[i] ^= was[i]; memcpy(was, now, 16); }
    }
};
