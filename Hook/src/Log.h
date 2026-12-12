#pragma once
#include <string>

namespace Log
{
    // Opens <dir>\swbfe.log (truncated each start) and optionally a console window.
    void Init(const std::wstring& dir, bool console);
    void Write(const char* fmt, ...);
    void Shutdown();
}

#define LOG(...) ::Log::Write(__VA_ARGS__)
