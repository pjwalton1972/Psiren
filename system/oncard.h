// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// A file on the card that's too big to have all of at once.
#pragma once
#include "fat.h"
#include "pdfread.h"
#include <algorithm>
#include <cstring>

// A bit at a time, with what's been read lately kept.
struct OnCard : pdf::Input {
    static constexpr uint32_t MANY = 64;
    Fat& card; Fat::Whole w;
    mutable uint32_t which[MANY]; mutable uint8_t held[MANY][512];
    explicit OnCard(Fat& c) : card(c) { for (auto& x : which) x = 0xFFFFFFFF; }
    uint32_t size() const override { return w.size; }
    bool read(uint32_t at, uint32_t n, char* out) const override {
        if (at > w.size || n > w.size - at) return false;
        while (n) {
            const uint32_t s = at / 512, from = at % 512, k = std::min<uint32_t>(n, 512 - from);
            uint8_t* const b = held[s % MANY];
            if (which[s % MANY] != s) { which[s % MANY] = 0xFFFFFFFF; const uint32_t q = w.at(s); if (!q || !card.raw(q, b, false)) return false; which[s % MANY] = s; }
            memcpy(out, b + from, k);
            out += k; at += k; n -= k;
        }
        return true;
    }
};
