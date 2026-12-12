#include "Log.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdarg>

namespace
{
    CRITICAL_SECTION g_lock;
    HANDLE g_file = INVALID_HANDLE_VALUE;
    HANDLE g_console = nullptr;
    bool g_ready = false;
}

void Log::Init(const std::wstring& dir, bool console)
{
    InitializeCriticalSection(&g_lock);
    CreateDirectoryW(dir.c_str(), nullptr);
    g_file = CreateFileW((dir + L"\\swbfe.log").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (console && AllocConsole())
    {
        SetConsoleTitleW(L"SWBF Lua Console");
        g_console = GetStdHandle(STD_OUTPUT_HANDLE);
    }
    g_ready = true;
}

void Log::Write(const char* fmt, ...)
{
    if (!g_ready) return;

    char msg[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[2100];
    int n = snprintf(line, sizeof(line), "[%02u:%02u:%02u.%03u] %s\r\n",
                     t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, msg);
    if (n < 0) return;
    if (n >= static_cast<int>(sizeof(line))) n = sizeof(line) - 1;

    EnterCriticalSection(&g_lock);
    DWORD written;
    if (g_file != INVALID_HANDLE_VALUE) { WriteFile(g_file, line, n, &written, nullptr); FlushFileBuffers(g_file); }
    if (g_console) WriteConsoleA(g_console, line, n, &written, nullptr);
    LeaveCriticalSection(&g_lock);
}

void Log::Shutdown()
{
    if (!g_ready) return;
    g_ready = false;
    if (g_file != INVALID_HANDLE_VALUE) CloseHandle(g_file);
    g_file = INVALID_HANDLE_VALUE;
}
