// Lua4.h - parser + disassembler for the Lua 4.0 bytecode stored in scr_ chunks.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lvl {

struct LuaProto {
    std::string source;
    int lineDefined = 0, numParams = 0, maxStack = 0;
    bool isVararg = false;
    struct Local { std::string name; int startPc, endPc; };
    std::vector<Local> locals;
    std::vector<int> lines;
    std::vector<std::string> strings;
    std::vector<double> numbers;
    std::vector<std::unique_ptr<LuaProto>> protos;
    std::vector<uint32_t> code;
};

struct LuaChunkInfo {
    bool ok = false;
    std::string error;
    int version = 0;
    int numberSize = 0;
    std::unique_ptr<LuaProto> main;
    // summary
    std::vector<std::string> functionsDefined;   // global functions set via CLOSURE + SETGLOBAL
    std::vector<std::string> globalsCalled;      // GETGLOBAL directly followed by a call
    int totalFunctions = 0, totalInstructions = 0;
};

LuaChunkInfo ParseLua4(const uint8_t* data, size_t size);
std::string DisassembleLua4(const LuaChunkInfo& info);

} // namespace lvl
