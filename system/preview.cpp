// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "preview.h"
#include "pages.h"
#include "paper.h"
#include "ui.h"
#include <algorithm>
#include <cstring>
using namespace ui;

namespace {
constexpr int TOP = 24, FOOT = 220;
using paper::Screen;
}

int preview(const Document& d, const std::string& date) {
    fill(0, FOOT + 1, W, H - FOOT - 1, 0);
    ui::text(10, FOOT + 1, "Setting out the pages", SMALL);
    pages::breathe = poll;
    struct Of : pages::Source {
        const Document& d; const std::string& date; std::vector<pages::Start> s;
        Of(const Document& q, const std::string& t) : d(q), date(t), s(pages::starts(q)) { w = d.page.w; h = d.page.h; }
        int count() const override { return int(s.size()); }
        void page(int i, pages::Taker& to) const override { pages::lay(d, s[size_t(i)], i + 1, int(s.size()), date, &to); }
    };
    return preview(Of(d, date));
}

int preview(const pages::Source& d) {
    const int n = d.count();
    Screen s;
    int on = 0, down = 0;
    bool close = false;                              // near enough to read
    const int tall = FOOT - TOP - 10, wide = std::max(20, d.w * tall / d.h), each = wide + 14, across = std::max(1, (W - 10) / each);
    auto one = [&](int i) { d.page(i, s); };
    auto draw = [&] {
        fill(0, 0, W, H, 0);
        ui::text(10, 0, "The pages", BOLD);
        const std::string p = "Page " + std::to_string(on + 1) + " of " + std::to_string(n);
        ui::text(W - 14 - width(p), 0, p);
        invert(0, 0, W, TOP - 1);
        fill(0, FOOT, W, 1, 2);
        ui::text(10, FOOT + 1, close ? "Up and down move    Left and right turn the page    Esc for all of them" : "Enter looks closer    Left and right move    Esc when you've seen them", SMALL, 2);
        above = TOP; below = FOOT;
        if (!close) {
            s.big = tall; s.small = d.h;
            const int first = on / across * across, count = std::min(across, n - first), left = (W - count * each + 14) / 2;
            for (int i = 0; i < count; i++) {
                s.ox = left + i * each; s.oy = TOP + 4;
                one(first + i);
                frame(s.ox - 1, s.oy - 1, wide + 2, tall + 2, 2);
                if (first + i == on) { frame(s.ox - 3, s.oy - 3, wide + 6, tall + 6, 3); frame(s.ox - 4, s.oy - 4, wide + 8, tall + 8, 3); }
                poll();
            }
        } else {
            s.big = W - 40; s.small = d.w;
            const int all = s.px(d.h);
            down = std::clamp(down, 0, std::max(0, all - (FOOT - TOP) + 12));
            s.ox = 16; s.oy = TOP + 6 - down;
            one(on);
            Screen::paint(s.ox - 2, s.oy - 1, 1, all + 2, 2); Screen::paint(s.ox + s.big + 1, s.oy - 1, 1, all + 2, 2);
            Screen::paint(s.ox - 2, s.oy - 1, s.big + 4, 1, 2); Screen::paint(s.ox - 2, s.oy + all + 1, s.big + 4, 1, 2);
            const int h = (FOOT - TOP) * (FOOT - TOP) / std::max(all, FOOT - TOP);
            fill(W - 5, TOP + (FOOT - TOP - h) * down / std::max(1, all - (FOOT - TOP) + 12), 3, h, 2);
        }
        above = 0; below = H;
    };
    draw();
    int from = -1, was = 0;
    for (;;) {
        Event e = wait();
        if (e.kind == Event::PEN) {
            if (e.y >= FOOT) { if (!close) return 0; close = false; draw(); continue; }
            if (close) { from = e.y; was = down; continue; }
            const int first = on / across * across, count = std::min(across, n - first), left = (W - count * each + 14) / 2, i = (e.x - left + 7) / each;
            if (e.x < left - 7 || i >= count) continue;
            if (first + i == on) { close = true; down = 0; } else on = first + i;
            draw();
            continue;
        }
        if (e.kind == Event::UP) { if (close && from >= 0 && std::abs(e.y - from) > 4) { down = was + from - e.y; draw(); } from = -1; continue; }
        if (e.kind != Event::KEY || !e.key) continue;
        if (isGo(e.key)) return e.key;
        const int view = FOOT - TOP;
        switch (e.key) {
            case ESC: if (!close) return 0; close = false; break;
            case ENTER: case DO_BIGGER: if (close) continue; close = true; down = 0; break;
            case DO_SMALLER: if (!close) continue; close = false; break;
            case LEFT: on = std::max(0, on - 1); down = 0; break;
            case RIGHT: on = std::min(n - 1, on + 1); down = 0; break;
            case UP: if (close) down = down ? std::max(0, down - 40) : 0; else on = std::max(0, on - across); break;
            case DOWN: if (close) down += 40; else on = std::min(n - 1, on + across); break;
            case PAGEUP: if (!close) on = std::max(0, on - across); else if (down) down = std::max(0, down - view + 24); else if (on) { on--; down = 100000; } break;
            case PAGEDOWN: case ' ': if (!close) on = std::min(n - 1, on + across); else if (down + view < s.px(d.h)) down += view - 24; else if (on + 1 < n) { on++; down = 0; } break;
            case HOME: on = 0; down = 0; break;
            case END: on = n - 1; down = 0; break;
            default: continue;
        }
        draw();
    }
}
