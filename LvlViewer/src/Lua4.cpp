#include "Lua4.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>

namespace lvl {

namespace {

enum Op {
    OP_END, OP_RETURN, OP_CALL, OP_TAILCALL, OP_PUSHNIL, OP_POP, OP_PUSHINT, OP_PUSHSTRING, OP_PUSHNUM,
    OP_PUSHNEGNUM, OP_PUSHUPVALUE, OP_GETLOCAL, OP_GETGLOBAL, OP_GETTABLE, OP_GETDOTTED, OP_GETINDEXED,
    OP_PUSHSELF, OP_CREATETABLE, OP_SETLOCAL, OP_SETGLOBAL, OP_SETTABLE, OP_SETLIST, OP_SETMAP, OP_ADD,
    OP_ADDI, OP_SUB, OP_MULT, OP_DIV, OP_POW, OP_CONCAT, OP_MINUS, OP_NOT, OP_JMPNE, OP_JMPEQ, OP_JMPLT,
    OP_JMPLE, OP_JMPGT, OP_JMPGE, OP_JMPT, OP_JMPF, OP_JMPONT, OP_JMPONF, OP_JMP, OP_PUSHNILJMP,
    OP_FORPREP, OP_FORLOOP, OP_LFORPREP, OP_LFORLOOP, OP_CLOSURE, OP_COUNT
};

const char* const kOpNames[OP_COUNT] = {
    "END", "RETURN", "CALL", "TAILCALL", "PUSHNIL", "POP", "PUSHINT", "PUSHSTRING", "PUSHNUM",
    "PUSHNEGNUM", "PUSHUPVALUE", "GETLOCAL", "GETGLOBAL", "GETTABLE", "GETDOTTED", "GETINDEXED",
    "PUSHSELF", "CREATETABLE", "SETLOCAL", "SETGLOBAL", "SETTABLE", "SETLIST", "SETMAP", "ADD",
    "ADDI", "SUB", "MULT", "DIV", "POW", "CONCAT", "MINUS", "NOT", "JMPNE", "JMPEQ", "JMPLT",
    "JMPLE", "JMPGT", "JMPGE", "JMPT", "JMPF", "JMPONT", "JMPONF", "JMP", "PUSHNILJMP",
    "FORPREP", "FORLOOP", "LFORPREP", "LFORLOOP", "CLOSURE",
};

enum ArgKind { A_NONE, A_U, A_S, A_AB, A_K, A_N, A_L, A_J };
const ArgKind kArgs[OP_COUNT] = {
    A_NONE, A_U, A_AB, A_AB, A_U, A_U, A_S, A_K, A_N, A_N, A_U, A_L, A_K, A_NONE, A_K, A_L, A_K, A_U,
    A_L, A_K, A_AB, A_AB, A_U, A_NONE, A_S, A_NONE, A_NONE, A_NONE, A_NONE, A_U, A_NONE, A_NONE,
    A_J, A_J, A_J, A_J, A_J, A_J, A_J, A_J, A_J, A_J, A_J, A_NONE, A_J, A_J, A_J, A_J, A_AB,
};

struct Loader {
    const uint8_t* p;
    size_t n, pos = 0;
    int numberSize = 4;
    bool fail = false;
    std::string err;

    bool Need(size_t k) {
        if (fail) return false;
        if (n - pos < k) { fail = true; err = "unexpected end of bytecode at offset " + std::to_string(pos); return false; }
        return true;
    }
    uint8_t Byte() { if (!Need(1)) return 0; return p[pos++]; }
    int32_t Int() { if (!Need(4)) return 0; int32_t v; std::memcpy(&v, p + pos, 4); pos += 4; return v; }
    double Number() {
        if (!Need(size_t(numberSize))) return 0;
        double v = 0;
        if (numberSize == 4) { float f; std::memcpy(&f, p + pos, 4); v = f; }
        else { std::memcpy(&v, p + pos, 8); }
        pos += size_t(numberSize);
        return v;
    }
    std::string String() {
        int32_t len = Int();
        if (len <= 0) return {};
        if (!Need(size_t(len))) return {};
        std::string s(reinterpret_cast<const char*>(p + pos), size_t(len));
        pos += size_t(len);
        if (!s.empty() && s.back() == '\0') s.pop_back();
        return s;
    }
    bool Count(int32_t c, size_t elem) {
        if (c < 0 || size_t(c) > (n - pos) / std::max<size_t>(elem, 1)) {
            fail = true;
            err = "implausible element count " + std::to_string(c) + " at offset " + std::to_string(pos);
            return false;
        }
        return true;
    }

