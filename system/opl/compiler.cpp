// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "compiler.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

namespace opl {
namespace {
#include "codes.inc"
using std::string;
constexpr int NONE = -1;

const char* const KEYS[] = {"INCLUDE", "CONST", "DECLARE", "EXTERNAL", "APP", "CAPTION", "ICON", "FLAGS", "ENDA", "OPX", "END", "BYREF", "PROC", "ENDP", "LOCAL", "GLOBAL", "IF", "ELSEIF", "ELSE",
    "ENDIF", "AND", "OR", "NOT", "WHILE", "ENDWH", "DO", "UNTIL", "BREAK", "CONTINUE", "GOTO", "VECTOR", "ENDV", "TRAP", "ONERR", "ON", "OFF", "RETURN"};
enum Kind : uint8_t { INCLUDE, CONST, DECLARE, EXTERNAL, APP, CAPTION, ICON, FLAGS, ENDA, OPX, END, BYREF, PROC, ENDP, LOCAL, GLOBAL, IF, ELSEIF, ELSE, ENDIF, AND, OR, NOT, WHILE, ENDWH, DO, UNTIL,
    BREAK, CONTINUE, GOTO, VECTOR, ENDV, TRAP, ONERR, ON, OFF, RETURN, NAME, LABEL, NUMBER, STRING, DYNAMIC, EOS, COLON, SEMI, COMMA, OPEN, CLOSE, PERCENT, HASH, EQ, NE, LT, LE, GT, GE, ADD, SUB, MUL, DIV, POW,
    CALL, MINUS, NOTHING };
const char* const TRAPS = " APPEND UPDATE BACK NEXT LAST FIRST POSITION USE CREATE OPEN OPENR CLOSE DELETE MODIFY INSERT PUT CANCEL COPY ERASE RENAME LOPEN LCLOSE LOADM UNLOADM MKDIR RMDIR EDIT INPUT GSAVEBIT GCLOSE GUSE GUNLOADFONT GFONT GPATT GCOPY RAISE ";

struct Token { Kind kind; string text; int line, column; };
struct Node { Kind kind; char type = 0, with = 0; bool percent = false, brackets = false; string text; int line = 0, column = 0, a = NONE, b = NONE; std::vector<int> args; };
struct Var { string name; char type; bool array = false, outside = false; int count = 0, most = 0; uint32_t at = 0; };
struct Proc { string name, args; char type; int opx = NONE, fn = 0; bool opxProc = false, defined = false; };
struct Opx { string name; uint32_t uid; int version; int used = NONE; };
struct Const { Kind kind; string text; };

const Word* word_(const string& s) {
    int lo = 0, hi = int(sizeof WORDS / sizeof *WORDS) - 1;
    while (lo <= hi) { const int m = (lo + hi) / 2, c = strcmp(WORDS[m].name, s.c_str()); if (!c) return &WORDS[m]; if (c < 0) lo = m + 1; else hi = m - 1; }
    return nullptr;
}
char typeOf(string n) { if (!n.empty() && n.back() == ':') n.pop_back(); const char c = n.empty() ? 0 : n.back(); return c == '%' || c == '&' || c == '$' ? c : 'f'; }
int data(char t) { return t == '%' ? 0 : t == '&' ? 1 : t == 'f' ? 2 : 3; }
int size(char t) { return t == '%' ? 2 : t == '&' ? 4 : t == 'f' ? 8 : 0; }
int at_(char t) { return data(t); }              // which of four codes in a row
bool isProc(const string& n) { return n.size() > 1 && n.back() == ':'; }
bool isField(const string& n) { return n.size() > 2 && n[1] == '.'; }

struct Number { char type; double d; int64_t i; };
Number number(const string& s) {
    const char* p = s.c_str(); bool minus = *p == '-'; if (minus) p++;
    Number n{'%', 0, 0};
    if (*p == '&') { n.type = '&'; n.i = int32_t(strtoul(p + 1, nullptr, 16)); }
    else if (*p == '$') n.i = int16_t(strtoul(p + 1, nullptr, 16));
    else if (*p == '%') n.i = uint8_t(p[1]);
    else if (strpbrk(p, ".eE")) n = {'f', strtod(p, nullptr), 0};
    else {
        const double d = strtod(p, nullptr), v = minus ? -d : d;
        if (v >= -2147483648.0 && v <= 2147483647.0) { n.i = int64_t(d); n.type = v >= -32768 && v <= 32767 ? '%' : '&'; } else n = {'f', d, 0};
    }
    if (n.type != 'f') n.d = double(n.i);
    if (minus) { n.i = -n.i; n.d = -n.d; }
    return n;
}

struct Compiler {
    Mistake& m; Reader read; void* who; About& about;
    Compiler(Mistake& m, Reader r, void* w, About& a) : m(m), read(r), who(w), about(a) {}
    string file; bool bad = false;
    std::vector<Token> t; size_t p = 0;
    std::vector<Node> n;
    std::map<string, Const> consts;
    std::map<string, Proc> procs;
    std::vector<Opx> opxs; std::vector<int> opxUsed;
    std::set<string> oddly;
    bool strict = false, trap = false;

    int fail(const string& why, int line, int column) { if (!bad) { bad = true; m = {why, file, line, column}; } p = t.empty() ? 0 : t.size() - 1; return 0; }
    int fail(const string& why) { return fail(why, now().line, now().column); }
    int failAt(int node, const string& why) { return fail(why, n[size_t(node)].line, n[size_t(node)].column); }

    // ---- words. There's always an EOS at the end, and once something's wrong that's where it stays.
    const Token& now() { return t[p]; }
    const Token& after() { return t[p + 1 < t.size() ? p + 1 : p]; }
    Kind kind() { return t[p].kind; }
    void go() { if (p + 1 < t.size()) p++; }
    bool atEnd() { return p + 1 >= t.size(); }
    bool eos() { return kind() == EOS || kind() == COLON; }
    bool stop() { const Kind k = kind(); return eos() || k == COMMA || k == CLOSE || k == SEMI; }
    bool want(Kind k, const char* what) { if (kind() == k) return true; if (!bad) fail(string(what) + " should be here"); return false; }
    void take(Kind k, const char* what) { if (want(k, what)) go(); }

