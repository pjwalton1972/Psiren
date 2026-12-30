// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// What the Psion's own programs kept, for ours to have. True if there's anything new, which is still to be saved.
#pragma once
#include <string>
class Fat;
namespace calendar { class Diary; }
namespace vcard { struct Book; }
namespace cardfile { struct Index; }
bool bringAgenda(Fat& card, calendar::Diary& diary, int today);
bool bringContacts(Fat& card, vcard::Book& book);
const char* readData(Fat& card, const std::string& folder, const std::string& name, cardfile::Index& to);      // or why not
