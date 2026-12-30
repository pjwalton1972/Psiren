// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Files that the web server sends, on their way to the card.
#pragma once
#include <cstdint>
#include "fat.h"
#include <string>

class Download {
public:
    explicit Download(Fat& f) : card(f) {}
    bool on = false;
    std::string name, folder;                        // where it's going
    int number = 0, count = 0;
    std::string why;                                 // it isn't going to work
    // F and B, as Link has them. False if it's failed. It goes on the card as it comes.
    static constexpr uint32_t MOST = 16 << 20;
    ~Download() { stop(); }
    bool begin(const std::string& m);
    bool more(const std::string& m);
    std::string progress() const;
    void stop();
private:
    Fat& card;
    std::string data;
    Fat::Whole file;
    uint32_t size = 0, check = 0, got = 0, sum = 0;
    bool flush(bool last);
    bool finish();
    bool failed(const std::string& s) { why = s; stop(); return false; }
};
