// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "games.h"
#include "apps.h"
#include "ui.h"

namespace games {
namespace {
#include "games/games.inc"
const struct Game { const char* name; char language; const char *icon, *main, *text, *with, *more; } GAMES[] = {
    {"Patience", 'P', PATIENCE_ICN, "Patience.pas", PATIENCE_PAS, "Cards.pas", CARDS_PAS},
    {"FreeCell", 'P', FREECELL_ICN, "FreeCell.pas", FREECELL_PAS, "Cards.pas", CARDS_PAS},
    {"Mines", 'O', MINES_ICN, "Mines.opl", MINES_OPL, nullptr, nullptr}};
std::string lines(const char* t) { std::string s; for (; *t; t++) { if (*t == '\n') s += '\r'; s += *t; } return s; }
}

// They're made into programs the first time that each is started, and kept that way.
std::vector<Shortcut> put(Fat& files) {
    std::vector<Shortcut> l;
    files.makeFolder("APPS", ui::now().dos);
    for (auto& g : GAMES) {
        app::App a;
        a.language = g.language; a.hasIcon = app::icon(g.icon, a.icon);
        a.files.emplace_back(g.main, lines(g.text));
        if (g.with) a.files.emplace_back(g.with, lines(g.more));
        const std::string n = std::string(g.name) + ".APP";
        if (!files.write("APPS", n, app::pack(a), ui::now().dos)) return {};
        l.push_back({g.name, "APPS/" + n, Shortcut::APP});
    }
    return l;
}

int sources(Fat& files, const char* folder) {
    int n = 0;
    std::string s;
    auto one = [&](const char* name, const char* text) { if (!files.read(folder, name, s) && files.write(folder, name, lines(text), ui::now().dos)) n++; };
    for (auto& g : GAMES) if ((g.language == 'O') == (folder[0] == 'O')) { one(g.main, g.text); if (g.with) one(g.with, g.more); }
    return n;
}
}
