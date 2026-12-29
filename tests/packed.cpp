// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Apps in one file: packed and unpacked, damaged ones refused, and two made for running on the emulated Psion: packed FOLDER-OF-BASIC OUT.
#include "../system/apps.h"
#include "../system/ui.h"
#include "../system/basic/tokens.h"
#include "../system/pascal/examples.h"
#include <cstdio>
#include <fstream>
#include <iterator>

static int wrong = 0;
static void is(bool ok, const char* what) { if (!ok) { printf("wrong: %s\n", what); wrong++; } }
static std::string all(const std::string& n) { std::ifstream f(n, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static void put(const std::string& n, const std::string& s) { std::ofstream(n, std::ios::binary) << s; }

int main(int, char** v) {
    const std::string in = std::string(v[1]) + "/", out = std::string(v[2]) + "/";
    app::App a, b;
    std::string t;
    for (int y = 0; y < app::SIDE; y++) { for (int x = 0; x < app::SIDE; x++) t += ".-+#"[(x + y) & 3]; t += '\n'; }
    is(app::icon(t, a.icon) && app::iconText(a.icon) == t, "an icon there and back");
    uint8_t none[app::ICON];
    is(!app::icon("....\n....\n", none), "an empty icon");
    a.hasIcon = true; a.language = 'B';
    a.files = {{"FORMTEST.BAS", all(in + "FORMTEST.BAS")}, {"formtest.frm", all(in + "FORMTEST.FRM")}, {"TWOTEST.FRM", all(in + "TWOTEST.FRM")}, {"Lib.bas", basic::program(all(in + "LIB.BAS"))}};
    is(!a.files[0].second.empty() && !a.files[2].second.empty(), "the files to begin with");
    const std::string s = app::pack(a);
    is(app::unpack(s, b) && b.files == a.files && b.language == 'B' && b.hasIcon && !memcmp(a.icon, b.icon, app::ICON), "a whole app");
    is(app::file(b, "FormTest.FRM") && app::file(b, "LIB", ".bas") && !app::file(b, "nothing"), "finding a file in it");
    is(app::head(s.substr(0, app::BEFORE), b) && b.hasIcon, "its icon from the beginning alone");
    for (size_t n = 0; n < s.size(); n += n < 400 ? 1 : 97) { app::App c; is(!app::unpack(s.substr(0, n), c), "one that's cut short"); }
    is(app::isApp("Tea.app") && app::isApp("TEA.APP") && !app::isApp(".app") && !app::isApp("app"), "names");
    put(out + "FORMTEST.APP", s);
    // Pascal's, from a compiler that isn't this one: it's made again from what's with it.
    a.language = 'P'; a.files = {{"Late.KPP", "KBPAS001 but not this one's"},
        {"Late.pas", "program Late;\nuses Forms, More;\n{$R Late.frm}\nvar i: Integer;\nbegin\n  i := Extra(5);\n  Main.Caption := 'x';\n  i := i div (i - 7)\nend.\n"},
        {"More.pas", "unit More;\ninterface\nfunction Extra(n: Integer): Integer;\nimplementation\nfunction Extra(n: Integer): Integer;\nbegin Extra := n + 2 end;\nend.\n"},
        {"Late.frm", "Form Main\n  Text=Late\n"}};
    put(out + "LATE.APP", app::pack(a));
    put(out + "1/STUDIO.RUN", "APPS/FORMTEST.APP"); put(out + "2/STUDIO.RUN", "APPS/LATE.APP");
    printf("%d wrong\n", wrong);
    return wrong != 0;
}