    static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
    static bool digit(char c) { return c >= '0' && c <= '9'; }
    void lex(const string& s) {
        t.clear(); p = 0;
        int line = 1; size_t start = 0, i = 0;
        auto add = [&](Kind k, string x) { t.push_back({k, std::move(x), line, int(i - start) + 1}); };
        const size_t z = s.size();
        auto c = [&](size_t k) { return k < z ? s[k] : '\0'; };
        while (i < z && !bad) {
            const char h = s[i]; size_t j = i + 1;
            if (h == '\n' || (h == '\r' && c(i + 1) != '\n') || h == '\x06' || h == '\x07') { add(EOS, ""); line++; start = i = j; continue; }
            if (h == ' ' || h == '\t' || h == '\r' || h == '\0') { i = j; continue; }
            if (digit(h) || (h == '.' && digit(c(j)))) {
                j = i; while (digit(c(j))) j++;
                if (c(j) == '.') { j++; while (digit(c(j))) j++; }
                if ((c(j) | 32) == 'e' && (digit(c(j + 1)) || ((c(j + 1) == '+' || c(j + 1) == '-') && digit(c(j + 2))))) { j += 2; while (digit(c(j))) j++; }
                add(NUMBER, s.substr(i, j - i));
            } else if ((h == '$' || h == '&') && isxdigit(uint8_t(c(j)))) { while (isxdigit(uint8_t(c(j)))) j++; add(NUMBER, s.substr(i, j - i)); }
            else if (h == '%') { if (uint8_t(c(j)) > ' ' && !strchr("),:;+-*/<>=", c(j))) { j++; add(NUMBER, s.substr(i, 2)); } else add(PERCENT, "%"); }
            else if (h == '"') {
                string x;
                for (;; j++) { if (j >= z || c(j) == '\n' || c(j) == '\r') { t.push_back({EOS, "", line, int(i - start) + 1}); fail("There's no \" at the end of this", line, int(i - start) + 1); return; } if (c(j) == '"') { if (c(j + 1) != '"') break; j++; } x += c(j); }
                j++; add(STRING, x);
            } else if (letter(h)) {
                if (c(j) == '.' && letter(c(j + 1))) j++;
                while (letter(c(j)) || digit(c(j))) j++;
                if (j - i == 3 && (h | 32) == 'r' && (s[i + 1] | 32) == 'e' && (s[i + 2] | 32) == 'm' && (uint8_t(c(j)) <= ' ')) { while (j < z && c(j) != '\n' && c(j) != '\r') j++; i = j; continue; }
                if (c(j) == '%' || c(j) == '&' || c(j) == '$') j++;
                string x = s.substr(i, j - i);
                for (char& q : x) if (q >= 'a' && q <= 'z') q = char(q - 32);
                int key = NONE;
                for (int k = 0; k <= RETURN; k++) if (x == KEYS[k]) { key = k; break; }
                const bool odd = key != NONE && c(j) == ':' && ((!t.empty() && t.back().kind == PROC) || oddly.count(x));          // PROC next:
                if (odd) oddly.insert(x);
                if (key != NONE && !odd && !(c(j) == ':' && c(j + 1) == ':')) add(Kind(key), x);
                else if (c(j) == ':' && c(j + 1) == ':') { add(LABEL, x); j += 2; }
                else { if (c(j) == ':') { x += ':'; j++; } add(NAME, x); }
            } else {
                const char d = c(j);
                Kind k = NOTHING;
                switch (h) {
                case '<': k = d == '>' ? NE : d == '=' ? LE : LT; j += k != LT; break;
                case '>': k = d == '=' ? GE : GT; j += k != GT; break;
                case '=': k = EQ; break; case '+': k = ADD; break; case '-': k = SUB; break; case '/': k = DIV; break;
                case '*': k = d == '*' ? POW : MUL; j += k == POW; break;
                case ':': k = COLON; break; case ';': k = SEMI; break; case ',': k = COMMA; break; case '(': k = OPEN; break; case ')': k = CLOSE; break; case '#': k = HASH; break;
                case '@': k = DYNAMIC; if (d == '%' || d == '&' || d == '$') j++; break;
                }
                if (k == NOTHING) { t.push_back({EOS, "", line, 1}); fail(string("OPL has nothing that begins with ") + h, line, int(i - start) + 1); return; }
                add(k, s.substr(i, j - i));
            }
            i = j;
        }
        add(EOS, ""); add(EOS, "");
    }

    // ---- sums
    int node(Kind k, const Token& w) { Node x; x.kind = k; x.text = w.text; x.line = w.line; x.column = w.column; n.push_back(std::move(x)); return int(n.size()) - 1; }
    static int level(Kind k) { switch (k) { case AND: case OR: return 1; case EQ: case NE: case LT: case LE: case GT: case GE: return 2; case ADD: case SUB: return 3; case MUL: case DIV: return 4; case NOT: return 5; case MINUS: return 6; case POW: return 7; case HASH: return 8; default: return 0; } }
    int deep = 0;
    int sum(int least) {
        if (++deep > 60) { fail("This is too complicated"); deep--; return node(NUMBER, {NUMBER, "0", 0, 0}); }
        const Token w = now();
        int l;
        const Kind u = w.kind == SUB ? MINUS : w.kind;
        if (u == MINUS || u == NOT || u == HASH) { go(); l = node(u, w); const int b = sum(level(u)); n[size_t(l)].b = b; }
        else l = one();
        while (!bad && !stop()) {
            const Token o = now(); const int v = level(o.kind);
            if (o.kind == PERCENT) { n[size_t(l)].percent = true; go(); continue; }
            if (!v || o.kind == NOT || o.kind == HASH) { fail("There should be a sign, or the end of the line, before this"); break; }
            if (v < least) break;
            go();
            const int r = sum(o.kind == POW ? v : v + 1), x = node(o.kind, o);
            n[size_t(x)].a = l; n[size_t(x)].b = r; l = x;
            if (kind() == PERCENT) { n[size_t(r)].percent = true; go(); }
        }
        deep--; return l;
    }
    int one() {
        const Token w = now();
        if (w.kind == OPEN) { go(); const int x = sum(1); take(CLOSE, "A )"); return x; }
        if (w.kind != NAME && w.kind != NUMBER && w.kind != STRING && w.kind != DYNAMIC && w.kind != OFF) { fail(stop() ? "Something's missing here" : w.text + " can't be here"); return node(NUMBER, {NUMBER, "0", w.line, w.column}); }
        const int x = node(w.kind, w); go();
        if (kind() == OPEN && (w.kind == NAME || w.kind == DYNAMIC)) {
            go(); auto a = list(); take(CLOSE, "A )");
            if (w.kind == NAME) n[size_t(x)].kind = CALL;
            n[size_t(x)].brackets = true;
            if (w.kind == DYNAMIC) {
                if (a.size() != 1 || n[size_t(a[0])].type != '$') { failAt(x, "@ needs a procedure's name, in brackets"); return x; }
                take(COLON, "A :");
                if (kind() == OPEN) { go(); for (int b : list()) a.push_back(b); take(CLOSE, "A )"); }
            }
            n[size_t(x)].args = std::move(a);
        } else if (w.kind == DYNAMIC) fail("A ( should be here");
        return x;
    }
    int expression() { const int x = sum(1); if (!bad) typed(x); return x; }
    std::vector<int> list() { std::vector<int> l; if (stop()) return l; for (;;) { l.push_back(expression()); if (kind() != COMMA || bad) return l; go(); } }
    char typed(int i) {
        Node x = n[size_t(i)];
        if (x.type) return x.type;
        char type, with = 0;
        const bool percent = x.b != NONE && n[size_t(x.b)].percent;
        if (percent) { if (x.a != NONE) typed(x.a); typed(x.b); type = with = 'f'; }
        else if (x.kind == HASH) { with = typed(x.b); type = '&'; }
        else if (x.b != NONE) {
            const char b = typed(x.b), a = x.a == NONE ? b : typed(x.a);
            with = data(a) > data(b) ? a : b;
            if (with == '$' && a != b) failAt(i, "Words and numbers can't be put together like this");
            type = x.kind == NOT || level(x.kind) == 2 ? '%' : with;
        }
        else if (x.kind == STRING) type = '$';
        else if (x.kind == NUMBER) type = number(x.text).type;
        else { const Word* w = word_(x.text); type = w && w->result != ' ' ? w->result : typeOf(x.text); }
        n[size_t(i)].type = type; n[size_t(i)].with = with;
        return type;
    }

