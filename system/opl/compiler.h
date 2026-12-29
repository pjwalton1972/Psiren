// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// OPL, as the Psion Series 5 has it. What it makes is just what a Series 5 makes, an .OPO, so that either can run the other's.
// How an .OPO is laid out, and what each code does, is from OpoLua (https://github.com/inseven/opolua), which is
// copyright (c) 2021-2026 Jason Morley and Tom Sutcliffe, under the MIT licence.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace opl {
struct Mistake { std::string why, file; int line = 0, column = 0; };
struct About { bool app = false; std::string name, caption; uint32_t uid = 0; int flags = 0; std::vector<std::string> icons; };          // from APP ... ENDA
using Reader = bool (*)(void* who, const std::string& name, std::string& text);
// False if there's a mistake in it. The name goes in what's made, and is empty for nothing.
bool compile(const std::string& name, const std::string& source, std::string& made, About& about, Mistake& m, Reader read = nullptr, void* who = nullptr);
uint32_t uidCheck(uint32_t a, uint32_t b, uint32_t c);
// The words there are, in capitals, for an editor. Null after the last.
const char* word(int n);
}