    std::unique_ptr<LuaProto> Function(int depth) {
        auto f = std::make_unique<LuaProto>();
        if (depth > 200) { fail = true; err = "nesting too deep"; return f; }
        f->source = String();
        f->lineDefined = Int();
        f->numParams = Int();
        f->isVararg = Byte() != 0;
        f->maxStack = Int();
        int32_t nl = Int();
        if (!Count(nl, 12)) return f;
        for (int i = 0; i < nl && !fail; ++i) {
            LuaProto::Local l;
            l.name = String();
            l.startPc = Int();
            l.endPc = Int();
            f->locals.push_back(std::move(l));
        }
        int32_t nli = Int();
        if (!Count(nli, 4)) return f;
        for (int i = 0; i < nli && !fail; ++i) f->lines.push_back(Int());
        int32_t ns = Int();
        if (!Count(ns, 4)) return f;
        for (int i = 0; i < ns && !fail; ++i) f->strings.push_back(String());
        int32_t nn = Int();
        if (!Count(nn, size_t(numberSize))) return f;
        for (int i = 0; i < nn && !fail; ++i) f->numbers.push_back(Number());
        int32_t np = Int();
        if (!Count(np, 20)) return f;
        for (int i = 0; i < np && !fail; ++i) f->protos.push_back(Function(depth + 1));
        int32_t nc = Int();
        if (!Count(nc, 4)) return f;
        f->code.resize(size_t(nc));
        if (Need(size_t(nc) * 4)) { std::memcpy(f->code.data(), p + pos, size_t(nc) * 4); pos += size_t(nc) * 4; }
        return f;
    }
};

inline int OpOf(uint32_t i) { return int(i & 0x3f); }
inline uint32_t U(uint32_t i) { return i >> 6; }
inline int32_t S(uint32_t i) { return int32_t(i >> 6) - int32_t((1u << 26) - 1) / 2; }
inline uint32_t A(uint32_t i) { return i >> 15; }
inline uint32_t B(uint32_t i) { return (i >> 6) & 0x1ff; }

std::string Quote(const std::string& s) {
    std::string o = "\"";
    for (char c : s) {
        if (c == '\n') o += "\\n";
        else if (c == '\t') o += "\\t";
        else if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (uint8_t(c) < 32) { char b[8]; std::snprintf(b, sizeof b, "\\%d", uint8_t(c)); o += b; }
        else o += c;
    }
    return o + "\"";
}

std::string Num(double d) {
    char b[64];
    std::snprintf(b, sizeof b, "%.9g", d);
    return b;
}

void Summarize(const LuaProto& f, LuaChunkInfo& info, std::set<std::string>& called, std::set<std::string>& defined) {
    info.totalFunctions++;
    info.totalInstructions += int(f.code.size());
    for (size_t pc = 0; pc < f.code.size(); ++pc) {
        uint32_t ins = f.code[pc];
        int op = OpOf(ins);
        if (op == OP_SETGLOBAL && pc > 0 && OpOf(f.code[pc - 1]) == OP_CLOSURE && U(ins) < f.strings.size())
            defined.insert(f.strings[U(ins)]);
        if (op == OP_GETGLOBAL && U(ins) < f.strings.size()) {
            // a global that is later called: look ahead for CALL at the same stack slot (approximate:
            // next CALL/TAILCALL within a few instructions)
            for (size_t k = pc + 1; k < f.code.size() && k < pc + 40; ++k) {
                int o = OpOf(f.code[k]);
                if (o == OP_CALL || o == OP_TAILCALL) { called.insert(f.strings[U(ins)]); break; }
                if (o == OP_SETGLOBAL || o == OP_SETLOCAL || o == OP_RETURN || o == OP_END) break;
            }
        }
    }
    for (auto& p : f.protos) Summarize(*p, info, called, defined);
}

void Dis(const LuaProto& f, const std::string& path, std::string& out) {
    char b[512];
    std::snprintf(b, sizeof b, "\nfunction %s  (line %d, %d param%s%s, %d stack, %zu instr, %zu str, %zu num, %zu fn)\n",
                  path.c_str(), f.lineDefined, f.numParams, f.numParams == 1 ? "" : "s", f.isVararg ? ", vararg" : "",
                  f.maxStack, f.code.size(), f.strings.size(), f.numbers.size(), f.protos.size());
    out += b;
    if (!f.locals.empty()) {
        out += "  locals:";
        for (auto& l : f.locals) out += " " + l.name;
        out += "\n";
    }
    auto line = [&](size_t pc) -> int { return pc < f.lines.size() ? f.lines[pc] : 0; };
    (void)line;
    for (size_t pc = 0; pc < f.code.size(); ++pc) {
        uint32_t ins = f.code[pc];
        int op = OpOf(ins);
        std::string args, comment;
        if (op >= OP_COUNT) {
            std::snprintf(b, sizeof b, "  %4zu  ??? 0x%08x\n", pc, ins);
            out += b;
            continue;
        }
        switch (kArgs[op]) {
        case A_NONE: break;
        case A_U: args = std::to_string(U(ins)); break;
        case A_S: args = std::to_string(S(ins)); break;
        case A_AB: args = std::to_string(A(ins)) + " " + std::to_string(B(ins)); break;
        case A_K:
            args = std::to_string(U(ins));
            if (U(ins) < f.strings.size()) comment = op == OP_PUSHSTRING ? Quote(f.strings[U(ins)]) : f.strings[U(ins)];
            break;
        case A_N:
            args = std::to_string(U(ins));
            if (U(ins) < f.numbers.size()) comment = (op == OP_PUSHNEGNUM ? "-" : "") + Num(f.numbers[U(ins)]);
            break;
        case A_L: {
            args = std::to_string(U(ins));
            // name of the local active at this pc (index = order of activation)
            int idx = int(U(ins)), seen = 0;
            for (auto& l : f.locals)
                if (l.startPc <= int(pc) + 1 && int(pc) < l.endPc) {
                    if (seen++ == idx) { comment = l.name; break; }
                }
            break;
        }
        case A_J:
            args = std::to_string(S(ins));
            comment = "to " + std::to_string(int(pc) + 1 + S(ins));
            break;
        }
        if (op == OP_CLOSURE && A(ins) < f.protos.size()) comment = path + "." + std::to_string(A(ins));
        std::snprintf(b, sizeof b, "  %4zu  %-12s %-10s", pc, kOpNames[op], args.c_str());
        out += b;
        if (!comment.empty()) out += " ; " + comment;
        while (!out.empty() && out.back() == ' ') out.pop_back();
        out += "\n";
    }
    for (size_t i = 0; i < f.protos.size(); ++i) Dis(*f.protos[i], path + "." + std::to_string(i), out);
}

} // namespace

LuaChunkInfo ParseLua4(const uint8_t* d, size_t n) {
    LuaChunkInfo info;
    if (n < 16 || d[0] != 0x1b || std::memcmp(d + 1, "Lua", 3) != 0) {
        info.error = "not a precompiled Lua chunk";
        return info;
    }
    info.version = d[4];
    if (info.version != 0x40) {
        char b[64];
        std::snprintf(b, sizeof b, "unsupported Lua bytecode version 0x%02x (expected 0x40 = Lua 4.0)", info.version);
        info.error = b;
        return info;
    }
    if (d[5] != 1) { info.error = "big-endian bytecode is not supported"; return info; }
    if (d[6] != 4 || d[7] != 4 || d[8] != 4 || d[9] != 32 || d[10] != 6 || d[11] != 9) {
        info.error = "unexpected sizes in bytecode header";
        return info;
    }
    Loader L{d, n, 0, 4, false, {}};
    L.pos = 12;
    L.numberSize = d[L.pos++];
    info.numberSize = L.numberSize;
    if (L.numberSize != 4 && L.numberSize != 8) { info.error = "unsupported number size"; return info; }
    L.Number();   // test number
    info.main = L.Function(0);
    if (L.fail) { info.error = L.err; return info; }
    info.ok = true;
    std::set<std::string> called, defined;
    Summarize(*info.main, info, called, defined);
    info.globalsCalled.assign(called.begin(), called.end());
    info.functionsDefined.assign(defined.begin(), defined.end());
    return info;
}

std::string DisassembleLua4(const LuaChunkInfo& info) {
    if (!info.ok) return "-- could not parse bytecode: " + info.error + "\n";
    std::string out;
    out += "-- Lua 4.0 bytecode (number size " + std::to_string(info.numberSize) + "), source: " +
           (info.main->source.empty() ? std::string("?") : info.main->source) + "\n";
    out += "-- " + std::to_string(info.totalFunctions) + " functions, " + std::to_string(info.totalInstructions) + " instructions\n";
    if (!info.functionsDefined.empty()) {
        out += "-- defines:";
        for (auto& s : info.functionsDefined) out += " " + s;
        out += "\n";
    }
    if (!info.globalsCalled.empty()) {
        out += "-- calls:";
        for (auto& s : info.globalsCalled) out += " " + s;
        out += "\n";
    }
    Dis(*info.main, "main", out);
    return out;
}

} // namespace lvl