    // ---- the procedure that's being made
    struct Later { size_t at; char what; string name; int line, column, base; };
    struct Sub { string name; int count; uint32_t at; };
    struct Made { string name, head, code; int line; };
    std::vector<Made> made;
    string code; std::vector<Later> later;
    std::vector<Var> locals, globals, args, others; std::map<string, Var> declared;
    std::vector<Sub> subs; std::map<string, int> labels;
    std::vector<int> stack; int deepNow = 0, deepMost = 0;

    void b(int v) { code += char(v); }
    void h(int v) { b(v); b(v >> 8); }
    // TRAP's own code goes just before the command that it's for, after whatever's worked out for it.
    void op(int o) { if (trap) { trap = false; b(O_Trap); } if (o >= 256) { b(O_NextOpcodeTable); b(o - 256); } else b(o); }
    void l4(int64_t v) { h(int(v)); h(int(v >> 16)); }
    void f8(double d) { char c[8]; memcpy(c, &d, 8); code.append(c, 8); }
    void str(const string& s) { b(int(s.size())); code += s; }
    void push(char ty) { const int z = ty == 'A' ? 6 : size(ty); stack.push_back(z); deepNow += z; if (deepNow > deepMost) deepMost = deepNow; }
    void pop(size_t k = 1) { while (k-- && !stack.empty()) { deepNow -= stack.back(); stack.pop_back(); } }
    void later_(char what, const string& name, int line, int column, int base = -1) { h(0x7FFF); later.push_back({code.size() - 2, what, name, line, column, base < 0 ? int(code.size()) - 3 : base}); }

    Var* find(const string& name, bool array, int at) {
        for (auto* l : {&locals, &globals}) for (Var& v : *l) if (v.name == name) { if (v.array != array) failAt(at, name + (array ? " isn't an array" : " is an array, so it needs brackets")); return &v; }
        for (Var& v : args) if (v.name == name) { if (array) failAt(at, name + " isn't an array"); return &v; }
        for (Var& v : others) if (v.name == name) { if (v.array != array) failAt(at, name + " is used both with brackets and without"); return &v; }
        if (name.size() > 32) failAt(at, "The name's too long: 32 letters is the most");
        auto d = declared.find(name);
        if (d == declared.end() ? strict : d->second.array != array) failAt(at, d == declared.end() ? "There's no " + name : name + " isn't what EXTERNAL said it was");
        Var v; v.name = name; v.type = typeOf(name); v.array = array; v.outside = true; others.push_back(v);
        return &others.back();
    }
    // Its address, or what's in it, put on the stack. An array's number is there already.
    void variable(const Var& v0, int at, bool right) {
        const Var v = v0;
        b((v.array ? v.outside ? 0x18 : 0x10 : v.outside ? 8 : 0) + (right ? 0 : 4) + at_(v.type));
        later_('v', v.name, n[size_t(at)].line, n[size_t(at)].column);
        if (v.array) pop();
        push(right ? v.type : 'A');
    }
    void address(int at, int index = NONE) {
        const Var v = *find(n[size_t(at)].text, n[size_t(at)].brackets, at);
        if (v.array) { if (index == NONE) { b(O_StackByteAsWord); b(1); push('%'); } else emit(index, '%'); }
        variable(v, at, false);
        b(O_CallFunction); b(v.type == '$' ? F_SAddr : F_Addr);
    }
    void literal(char ty, const Number& x) {
        if (ty == '%') { if (x.i >= -128 && x.i <= 127) { b(O_StackByteAsWord); b(int(x.i)); } else { b(O_ConstantInt); h(int(x.i)); } }
        else if (ty == '&') { if (x.i >= -128 && x.i <= 127) { b(O_StackByteAsLong); b(int(x.i)); } else if (x.i >= -32768 && x.i <= 32767) { b(O_StackWordAsLong); h(int(x.i)); } else { b(O_ConstantLong); l4(x.i); } }
        else { b(O_ConstantFloat); f8(x.d); }
        push(ty);
    }
    void text(const string& s, int at) { if (s.size() > 255) failAt(at, "255 letters is the most"); b(O_ConstantString); str(s); push('$'); }

