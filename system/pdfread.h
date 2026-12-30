// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Reads PDFs: what's on each page, in the same terms that Words has its own pages in, or as words to be set out afresh. Only what's
// wanted is read, so it doesn't matter how big one is.
#pragma once
#include "pages.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace pdf {
struct Input { virtual uint32_t size() const = 0; virtual bool read(uint32_t at, uint32_t n, char* out) const = 0; virtual ~Input() = default; };
struct Value {
    enum Kind : uint8_t { NONE, NUMBER, NAME, STRING, LIST, DICT, REF, WORD } kind = NONE;
    double n = 0;                                    // for REF, which
    std::string s;
    std::vector<Value> list;                         // DICT: what's under each of keys
    std::vector<std::string> keys;
    uint32_t at = 0;                                 // where its stream is, if it has one
    int number = -1; uint16_t age = 0;               // and which object it's in
    const Value& operator[](const char* key) const;
};
struct Font;
struct State;

class File : public pages::Source {
public:
    ~File();
    bool open(std::unique_ptr<Input> in, std::string& why);
    bool locked() const { return shut; }             // it's open says that it needs a password: try one
    bool unlock(const std::string& password);
    int count() const override { return many; }
    void page(int i, pages::Taker& to) const override;
    std::string title() const;
    // A page as the Web program has them (server/page.js says how), for reading.
    std::string words(int i) const;
    std::string plain(int i) const;                  // and with nothing else

private:
    struct Where { uint32_t at = 0; uint16_t part = 0; uint8_t kind = 0; };                // kind: 0 it isn't, 1 it's there, 2 it's in another, which at says
    std::unique_ptr<Input> in;
    std::vector<Where> table;
    Value trailer;
    int many = 0;
    mutable bool sideways = false, onlyWords = false;
    bool shut = false; int lock = 0;                 // how it's locked: 1 RC4, 2 AES, 3 AES with one key for everything, 4 not really
    std::string key;
    std::string plainly(const std::string& s, int number, int age) const;
    void plainly(Value& v, int number, int age) const;
    bool ready(std::string& why);
    mutable std::map<int, Value> kept;               // some that have been read lately
    mutable int packedWhich = -1; mutable std::string packed;
    mutable std::map<int, std::shared_ptr<Font>> fonts;

    bool parse(uint32_t at, Value& v) const;         // an object that starts there
    Value object(int n) const;
    Value follow(const Value& v) const;              // what it refers to, if it does
    Value get(const Value& d, const char* key) const { return follow(d[key]); }
    bool raw(const Value& v, std::string& out, size_t most) const;
    bool data(const Value& v, std::string& out, size_t most = 1500000) const;              // undone. False if it can't be, and then out's what it got to
    bool list(uint32_t at, int depth);
    bool search();                                   // goes through all of it, when the list's wrong
    bool find(int i, Value& page) const;
    std::shared_ptr<Font> font(const Value& ref) const;
    void run(const std::string& s, const Value& what, State& st, pages::Taker& to, int depth) const;
    void picture(const Value& x, const State& st, pages::Taker& to) const;
    friend struct Interpreter;
};
}
