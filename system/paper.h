// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// What's on a page, drawn on the Psion's screen. For the preview in Words and Sheet, and for PDFs.
#pragma once
#include "hardware.h"
#include "outlines.h"
#include "pages.h"
#include "picture.h"
#include "ui.h"
#include <algorithm>
#include <vector>

namespace paper {
using namespace ui;
using D = Document;

struct Screen : pages::Taker {
    int ox = 0, oy = 0, big = 1, small = 1;          // where the paper's corner is, and big / small dots to a 20th of a point
    struct Seen { std::shared_ptr<const D::Object> o; int w, h; std::vector<uint8_t> dots; };
    std::vector<Seen> seen;

    int px(int t) const { return int(int64_t(t) * big / small); }
    static int light(int32_t c) { return ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 151 + (c & 255) * 28) >> 8; }
    static void paint(int x, int y, int w, int h, int shade) {
        const int y0 = std::max(y, above), y1 = std::min(y + h, below), x0 = std::max(0, x), x1 = std::min(W, x + w);
        if (y1 > y0 && x1 > x0) fill(x0, y0, x1 - x0, y1 - y0, shade);
    }
    void words(const Words& w) override {
        int size = px(w.size); const int base = oy + px(w.y), l = light(w.colour);
        if (base < above - 4 || base - size > below || l > 235) return;
        const Outline& o = OUTLINES[w.face][w.style];
        const Font* f = size >= letters::LEAST ? &letters::font(w.face, w.style, size) : nullptr;
        int64_t at = int64_t(w.x) * 2048;
        // In a PDF, letters ours aren't quite as wide as: made to fit where the word is.
        if (w.wide > 0 && !w.stretch && f && w.text.find(' ') == w.text.npos) {
            int64_t own = 0;
            for (size_t i = 0; i < w.text.size();) own += o.wide[&glyph(next(w.text, i), TEXT) - TEXT.glyphs];
            own = own * w.size / 2048;
            if (own * 100 > int64_t(w.wide) * 104 || own * 100 < int64_t(w.wide) * 88) {
                if (own > w.wide) { size = std::max(letters::LEAST, size * std::max(80, int(int64_t(w.wide) * 100 / own)) / 100); f = &letters::font(w.face, w.style, size); }
                int64_t so = 0;
                for (size_t i = 0; i < w.text.size();) {
                    const size_t from = i; const uint32_t c = next(w.text, i);
                    ui::text(ox + px(w.x + int(so * w.size / 2048 * w.wide / std::max<int64_t>(1, own))), base - f->up, w.text.substr(from, i - from), *f, l > 110 ? 2 : 3);
                    so += o.wide[&glyph(c, TEXT) - TEXT.glyphs];
                }
                return;
            }
        }
        for (size_t i = 0; i < w.text.size();) {     // each word where it really is, as dots are too coarse for the letters' own widths
            const size_t from = i;
            const int64_t start = at;
            bool space = false;
            while (i < w.text.size()) { size_t k = i; const uint32_t c = next(w.text, k); if (c == ' ' && i > from) break; space = c == ' '; at += int64_t(o.wide[&glyph(c, TEXT) - TEXT.glyphs]) * w.size + (space ? w.stretch : 0); i = k; if (space) break; }
            if (space) continue;
            const int x = ox + px(int(start / 2048));
            if (f) ui::text(x, base - f->up, w.text.substr(from, i - from), *f, l > 110 ? 2 : 3);
            else paint(x, base - std::max(1, size / 2), std::max(1, px(int((at - start) / 2048))), std::max(1, size / 2), w.style & 1 ? 3 : 2);
        }
    }
    void box(int x, int y, int w, int h, int32_t c) override {
        const int l = light(c), x0 = px(x), y0 = px(y);
        if (l > 243) return;
        paint(ox + x0, oy + y0, std::max(1, px(x + w) - x0), std::max(1, px(y + h) - y0), l < 70 ? (w < 40 || h < 40) && big * 24 < small ? 2 : 3 : l < 150 ? 2 : 1);
    }
    void picture(const std::shared_ptr<const D::Object>& o, int x, int y, int w, int h) override {
        const int pw = std::max(1, px(w)), ph = std::max(1, px(h)), x0 = ox + px(x), y0 = oy + px(y), row = (pw + 3) / 4;
        if (y0 > below || y0 + ph < above) return;
        const Seen* s = nullptr;
        for (auto& k : seen) if (k.o == o && k.w == pw && k.h == ph) s = &k;
        if (!s) {
            if (seen.size() > 5) seen.erase(seen.begin());
            picture::Grey g;
            std::vector<uint8_t> d;
            if (picture::read(o->picture.data, pw, ph, g)) d = picture::shown(g, pw, ph);
            seen.push_back({o, pw, ph, std::move(d)});
            s = &seen.back();
        }
        if (s->dots.empty()) { paint(x0, y0, pw, ph, 1); return; }
        for (int j = std::max(0, above - y0); j < ph && y0 + j < below; j++) for (int i = 0; i < pw; i++) {
            const int at = x0 + i, v = s->dots[size_t(j * row + i / 4)] >> (i & 3) * 2 & 3;
            if (at < 0 || at >= W || !v) continue;
            uint8_t& b = hw::screen[(y0 + j) * hw::LINE + at / 4];
            b = uint8_t((b & ~(3 << (at & 3) * 2)) | v << (at & 3) * 2);
        }
    }
};
}