    void emit(int i, char want) {
        if (bad || i == NONE) return;
        const Node x = n[size_t(i)];
        if (strchr("AIJKLDEST", want)) { if (x.kind == HASH) emit(x.b, '&'); else address(i); return; }
        if (strchr("ilds", want)) { variable(*find(x.text, false, i), i, false); return; }
        if (x.kind == HASH) { failAt(i, "# is only for giving an address to something that wants a variable"); return; }
        if (x.b != NONE) {
            if (x.a != NONE && n[size_t(x.a)].percent) { failAt(x.a, "The % has to be on what's after the sign"); return; }
            const char w = x.with;
            if (x.a != NONE) emit(x.a, w);
            emit(x.b, w);
            const int k = at_(w); int o = 0;
            if (n[size_t(x.b)].percent) switch (x.kind) { case LT: o = O_PercentLessThan; break; case GT: o = O_PercentGreaterThan; break; case ADD: o = O_PercentAdd; break; case SUB: o = O_PercentSubtract; break; case MUL: o = O_PercentMultiply; break; case DIV: o = O_PercentDivide; break; default: break; }
            else {
                switch (x.kind) { case EQ: o = 0x40; break; case NE: o = 0x44; break; case LT: o = 0x30; break; case LE: o = 0x34; break; case GT: o = 0x38; break; case GE: o = 0x3C; break; case ADD: o = 0x48; break;
                    case SUB: o = 0x4C; break; case MUL: o = 0x50; break; case DIV: o = 0x54; break; case POW: o = 0x58; break; case AND: o = 0x5C; break; case OR: o = 0x60; break; case NOT: o = 0x64; break; case MINUS: o = 0x68; break; default: break; }
                if (w == '$' && (o > 0x48 || !o)) o = 0; else o += k;
            }
            if (!o) { failAt(i, w == '$' ? "That can't be done to words" : "That can't be done with a percentage"); return; }
            b(o); pop(x.a == NONE ? 1 : 2); push(x.type);
        }
        else if (x.kind == NUMBER) literal(x.type, number(x.text));
        else if (x.kind == STRING) text(x.text, i);
        else if (x.kind == DYNAMIC) {
            emit(x.args[0], '$');
            for (size_t k = 1; k < x.args.size(); k++) { const char ty = n[size_t(x.args[k])].type; emit(x.args[k], ty); b(O_StackByteAsWord); b(data(ty)); push('%'); }
            b(O_CallProcByStringExpr); b(int(x.args.size()) - 1); b(x.type == 'f' ? 0 : x.type); pop(1 + (x.args.size() - 1) * 2); push(x.type);
        }
        else if (const Word* w = word_(x.text)) { if (w->result == ' ') { failAt(i, x.text + " doesn't give anything back"); return; } function(i, *w); }
        else if (auto c = consts.find(x.text); c != consts.end()) {
            if (x.type == '$') { if (c->second.kind != STRING) failAt(i, x.text + " isn't words"); text(c->second.text, i); }
            else { if (c->second.kind == STRING) failAt(i, x.text + " isn't a number"); Number v = number(c->second.text); if (x.type != 'f' && v.type == 'f') v.i = int64_t(v.d); literal(x.type, v); }
        }
        else if (isProc(x.text)) call(i);
        else if (isField(x.text)) { text(x.text.substr(2), i); b(O_FieldRightSideInt + at_(x.type)); b(x.text[0] - 'A'); pop(); push(x.type); }
        else {
            const Var v = *find(x.text, x.brackets, i);
            if (x.brackets) { if (x.args.size() != 1) { failAt(i, x.text + " needs one number in its brackets"); return; } emit(x.args[0], '%'); }
            variable(v, i, true);
        }
        if (x.type != want && !bad) {
            static const uint8_t TO[3][3] = {{0, O_IntToLong, O_IntToFloat}, {O_LongToInt, 0, O_LongToFloat}, {O_FloatToInt, O_FloatToLong, 0}};
            if (x.type == '$' || want == '$') { failAt(i, want == '$' ? "This should be words, not a number" : "This should be a number, not words"); return; }
            b(TO[data(x.type)][data(want)]); pop(); push(want);
        }
    }
    void call(int i) {
        const Node x = n[size_t(i)];
        const string name = x.text.substr(0, x.text.size() - 1);
        auto d = procs.find(name);
        if (d == procs.end() && strict) { failAt(i, "There's no procedure " + x.text + " (DECLARE EXTERNAL is on)"); return; }
        if (d != procs.end()) fits(x.args, d->second.args, 0, i);
        if (bad) return;
        const bool opx = d != procs.end() && d->second.opxProc;
        if (!opx) {
            size_t k = 0; while (k < subs.size() && subs[k].name != name) k++;
            if (k == subs.size()) subs.push_back({name, int(x.args.size()), 0});
            else if (subs[k].count != int(x.args.size())) { failAt(i, x.text + " had a different number of things in its brackets before"); return; }
        }
        for (size_t k = 0; k < x.args.size(); k++) {
            const char ty = d != procs.end() ? d->second.args[k] : n[size_t(x.args[k])].type;
            emit(x.args[k], ty);
            if (!opx) { b(O_StackByteAsWord); b(data(ty)); push('%'); }
        }
        if (opx) {
            Opx& o = opxs[size_t(d->second.opx)];
            if (o.used == NONE) { o.used = int(opxUsed.size()); opxUsed.push_back(d->second.opx); }
            op(O_CallOpxFunc); b(o.used); h(d->second.fn); pop(x.args.size());
        } else { b(O_RunProcedure); later_('p', name, x.line, x.column); pop(x.args.size() * 2); }
        push(x.type);
    }
    void fits(const std::vector<int>& a, const string& w, unsigned counts, int at) {
        if (counts ? !(a.size() < 16 && counts >> a.size() & 1) : a.size() != w.size()) {
            string s = std::to_string(w.size());
            if (counts) { s.clear(); for (int k = 0, left = __builtin_popcount(counts); k < 16; k++) if (counts >> k & 1) { left--; s += std::to_string(k) + (left > 1 ? ", " : left ? " or " : ""); } }
            failAt(at, n[size_t(at)].text + " needs " + s + (s == "1" ? " thing, not " : " things, not ") + std::to_string(a.size())); return;
        }
        for (size_t k = 0; k < a.size() && !bad; k++) {
            const Node& x = n[size_t(a[k])]; const char c = w[k];
            const bool to = strchr("AIJKLDEST", c), simple = strchr("ilds", c);
            if (!to && !simple) { if ((c == '$') != (x.type == '$')) failAt(a[k], c == '$' ? "This should be words, not a number" : "This should be a number, not words"); continue; }
            if (to && x.kind == HASH) continue;
            const bool array = strchr("JKET", c), var = (x.kind == NAME || (x.kind == CALL && x.args.empty())) && !word_(x.text) && !isProc(x.text) && !isField(x.text);
            const char ty = strchr("IJi", c) ? '%' : strchr("LKl", c) ? '&' : strchr("DEd", c) ? 'f' : '$';
            if (!var || (c != 'A' && (x.type != ty || array != x.brackets))) failAt(a[k], string("This should be ") + (c == 'A' ? "a variable" : array ? ty == '%' ? "an array, like a%()" : ty == '&' ? "an array, like a&()" : ty == '$' ? "an array, like a$()" : "an array, like a()"
                : ty == '%' ? "a variable that ends with %" : ty == '&' ? "a variable that ends with &" : ty == '$' ? "a variable that ends with $" : "a variable for numbers, with no sign at its end"));
        }
    }
    void function(int i, const Word& w) {
        const Node x = n[size_t(i)]; const string& s = x.text;
        if (x.brackets && x.args.empty()) { failAt(i, s + " doesn't have brackets when there's nothing in them"); return; }
        auto done = [&](int f, int count = -1) { b(O_CallFunction); b(f); if (count >= 0) b(count); pop(x.args.size()); push(w.result); };
        if (w.special == 'N') { fits(x.args, w.args, w.counts, i); for (size_t k = 0; k < x.args.size(); k++) emit(x.args[k], w.args[k]); done(w.code, w.counts ? int(x.args.size()) : -1); return; }
        auto all = [&](const char* a, unsigned counts = 0) { fits(x.args, a, counts, i); for (size_t k = 0; k < x.args.size() && !bad; k++) emit(x.args[k], a[k]); };
        if (s == "ADDR") {
            if (x.args.size() != 1 || (n[size_t(x.args[0])].kind != NAME && n[size_t(x.args[0])].kind != CALL) || n[size_t(x.args[0])].args.size() > 1) { failAt(i, "ADDR needs one variable"); return; }
            const Node& v = n[size_t(x.args[0])]; address(x.args[0], v.args.empty() ? NONE : v.args[0]); return;
        }
        if (s == "GCREATE") { all("%%%%%%", 0x60); done(x.args.size() == 6 ? F_gCreateEnhanced : F_gCreate); return; }
        if (s == "GCREATEBIT") { all("%%%", 0xC); done(F_gCreateBit, int(x.args.size())); return; }
        if (s == "MENU") { if (x.args.empty()) done(F_Menu); else { all("I"); done(F_MenuWithMemory); } return; }
        if (s == "IOOPEN") { if (x.args.size() == 3 && n[size_t(x.args[1])].type == '$') { all("I$%"); done(F_IoOpen); } else { all("I&%"); done(F_IoOpenUnique); } return; }
        if (s == "MPOPUP") {
            if (x.args.size() < 5 || !(x.args.size() & 1)) { failAt(i, "mPOPUP needs across%, down%, corner%, and then a name and a key for each choice"); return; }
            string a = "%%%"; while (a.size() < x.args.size()) a += "$%";
            all(a.c_str()); done(F_mPopup, int(x.args.size())); return;
        }
        const int f = s == "MAX" ? F_Max : s == "MIN" ? F_Min : s == "MEAN" ? F_Mean : s == "STD" ? F_Std : s == "SUM" ? F_Sum : F_Var;
        if (x.args.size() == 2 && n[size_t(x.args[0])].kind == CALL && n[size_t(x.args[0])].args.empty()) {
            fits(x.args, "E%", 0, i); if (bad) return;
            b(O_StackByteAsWord); b(1); push('%'); variable(*find(n[size_t(x.args[0])].text, true, x.args[0]), x.args[0], false);
            emit(x.args[1], '%'); done(f, 0);
        } else {
            if (x.args.empty()) { failAt(i, s + " needs some numbers"); return; }
            for (int a : x.args) emit(a, 'f');
            done(f, int(x.args.size()));
        }
    }

