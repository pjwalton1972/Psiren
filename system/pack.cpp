// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Makes a file smaller, as a block of LZ4, which driver.S unpacks: pack IN OUT. EPOC won't load a driver of much over 3 MB.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 3) { puts("pack IN OUT"); return 1; }
    std::ifstream f(argv[1], std::ios::binary);
    const std::string in((std::istreambuf_iterator<char>(f)), {});
    const uint8_t* d = reinterpret_cast<const uint8_t*>(in.data()); const int n = int(in.size());
    constexpr int FAR = 65535, DEEP = 1024, BITS = 17;
    std::vector<int> first(1 << BITS, -1), before(size_t(n), -1);
    std::string out;
    auto hash = [&](int i) { uint32_t v; memcpy(&v, d + i, 4); return v * 2654435761u >> (32 - BITS); };
    int known = 0;
    auto longest = [&](int i, int& where) {
        for (; known <= i && known + 4 <= n; known++) { const uint32_t h = hash(known); before[size_t(known)] = first[h]; first[h] = known; }
        int best = 0;
        if (i + 12 >= n) return best;                       // the last few are always as they are
        for (int p = before[size_t(i)], tries = DEEP; p >= 0 && i - p <= FAR && tries--; p = before[size_t(p)]) {
            if (d[p + best] != d[i + best]) continue;
            int k = 0; while (i + k < n - 5 && d[p + k] == d[i + k]) k++;
            if (k > best) { best = k; where = p; }
        }
        return best >= 4 ? best : 0;
    };
    auto more = [&](int v) { for (; v >= 255; v -= 255) out += char(255); out += char(v); };
    auto put = [&](int from, int upTo, int size, int back) {
        const int plain = upTo - from, m = size ? size - 4 : 0;
        out += char(std::min(plain, 15) << 4 | std::min(m, 15));
        if (plain >= 15) more(plain - 15);
        out.append(in, size_t(from), size_t(plain));
        if (size) { out += char(back); out += char(back >> 8); if (m >= 15) more(m - 15); }
    };
    int from = 0, i = 0;
    while (i < n) {
        int where = 0, size = longest(i, where);
        if (!size) { i++; continue; }
        for (int w, s; (s = longest(i + 1, w)) > size;) { i++; size = s; where = w; }
        put(from, i, size, i - where); i += size; from = i;
    }
    put(from, n, 0, 0);
    // And back again, to be sure.
    std::string back;
    for (size_t p = 0; p < out.size();) {
        auto next = [&] { return uint8_t(out[p++]); };
        const int t = next(); int k = t >> 4; if (k == 15) for (int v = 255; v == 255;) k += v = next();
        back.append(out, p, size_t(k)); p += size_t(k);
        if (p >= out.size()) break;
        int o = next(); o |= next() << 8; k = (t & 15) + 4; if ((t & 15) == 15) for (int v = 255; v == 255;) k += v = next();
        while (k--) back += back[back.size() - size_t(o)];
    }
    if (back != in) { puts("pack: it doesn't unpack"); return 1; }
    std::ofstream(argv[2], std::ios::binary) << out;
}
