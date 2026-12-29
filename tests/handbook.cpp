// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Psiren Studio's handbook (web/handbook.js): every Pascal example in it is compiled, and the BASIC ones are put together as a program,
// HANDBOOK.BAS, for the emulated Psion to run: handbook HANDBOOK.JS OUT. It also sees that no word of either language is left out.
#include <algorithm>
#include "../system/basic/tokens.h"
#include "../system/pascal/compiler.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <vector>
using std::string;
static string slurp(const string& f) { std::ifstream i(f, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }
static string swapped(string s, const string& a, const string& b) { for (size_t i = 0; (i = s.find(a, i)) != s.npos; i += b.size()) s.replace(i, a.size(), b); return s; }
static uint8_t latin1(const string& s, size_t& i) { const uint8_t c = uint8_t(s[i++]); if (c < 128) return c; const uint8_t d = uint8_t(s[i++]); return uint8_t(c << 6 | (d & 63)); }     // (that's as far as it goes)
static string lower(string s) { for (char& c : s) c = char(tolower(c)); return s; }

static const char MAIN[] = "Form Main\nLabel Label1\nButton Button1\nEdit Edit1\nMemo Memo1\nCheckBox CheckBox1\nRadioButton RadioButton1\nListBox ListBox1\nComboBox ComboBox1\n  Items=One|Two\nProgressBar ProgressBar1\nPaintBox PaintBox1\nTimer Timer1\n  Enabled=0\n";
static const char SECOND[] = "Form Form2\n  Width=360\n  Height=150\nButton Form2OK\n  Default=1\n  ModalResult=1\n";
static bool read(void*, const string& name, string& text) { const string n = lower(name); if (!n.ends_with(".frm")) return false; text = n == "form2.frm" ? SECOND : MAIN; return true; }

struct Code { string page, text; };
int main(int, char** a) {
    std::istringstream in(slurp(a[1]));
    std::vector<Code> pascal_, basic_;
    string l, page, words;
    int whose = 0, bad = 0;
    std::set<string> pages, links;
    bool begun = false;
    std::vector<Code>* now[3] = {nullptr, &pascal_, &basic_};
    for (bool more = false; std::getline(in, l);) {
        if (l.find("String.raw`") != l.npos) { begun = true; continue; }
        if (!begun) continue;
        if (l[0] == '`') break;
        words += l + "\n";
        if (l == "[pascal]" || l == "[basic]" || l == "[all]") { whose = l == "[pascal]" ? 1 : l == "[basic]" ? 2 : 0; more = false; continue; }
        if (l.compare(0, 2, "= ") == 0) { page = l.substr(2, l.find(" | ") - 2); pages.insert(lower(page)); more = false; continue; }
        if (l.compare(0, 4, "    ")) { more = false; continue; }
        if (!whose) { printf("%s: whose is this? %s\n", page.c_str(), l.c_str()); bad++; continue; }
        if (!more) now[whose]->push_back({page, ""});
        now[whose]->back().text += l.substr(4) + "\n";
        more = true;
    }
    // Pages that are pointed to have to be there.
    for (size_t i = 0; (i = words.find("see *", i)) != words.npos;) { i += 5; const string p = words.substr(i, words.find('*', i) - i); if (!pages.contains(lower(p))) { printf("there's no page called %s\n", p.c_str()); bad++; } }

    for (const Code& c : pascal_) {
        string t = c.text;
        const string first = lower(t.substr(0, 9));
        if (first.compare(0, 7, "program")) {
            const string top = "program T;\nuses Crt, Dos, Psiren, Forms;\n{$R Main.frm}\n{$R Form2.frm}\nvar N, I: Integer; S: string; R: Real; B: Boolean; Count: Integer;\n";
            t = first == "procedure" || !first.compare(0, 8, "function") ? top + t + "begin Main.Run end.\n" : top + "procedure Try;\nbegin\n" + t + "end;   // a note\nbegin Try end.\n";
        }
        pascal::Program p; pascal::Mistake m;
        if (!pascal::compile("T.pas", t, p, m, read)) { printf("%s: line %d, %s\n%s\n", c.page.c_str(), m.line, m.why.c_str(), t.c_str()); bad++; }
    }

    // Each of BASIC's in a PROC of its own, and what it defines with a name of its own too.
    string b = "REM > HANDBOOK\nLIBRARY \"FORMS\"\nPROCform(\"HANDBOOK\"):PROCform(\"FORM2\")\nN%=5:S$=\"Hello\":DIM A%(10)\nPROCrun(Main%)\nEND\nDEF PROCBegin\nLOCAL E%\nFOR E%=1 TO ", all, calls;
    int n = 0;
    for (const Code& c : basic_) {
        if (!c.text.compare(0, 3, "REM")) continue;  // a whole program
        const string k = std::to_string(++n);
        string t = c.text, does = t;
        if (!t.compare(0, 3, "DEF")) {
            does.clear();
            std::istringstream s(t);
            for (string x; std::getline(s, x);) if (!x.compare(0, 4, "DEF ")) {
                size_t e = x.find_first_of("( ", 8); string name = x.substr(4, e == x.npos ? e : e - 4);
                static const std::map<string, string> GIVEN = {{"PROCkeepscore", "(3)"}, {"PROCgreet", "(\"you\")"}, {"FNtax", "(5)"}};
                all += ""; t = swapped(t, name, name + "x" + k);
                const string call = name + "x" + k + (GIVEN.contains(name) ? GIVEN.at(name) : "");
                does += name.find("PaintBox") != name.npos ? "PROCdraw(PaintBox1%)\n" : "";
                does += name[0] == 'F' ? "R=" + call + "\n" : call + "\n";
            }
            all += t;
        }
        calls += "WHEN " + k + ":PROCtry" + k + "\n";
        all += "DEF PROCtry" + k + "\n" + does + "ENDPROC\n";
        printf("%d is in %s\n", n, c.page.c_str());
    }
    b += std::to_string(n) + ":PROCone(E%):NEXT\nF%=OPENOUT(\"ALLDONE.TXT\"):BPUT#F%,\"yes\":CLOSE#F%\nPROCclose(Main%)\nENDPROC\nDEF PROCone(E%)\nLOCAL ERROR\n"
         "ON ERROR LOCAL F%=OPENUP(\"ERRORS.TXT\"):IF F%=0 THEN F%=OPENOUT(\"ERRORS.TXT\") ELSE PTR#F%=EXT#F%\nIF ERR THEN BPUT#F%,STR$(E%)+\" \"+REPORT$+STR$(ERL):CLOSE#F%:ENDPROC\nCASE E% OF\n" + calls + "ENDCASE\nENDPROC\n" + all;
    const string out = a[2];
    string latin; for (size_t i = 0; i < b.size();) latin += char(latin1(b, i));
    std::ofstream(out + "/HANDBOOK.BAS", std::ios::binary) << basic::program(latin);
    std::ofstream(out + "/HANDBOOK.TXT", std::ios::binary) << b;
    std::ofstream(out + "/HANDBOOK.FRM") << swapped(MAIN, "Form Main\n", "Form Main\n  OnShow=Begin\n");
    std::ofstream(out + "/FORM2.FRM") << SECOND;
    std::ofstream(out + "/STUDIO.RUN") << "BASIC/HANDBOOK.BAS";

    // Every word of BASIC's, but for another spelling of one; and every one of the units' own.
    auto has = [&](const string& w) { const string x = lower(words), y = lower(w); for (size_t i = 0; (i = x.find(y, i)) != x.npos; i++) if (!basic::wordy(uint8_t(x[i ? i - 1 : 0])) && (y.back() == '$' || y.back() == '(' || !basic::wordy(uint8_t(x[i + y.size()])))) return true; return false; };
    for (auto& w : basic::WORDS) if (const string x = w.name; x != "COLOR" && !has(x.back() == '(' ? x.substr(0, x.size() - 1) : x)) { printf("BASIC's %s isn't in it\n", w.name); bad++; }
    const string units = slurp(string(a[3]));
    for (size_t i = 0, e; i < units.size(); i = e + 1) {
        e = std::min(units.find('\n', i), units.size());
        const string x = units.substr(i, e - i);
        if (x.find(";external;") == x.npos || x.find("Kit") != x.npos || x.find("Register") != x.npos) continue;
        const size_t f = x.find(' ') + 1; string w = x.substr(f, x.find_first_of("(:;", f) - f);
        if (w.back() == '_') w.pop_back();
        if (w == "RandomReal") continue;
        if (!has(w)) { printf("Pascal's %s isn't in it\n", w.c_str()); bad++; }
    }
    printf("%zu examples in Pascal, %zu in BASIC, %d wrong\n", pascal_.size(), basic_.size(), bad);
    return bad != 0;
}