    // ---- commands
    void command(const Word& w) {
        const Token c = now(); const string& s = c.text; const int self = node(NAME, c);
        auto onOff = [&](int o) { go(); if (kind() != ON && kind() != OFF) { fail("ON or OFF should be here"); return; } op(o); b(kind() == ON); go(); };
        if (w.special == 'N') {
            go(); auto a = list(); fits(a, w.args, w.counts, self);
            for (size_t k = 0; k < a.size() && !bad; k++) emit(a[k], w.args[k]);
            op(w.code);
            if (w.counts) b(w.rule == 10 ? a.size() == 4 : w.rule == 11 ? a.size() == 5 : int(a.size()) - (w.rule - 1));
            pop(a.size()); return;
        }
        if (s == "PRINT" || s == "LPRINT" || s == "GPRINT") {
            const bool g = s[0] == 'G'; const int o = g ? O_gPrintWord : s[0] == 'L' ? O_LPrintInt : O_PrintInt, space = g ? O_gPrintSpace : s[0] == 'L' ? O_LPrintSpace : O_PrintSpace;
            bool more = false; go();
            while (!eos() && !bad) {
                more = false;
                if (kind() == COMMA || kind() == SEMI) { if (kind() == COMMA) b(space); more = true; go(); continue; }
                const int x = expression(); if (bad) return;
                emit(x, n[size_t(x)].type); b(o + at_(n[size_t(x)].type)); pop();
                if (kind() == CLOSE) { fail("There's no ( for this"); return; }
                if (kind() == COMMA) b(space);
                more = !eos(); if (more) go();
            }
            if (!more && !g) b(s[0] == 'L' ? O_LPrintCarriageReturn : O_PrintCarriageReturn);
            return;
        }
        if (s == "ESCAPE") return onOff(O_Escape);
        if (s == "LOCK") return onOff(O_Lock);
        if (s == "GVISIBLE") return onOff(O_gVisible);
        if (s == "GUPDATE") { go(); op(O_gUpdate); b(kind() == ON ? 1 : kind() == OFF ? 0 : 255); if (!eos()) go(); return; }
        if (s == "BUSY" && after().kind == OFF) { go(); go(); b(O_Busy); b(0); return; }
        if (s == "INPUT") { go(); if (!want(NAME, "A variable")) return; const int x = node(NAME, now()); const char ty = typeOf(now().text); go(); if (isField(n[size_t(x)].text)) { failAt(x, "INPUT needs an ordinary variable"); return; } variable(*find(n[size_t(x)].text, false, x), x, false); op(O_InputInt + at_(ty)); pop(); return; }
        if (s == "USE") { go(); const string l = now().text; if (kind() != NAME || l.size() != 1) { fail("A letter from A to Z should be here"); return; } op(O_Use); b(l[0] - 'A'); go(); return; }
        if (s == "OPEN" || s == "OPENR" || s == "CREATE") {
            go(); auto a = list(); if (bad) return;
            if (a.size() < 2 || n[size_t(a[1])].kind != NAME || n[size_t(a[1])].text.size() != 1) { failAt(self, s + " needs a file's name, a letter from A to Z, and then its fields"); return; }
            emit(a[0], '$'); op(s == "OPEN" ? O_Open : s == "OPENR" ? O_OpenR : O_Create); b(n[size_t(a[1])].text[0] - 'A');
            for (size_t k = 2; k < a.size(); k++) { const Node& f = n[size_t(a[k])]; if (f.kind != NAME) { failAt(a[k], "This should be a field's name"); return; } b(data(typeOf(f.text))); str(f.text); }
            b(255); pop(); return;
        }
        if (s == "CURSOR" || s == "GCLOCK") {
            const bool clock = s[0] == 'G'; go();
            if (kind() == ON || kind() == OFF) {
                const bool on = kind() == ON; go();
                if (clock && on && kind() == COMMA) { go(); auto a = list(); const char* q = "%&$&%"; fits(a, q, 0x3E, self); for (size_t k = 0; k < a.size() && !bad; k++) emit(a[k], q[k]); op(O_gClock); b(1 + int(a.size())); pop(a.size()); return; }
                op(clock ? O_gClock : O_Cursor); b(on); return;
            }
            if (clock) { fail("ON or OFF should be here"); return; }
            auto a = list(); fits(a, "%%%%%", 0x32, self); for (int x : a) emit(x, '%');
            b(O_Cursor); b(a.size() == 1 ? 2 : int(a.size()) - 1); pop(a.size()); return;
        }
        go(); auto a = list(); if (bad) return;
        if (s == "BUSY") { fits(a, "$%%", 0xE, self); for (size_t k = 0; k < a.size(); k++) emit(a[k], k ? '%' : '$'); b(O_Busy); b(int(a.size())); pop(a.size()); return; }
        if (s == "MCARD" || s == "MCASC" || s == "DBUTTONS") {
            const bool d = s[0] == 'D';
            if (int(a.size() & 1) != !d || a.size() < 2) { failAt(self, s + (d ? " needs a name and a key for each button" : " needs its name, and then a name and a key for each choice")); return; }
            for (size_t k = 0; k < a.size(); k++) emit(a[k], (k & 1) == unsigned(!d) || (!d && !k) ? '$' : '%');
            if (d) { b(O_dItem); b(10); b(int(a.size() / 2)); } else { op(s == "MCARD" ? O_mCard : O_mCasc); b(int(a.size() / 2)); }
            pop(a.size()); return;
        }
        fits(a, w.args, w.counts, self); if (bad) return;
        for (size_t k = 0; k < a.size(); k++) emit(a[k], w.args[k]);
        const int z = int(a.size());
        auto item = [&](int k) { b(O_dItem); b(k); };
        if (s == "DTEXT") { item(0); b(z == 3); }
        else if (s == "DCHOICE") item(1); else if (s == "DLONG") item(2); else if (s == "DFLOAT") item(3); else if (s == "DTIME") item(4); else if (s == "DDATE") item(5);
        else if (s == "DEDIT") item(z == 2 ? 6 : 7); else if (s == "DXINPUT") item(8); else if (s == "DPOSITION") item(11);
        else if (s == "DFILE") { if (z == 3) for (int k = 0; k < 3; k++) { b(O_StackByteAsLong); b(0); push('&'); } item(9); pop(z == 3 ? 3 : 0); }
        else if (s == "DELETE") op(z == 1 ? int(O_Delete) : int(O_DeleteTable));
        else if (s == "GPEEKLINE") { if (z == 5) { b(O_StackByteAsWord); b(255); push('%'); pop(); } b(O_gPeekLine); }
        else if (s == "OFF") b(z ? O_OffFor : O_Off);
        else if (s == "SCREEN") b(z == 4 ? O_Screen4 : O_Screen2);
        else { failAt(self, s + " is only for older Psions"); return; }
        pop(a.size());
    }

