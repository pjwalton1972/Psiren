// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// OPL's databases: tables of records, with one record at a time to look at or change. It reads the Psion's own files (their
// layout's from OpoLua, copyright (c) 2021-2026 Jason Morley and Tom Sutcliffe, MIT licence), and Series 3 ones, and writes a simpler sort.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace opl {
struct Field { std::string name; int type; bool known = true; };          // 0 %, 1 &, 2 a number, 3 words
struct Table { std::string name; std::vector<Field> fields; std::vector<std::string> records; };
struct File { std::string path; std::vector<Table> tables; bool foreign = false, changed = false; bool read(const std::string& d); std::string whole() const; Table* find(const std::string& n); };
struct Cell { double n = 0; std::string s; };
struct Spec { std::string file, table = "Table1", where; std::vector<std::string> fields; std::vector<std::pair<std::string, bool>> order; bool some = false; };
bool spec(const std::string& s, Spec& o);            // file, or file and SELECT ... FROM ...

struct View {
    std::shared_ptr<File> file; std::string table; bool onlyRead = false;
    struct Var { std::string name; int type, field; Cell now; };
    std::vector<Var> vars; std::vector<int> rows; int pos = 1;
    enum { LOOKING, CHANGED, INSERTING, MODIFYING } state = LOOKING;
    std::vector<std::string> before; std::vector<int> rowsBefore; bool trying = false;          // BEGINTRANS

    Table& t() const { return *file->find(table); }
    int choose(const Spec& s);                       // an error, or 0
    int go(int to);
    Var* var(const std::string& n);
    int add(bool replace);                           // APPEND, and PUT after INSERT; or UPDATE
    int put();
    int erase();
    int find(const std::string& what, int from, int count, int how);
    bool eof() const { return pos > int(rows.size()); }
private:
    std::string pack(const std::string* was) const;
};
bool like(const std::string& s, const std::string& pattern, bool exact = false);          // with * and ?
}