    int dot = 0;
    string label() { return "#" + std::to_string(dot++); }
    void jump(int o, const string& to, const Token& w) { b(o); later_('l', to, w.line, w.column); }
    void condition() {
        const int x = expression(); if (bad) return;
        const char ty = n[size_t(x)].type; emit(x, ty);
        if (ty == '&') { b(O_StackByteAsLong); b(0); b(O_CompareNotEqualLong); } else if (ty == 'f') { b(O_ConstantFloat); f8(0); b(O_CompareNotEqualFloat); }
        else if (ty == '$') failAt(x, "This should be a number, not words");
        pop();
    }
    string constant(Kind want_) {
        const int x = expression(); if (bad) return "0";
        const Node& v = n[size_t(x)];
        if (v.kind == want_) return v.text;
        if (v.kind == MINUS && want_ == NUMBER && n[size_t(v.b)].kind == NUMBER) return "-" + n[size_t(v.b)].text;
        if (auto c = consts.find(v.text); v.kind == NAME && c != consts.end() && c->second.kind == want_) return c->second.text;
        failAt(x, want_ == NUMBER ? "This should be a plain number" : "This should be words in quotes"); return "0";
    }

    Proc heading(bool opx, std::vector<string>* names) {
        Proc r{}; if (!want(NAME, "A procedure's name, with a : after it")) return r;
        const Token w = now();
        if (!isProc(w.text)) { fail("The procedure's name needs a : after it"); return r; }
        r.name = w.text.substr(0, w.text.size() - 1); r.type = typeOf(r.name); go();
        if (r.name.size() > 32) { fail("The name's too long: 32 letters is the most"); return r; }
        if (kind() != OPEN) return r;
        go();
        while (kind() != CLOSE && !bad) {
            bool ref = false;
            if (kind() == BYREF) { if (!opx) { fail("BYREF is only for OPXs"); return r; } ref = true; go(); }
            if (!want(NAME, "A variable's name")) return r;
            if (!opx && word_(now().text)) { fail(now().text + " is one of OPL's own words, so it can't be a variable"); return r; }
            const char ty = typeOf(now().text);
            r.args += ref ? ty == '%' ? 'I' : ty == '&' ? 'L' : ty == 'f' ? 'D' : 'S' : ty; if (names) names->push_back(now().text); go();
            if (kind() == COMMA) go(); else if (kind() != CLOSE) { fail("A , or a ) should be here"); return r; }
        }
        go(); return r;
    }
    void know(const Proc& r, const Token& w) {
        auto d = procs.find(r.name);
        if (d != procs.end() && (d->second.defined || d->second.opxProc || d->second.args != r.args)) { fail(d->second.defined ? "There's a " + r.name + ": already" : r.name + ": was said to have different things in its brackets", w.line, w.column); return; }
        procs[r.name] = r;
    }

    struct Scope { Kind kind; string start, test, end; int line; };
    void procedure() {
        const int line = now().line; go();
        code.clear(); later.clear(); locals.clear(); globals.clear(); args.clear(); others.clear(); declared.clear(); subs.clear(); labels.clear(); stack.clear(); deepNow = deepMost = 0;
        std::vector<string> names; const Token w = now();
        Proc me = heading(false, &names); me.defined = true; if (bad) return;
        know(me, w);
        for (const string& s : names) { Var v; v.name = s; v.type = typeOf(s); v.outside = true; args.push_back(v); }
        std::vector<Scope> scope; bool returned = false, done = false;
        while (!bad && !done) {
            const Token c = now(); const Kind k = c.kind; n.clear(); stack.clear(); deepNow = 0;
            if (atEnd()) { if (scope.empty()) fail(me.name + ": has no ENDP", line, 1); else fail(string("This ") + KEYS[scope.back().kind] + " has no end", scope.back().line, 1); break; }
            auto inside = [&](Kind s, const char* what) { if (scope.empty() || scope.back().kind != s) { fail(scope.empty() ? string("There's no ") + what + " for this" : string("The ") + KEYS[scope.back().kind] + " on line " + std::to_string(scope.back().line) + " has to end before this"); return false; } return true; };
            switch (k) {
            case ENDP:
                if (!scope.empty()) { fail(string("The ") + KEYS[scope.back().kind] + " on line " + std::to_string(scope.back().line) + " has no end"); break; }
                go(); if (!returned) b(O_ZeroReturnInt + at_(me.type)); done = true; break;
            case EOS: go(); continue;
            case COLON: go(); break;
            case LOCAL: case GLOBAL:
                if (!code.empty()) { fail(c.text + " has to come before anything else in the procedure"); break; }
                go();
                for (int x : list()) {
                    if (bad) break;
                    const Node& d = n[size_t(x)]; Var v; v.name = d.text; v.type = d.type;
                    if ((d.kind != NAME && d.kind != CALL) || isProc(d.text) || word_(d.text)) { failAt(x, "This can't be a variable's name"); break; }
                    if (d.text.size() > 32) { failAt(x, "The name's too long: 32 letters is the most"); break; }
                    std::vector<int> z;
                    for (int a : d.args) { const Node& e = n[size_t(a)]; auto q = consts.find(e.text); if (e.kind != NUMBER && (e.kind != NAME || q == consts.end())) { failAt(a, "This should be a plain number"); break; } z.push_back(int(number(e.kind == NUMBER ? e.text : q->second.text).d)); }
                    if (bad) break;
                    if (d.type == '$' ? z.empty() || z.size() > 2 : z.size() > 1) { failAt(x, d.type == '$' ? d.text + " needs the most letters that it can have in brackets, like a$(20)" : d.text + " has too many numbers in its brackets"); break; }
                    if (d.type == '$') { v.most = z.back(); z.pop_back(); if (v.most < 1 || v.most > 255) { failAt(x, "It can have from 1 to 255 letters"); break; } }
                    if (!z.empty()) { v.array = true; v.count = z[0]; if (v.count < 1 || v.count > 32767) { failAt(x, "It can have from 1 to 32767 in it"); break; } }
                    for (auto* l : {&locals, &globals, &args}) for (const Var& o : *l) if (o.name == v.name) failAt(x, "There's a " + v.name + " already");
                    if (declared.count(v.name)) failAt(x, "There's a " + v.name + " already");
                    (k == LOCAL ? locals : globals).push_back(v);
                }
                break;
            case EXTERNAL:
                if (!code.empty()) { fail("EXTERNAL has to come before anything else in the procedure"); break; }
                go(); for (int x : list()) { if (bad) break; const Node& d = n[size_t(x)]; if (d.kind != NAME && d.kind != CALL) { failAt(x, "This should be a variable's name"); break; } Var v; v.name = d.text; v.type = d.type; v.array = d.brackets; declared[v.name] = v; }
                break;
            case NAME: case OFF: {
                const Word* q = word_(c.text);
                if ((q && q->result != ' ') || isProc(c.text)) {
                    const int x = expression(); if (bad) break;
                    const char ty = n[size_t(x)].type; emit(x, ty); b(O_DropInt + at_(ty)); pop();
                } else if (q) command(*q);
                else if (after().kind == EQ || after().kind == OPEN) {
                    const int x = node(NAME, c); go();
                    n[size_t(x)].type = typeOf(c.text);
                    if (consts.count(c.text)) { failAt(x, c.text + " is a CONST, so it can't change"); break; }
                    if (isField(c.text)) { text(c.text.substr(2), x); b(O_FieldLeftSideInt + at_(typeOf(c.text))); b(c.text[0] - 'A'); pop(); push('A'); }
                    else {
                        const bool array = kind() == OPEN; const Var v = *find(c.text, array, x);
                        if (array) { go(); const int i = expression(); if (bad) break; emit(i, '%'); take(CLOSE, "A )"); }
                        variable(v, x, false);
                    }
                    take(EQ, "An ="); if (bad) break;
                    const int r = expression(); if (bad) break;
                    emit(r, typeOf(c.text)); b(O_AssignInt + at_(typeOf(c.text))); pop(2);
                } else fail("OPL doesn't have " + c.text + (after().kind == EOS || after().kind == COLON ? ". A procedure's name needs a : straight after it" : ""));
                break; }
            case DYNAMIC: { const int x = expression(); if (bad) break; const char ty = n[size_t(x)].type; emit(x, ty); b(O_DropInt + at_(ty)); pop(); break; }
            case RETURN: go(); if (eos()) b(O_ZeroReturnInt + at_(me.type)); else { const int x = expression(); if (bad) break; emit(x, me.type); b(O_Return); pop(); } break;
            case IF: { go(); condition(); const string e = label(), l = label(); scope.push_back({IF, "", l, e, c.line}); jump(O_BranchIfFalse, l, c); break; }
            case ELSEIF: case ELSE:
                if (!inside(IF, "IF")) break;
                if (scope.back().test.empty()) { fail("There's been an ELSE already"); break; }
                go(); jump(O_GoTo, scope.back().end, c); labels[scope.back().test] = int(code.size()); scope.back().test.clear();
                if (k == ELSEIF) { condition(); const string l = label(); scope.back().test = l; jump(O_BranchIfFalse, l, c); }
                break;
            case ENDIF: if (!inside(IF, "IF")) break; go(); if (!scope.back().test.empty()) labels[scope.back().test] = int(code.size()); labels[scope.back().end] = int(code.size()); scope.pop_back(); break;
            case WHILE: { go(); const string l = label(), e = label(); labels[l] = int(code.size()); condition(); scope.push_back({WHILE, l, l, e, c.line}); jump(O_BranchIfFalse, e, c); break; }
            case ENDWH: if (!inside(WHILE, "WHILE")) break; go(); jump(O_GoTo, scope.back().test, c); labels[scope.back().end] = int(code.size()); scope.pop_back(); break;
            case DO: { go(); const string s = label(), l = label(), e = label(); labels[s] = int(code.size()); scope.push_back({DO, s, l, e, c.line}); break; }
            case UNTIL: { if (!inside(DO, "DO")) break; go(); const Scope s = scope.back(); labels[s.test] = int(code.size()); condition(); jump(O_BranchIfFalse, s.start, c); labels[s.end] = int(code.size()); scope.pop_back(); break; }
            case BREAK: case CONTINUE: {
                int i = int(scope.size()) - 1; while (i >= 0 && scope[size_t(i)].kind == IF) i--;
                if (i < 0) { fail(c.text + " has to be in a WHILE or a DO"); break; }
                jump(O_GoTo, k == BREAK ? scope[size_t(i)].end : scope[size_t(i)].test, c); go(); break; }
            case LABEL: if (labels.count(c.text)) { fail("There's a " + c.text + ":: already"); break; } labels[c.text] = int(code.size()); go(); break;
            case GOTO: case ONERR: {
                go(); if (k == ONERR && kind() == OFF) { b(O_OnErr); h(0); go(); break; }
                if (kind() != NAME && kind() != LABEL) { fail("A label should be here"); break; }
                string l = now().text; if (l.back() == ':') l.pop_back();
                jump(k == GOTO ? O_GoTo : O_OnErr, l, now()); go(); break; }
            case TRAP: go(); if (!strstr(TRAPS, (" " + now().text + " ").c_str())) { fail("TRAP can't be used with " + now().text); break; } trap = true; returned = false; continue;
            case VECTOR: {
                go(); const int x = expression(); if (bad) break;
                emit(x, '%'); std::vector<Token> l;
                while (!bad && kind() != ENDV) { if (atEnd()) { fail("This VECTOR has no ENDV", c.line, c.column); break; } if (kind() == NAME || kind() == LABEL) l.push_back(now()); else if (!eos() && kind() != COMMA) { fail("A label should be here"); break; } go(); }
                go(); b(O_Vector); h(int(l.size())); const int base = int(code.size()) - 3;
                for (Token& y : l) { if (y.text.back() == ':') y.text.pop_back(); later_('l', y.text, y.line, y.column, base); }
                pop(); break; }
            default: fail(c.text.empty() ? "This can't be here" : c.text + " can't be here");
            }
            if (!bad && !done && k != LABEL && k != ELSE && k != DO && k != COLON && !eos()) fail(now().text + " wasn't expected here");
            if (code.size() > 65000) fail("The procedure's too long");
            returned = k == RETURN;
        }
        if (!bad) finish(me, line);
    }
    void finish(const Proc& me, int line) {
        uint32_t i = 0x12, tables;
        auto extra = [](const Var& v) { return uint32_t((v.array ? 2 : 0) + (v.type == '$' ? 1 : 0)); };
        auto room = [&](const Var& v) { return uint32_t(v.type == '$' ? 1 + v.most : size(v.type)) * uint32_t(v.array ? v.count : 1) + extra(v); };
        for (const Var& v : globals) i += uint32_t(v.name.size()) + 4;
        for (Sub& s : subs) { s.at = i; i += uint32_t(s.name.size()) + 2; }
        tables = i - 0x12; (void)tables;
        for (Var& v : args) { v.at = i; i += 2; }
        for (Var& v : others) { v.at = i; i += 2; }
        for (auto* l : {&globals, &locals}) for (Var& v : *l) { v.at = i + extra(v); i += room(v); if (i > 65535) { fail("The procedure's variables take up too much: 64K is the most", line, 1); return; } }
        for (const Later& x : later) {
            int v = 0;
            if (x.what == 'l') { auto l = labels.find(x.name); if (l == labels.end()) { fail("There's no " + x.name + "::", x.line, x.column); return; } v = l->second - x.base; }
            else if (x.what == 'p') { for (const Sub& s : subs) if (s.name == x.name) v = int(s.at); }
            else for (auto* l : {&others, &args, &globals, &locals}) for (const Var& q : *l) if (q.name == x.name) v = int(q.at);
            code[x.at] = char(v); code[x.at + 1] = char(v >> 8);
        }
        string o; auto H = [](string& s, uint32_t v) { s += char(v); s += char(v >> 8); }; auto S = [](string& s, const string& v) { s += char(v.size()); s += v; };
        H(o, i); H(o, uint32_t(code.size())); H(o, uint32_t(deepMost)); o += char(me.args.size());
        for (size_t k = me.args.size(); k--;) o += char(data(me.args[k]));
        string x; for (const Var& v : globals) { S(x, v.name); x += char(data(v.type) | (v.array ? 0x80 : 0)); H(x, v.at); }
        H(o, uint32_t(x.size())); o += x; x.clear();
        for (const Sub& s : subs) { S(x, s.name); x += char(s.count); }
        H(o, uint32_t(x.size())); o += x;
        for (const Var& v : others) { S(o, v.name); o += char(data(v.type) | (v.array ? 0x80 : 0)); }
        o += '\0';
        for (auto* l : {&globals, &locals}) for (const Var& v : *l) if (v.type == '$') { H(o, v.at - 1); o += char(v.most); }
        H(o, 0);
        for (auto* l : {&globals, &locals}) for (const Var& v : *l) if (v.array) { H(o, v.at - (v.type == '$' ? 3 : 2)); H(o, uint32_t(v.count)); }
        H(o, 0);
        string h2; H(h2, uint32_t(o.size())); made.push_back({me.name, h2 + o, code, line});
    }

    void opx() {
        go(); auto a = list(); if (bad) return;
        if (a.size() != 3 || n[size_t(a[0])].kind != NAME) { fail("DECLARE OPX needs a name, its number and its version"); return; }
        auto num = [&](int x) { const Node& v = n[size_t(x)]; auto c = consts.find(v.text); if (v.kind != NUMBER && c == consts.end()) failAt(x, "This should be a plain number"); return bad ? int64_t(0) : number(v.kind == NUMBER ? v.text : c->second.text).i; };
        const uint32_t uid = uint32_t(num(a[1])); const int version = int(num(a[2])); if (bad) return;
        opxs.push_back({n[size_t(a[0])].text, uid, version, NONE});
        while (!bad) {
            if (atEnd()) { fail("This DECLARE OPX has no END DECLARE"); return; }
            if (kind() == END) { go(); take(DECLARE, "DECLARE"); return; }
            if (kind() == EOS) { go(); continue; }
            const Token w = now(); Proc r = heading(true, nullptr); if (bad) return;
            take(COLON, "A : and its number"); r.opxProc = true; r.opx = int(opxs.size()) - 1; r.fn = int(number(constant(NUMBER)).i); know(r, w);
        }
    }
    void app() {
        go(); if (kind() != NAME && kind() != STRING) { fail("The app's name should be here"); return; }
        about.app = true; about.name = now().text; go(); if (about.name.size() > 32) { fail("The app's name is too long: 32 letters is the most"); return; }
        if (kind() == COMMA) { go(); about.uid = uint32_t(number(constant(NUMBER)).i); }
        while (!bad) {
            if (atEnd()) { fail("This APP has no ENDA"); return; }
            const Kind k = kind(); go();
            if (k == ENDA) break;
            if (k == EOS || k == COLON) continue;
            if (k == CAPTION) { const string s = constant(STRING); take(COMMA, "A , and a language's number"); const int l = int(number(constant(NUMBER)).i); if (about.caption.empty() || l == 1) about.caption = s; }
            else if (k == ICON) about.icons.push_back(constant(STRING));
            else if (k == FLAGS) about.flags = int(number(constant(NUMBER)).i);
            else { p--; fail(now().text + " can't be in an APP"); }
        }
        if (about.caption.empty()) about.caption = about.name;
    }
    void whole(const string& name, const string& source, bool included) {
        file = name; lex(source);
        while (!bad && !atEnd()) {
            n.clear(); const Token c = now();
            switch (c.kind) {
            case EOS: case COLON: go(); continue;
            case INCLUDE: {
                if (included) { fail("What's been included can't include something else"); return; }
                go(); if (!want(STRING, "A file's name in quotes")) return;
                string s; const string f = now().text;
                if (!read || !read(who, f, s)) { fail("There's no " + f); return; }
                go(); auto keep = std::move(t); const size_t at = p;
                whole(f, s, true); if (bad) return;
                t = std::move(keep); p = at; file = name; break; }
            case CONST: {
                go(); if (!want(NAME, "A name")) return;
                const string s = now().text; go(); take(EQ, "An =");
                const int x = expression(); if (bad) return;
                const Node& v = n[size_t(x)]; Const k;
                if (v.kind == NUMBER || v.kind == STRING) k = {v.kind, v.text};
                else if (v.kind == MINUS && n[size_t(v.b)].kind == NUMBER) k = {NUMBER, "-" + n[size_t(v.b)].text};
                else if (auto o = consts.find(v.text); v.kind == NAME && o != consts.end()) k = o->second;
                else { failAt(x, "This should be a plain number, or words in quotes"); return; }
                if (consts.count(s)) { fail("There's a " + s + " already", c.line, c.column); return; }
                consts[s] = k; break; }
            case APP: if (included) { fail("An APP can't be in something that's included"); return; } app(); break;
            case DECLARE: go(); if (kind() == EXTERNAL) { strict = true; go(); } else if (kind() == OPX) opx(); else fail("EXTERNAL or OPX should be here"); break;
            case EXTERNAL: { go(); const Token w = now(); const Proc r = heading(false, nullptr); if (!bad) know(r, w); break; }
            case PROC: if (included) { fail("What's been included can't have procedures in it"); return; } procedure(); break;
            default: fail(c.text + " can't be outside a procedure"); return;
            }
            if (!bad && !eos()) fail(now().text + " wasn't expected here");
        }
    }
};
}

uint32_t uidCheck(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t w[3] = {a, b, c}; uint8_t d[12]; memcpy(d, w, 12);
    auto crc = [&](int from) { uint32_t r = 0; for (int i = from; i < 12; i += 2) { r ^= uint32_t(d[i]) << 8; for (int k = 0; k < 8; k++) r = r & 0x8000 ? r << 1 ^ 0x1021 : r << 1; r &= 0xFFFF; } return r; };
    return crc(1) << 16 | crc(0);
}
const char* word(int n) {
    constexpr int A = int(sizeof WORDS / sizeof *WORDS), K = int(sizeof KEYS / sizeof *KEYS);
    return n < A ? WORDS[n].name : n < A + K ? KEYS[n - A] : nullptr;
}

bool compile(const string& name, const string& source, string& out, About& about, Mistake& m, Reader read, void* who) {
    about = {}; m = {}; out.clear();
    Compiler c(m, read, who, about);
    c.whole(name, source, false);
    if (!c.bad && c.made.empty()) c.fail("There are no procedures in it", 1, 1);
    if (c.bad) return false;
    auto H = [&](uint32_t v) { out += char(v); out += char(v >> 8); }; auto L = [&](uint32_t v) { H(v); H(v >> 16); }; auto S = [&](const string& v) { out += char(v.size()); out += v; };
    const uint32_t u1 = 0x10000037, u2 = about.app ? 0x10000074 : 0x10000073, u3 = about.app ? about.uid : 0x10000168;
    L(u1); L(u2); L(u3); L(uidCheck(u1, u2, u3)); L(0);
    const string src = name.substr(0, 255); if (!src.empty()) S(src);
    std::vector<uint32_t> at;
    for (auto& p : c.made) { at.push_back(uint32_t(out.size())); out += p.head; out += p.code; }
    const uint32_t table = uint32_t(out.size());
    for (size_t i = 0; i < at.size(); i++) { S(c.made[i].name); L(at[i]); H(uint32_t(c.made[i].line - 1)); }
    out += '\0';
    uint32_t opx = 0;
    if (!c.opxUsed.empty()) { opx = uint32_t(out.size()); H(uint32_t(c.opxUsed.size())); for (int i : c.opxUsed) { const Opx& o = c.opxs[size_t(i)]; S(o.name); L(o.uid); H(uint32_t(o.version)); } }
    const uint32_t root = uint32_t(out.size());
    L(0x10000168); H(0x200A); H(0x200A); L(src.empty() ? 0 : 20); L(table); L(opx); H(0);
    for (int i = 0; i < 4; i++) out[size_t(16 + i)] = char(root >> i * 8);
    return true;
}
}
