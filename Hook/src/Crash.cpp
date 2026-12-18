// Crash handler.
//
// When the game hits an unhandled exception (access violation and the like), this writes to swbfe.log:
//   * the exception code, address (as module+offset, so it can be looked up in Battlefront.exe or
//     SWBFE.dll), and the memory address that was accessed,
//   * the registers,
//   * the call stack: the EBP frame chain plus return addresses found on the stack,
//   * the last things SWBFE did (Lua chunks run, engine commands), and whether a Lua call was running,
// and a minidump to SWBFE\crashes\crash_<date>_<time>.dmp, which Visual Studio or WinDbg can open.
//
// The game (or its CRT, or Steam) may install its own unhandled-exception filter later, which would
// replace ours. SetUnhandledExceptionFilter is hooked so that ours stays first and theirs is called
// after the report.
#include "Hooks.h"
#include "Game.h"
#include "Log.h"
#include "State.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstring>

#ifdef _MSC_VER
#define SAFE_TRY __try
#define SAFE_EXCEPT __except (EXCEPTION_EXECUTE_HANDLER)
#else
#define SAFE_TRY if (true)
#define SAFE_EXCEPT else
#endif

namespace
{
    wchar_t g_dumpDir[MAX_PATH] = {};
    LPTOP_LEVEL_EXCEPTION_FILTER g_prevFilter = nullptr;   // the game's / CRT's filter, called after ours
    volatile LONG g_inHandler = 0;
    volatile LONG g_luaDepth = 0;

    using SetFilter_t = LPTOP_LEVEL_EXCEPTION_FILTER(WINAPI*)(LPTOP_LEVEL_EXCEPTION_FILTER);
    SetFilter_t oSetFilter = nullptr;

    // ---- breadcrumbs: fixed-size ring, no allocation ----------------------------------------
    struct Crumb
    {
        DWORD     tick;
        DWORD     thread;
        unsigned  repeat;
        char      text[160];
    };
    constexpr int kCrumbs = 16;
    Crumb  g_crumbs[kCrumbs];
    volatile LONG g_crumbNext = 0;

    // ---- helpers --------------------------------------------------------------------------
    void ModuleOf(const void* addr, char* out, size_t cap)
    {
        HMODULE mod = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(addr), &mod) && mod)
        {
            char path[MAX_PATH] = {};
            GetModuleFileNameA(mod, path, MAX_PATH);
            const char* name = strrchr(path, '\\');
            name = name ? name + 1 : path;
            const uintptr_t off = reinterpret_cast<uintptr_t>(addr) - reinterpret_cast<uintptr_t>(mod);
            if (mod == reinterpret_cast<HMODULE>(Game::Base()))
                snprintf(out, cap, "%s+0x%X (static VA 0x%08X)", name, static_cast<unsigned>(off),
                         static_cast<unsigned>(0x400000 + off));
            else
                snprintf(out, cap, "%s+0x%X", name, static_cast<unsigned>(off));
        }
        else snprintf(out, cap, "?");
    }

    bool IsCode(uintptr_t a)
    {
        MEMORY_BASIC_INFORMATION mbi;
        if (a < 0x10000 || !VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof(mbi))) return false;
        if (mbi.State != MEM_COMMIT || mbi.Type != MEM_IMAGE) return false;
        return (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
    }

    bool ReadDword(uintptr_t a, uintptr_t* out)
    {
        bool ok = false;
        SAFE_TRY { *out = *reinterpret_cast<const uintptr_t*>(a); ok = true; }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    const char* CodeName(DWORD code)
    {
        switch (code)
        {
        case EXCEPTION_ACCESS_VIOLATION:      return "ACCESS_VIOLATION";
        case EXCEPTION_STACK_OVERFLOW:        return "STACK_OVERFLOW";
        case EXCEPTION_ILLEGAL_INSTRUCTION:   return "ILLEGAL_INSTRUCTION";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "INT_DIVIDE_BY_ZERO";
        case EXCEPTION_PRIV_INSTRUCTION:      return "PRIV_INSTRUCTION";
        case EXCEPTION_IN_PAGE_ERROR:         return "IN_PAGE_ERROR";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "ARRAY_BOUNDS_EXCEEDED";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:    return "FLT_DIVIDE_BY_ZERO";
        case EXCEPTION_FLT_INVALID_OPERATION: return "FLT_INVALID_OPERATION";
        case 0xC0000409:                      return "STACK_BUFFER_OVERRUN / fast fail";
        case 0xC0000374:                      return "HEAP_CORRUPTION";
        case 0xE06D7363:                      return "C++ exception";
        default:                              return "unknown";
        }
    }

    void WriteDump(EXCEPTION_POINTERS* ep, char* outPath, size_t cap)
    {
        outPath[0] = 0;
        using MiniDumpWriteDump_t = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                                  PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION,
                                                  PMINIDUMP_CALLBACK_INFORMATION);
        HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
        auto write = dbghelp ? reinterpret_cast<MiniDumpWriteDump_t>(GetProcAddress(dbghelp, "MiniDumpWriteDump")) : nullptr;
        if (!write) return;

        CreateDirectoryW(g_dumpDir, nullptr);
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t path[MAX_PATH];
        _snwprintf(path, MAX_PATH, L"%s\\crash_%04u%02u%02u_%02u%02u%02u.dmp", g_dumpDir,
                   t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        path[MAX_PATH - 1] = 0;
        HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return;

        MINIDUMP_EXCEPTION_INFORMATION mei;
        mei.ThreadId = GetCurrentThreadId();
        mei.ExceptionPointers = ep;
        mei.ClientPointers = FALSE;
        const MINIDUMP_TYPE type = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory |
                                                              MiniDumpWithDataSegs | MiniDumpWithThreadInfo |
                                                              MiniDumpWithUnloadedModules);
        const BOOL ok = write(GetCurrentProcess(), GetCurrentProcessId(), f, type, &mei, nullptr, nullptr);
        CloseHandle(f);
        if (ok) WideCharToMultiByte(CP_ACP, 0, path, -1, outPath, static_cast<int>(cap), nullptr, nullptr);
    }

    void Report(EXCEPTION_POINTERS* ep)
    {
        const EXCEPTION_RECORD* er = ep->ExceptionRecord;
        const CONTEXT* c = ep->ContextRecord;
        char where[200];

        LOG("==================== CRASH ====================");
        ModuleOf(er->ExceptionAddress, where, sizeof(where));
        LOG("Exception 0x%08X (%s) at %p = %s", static_cast<unsigned>(er->ExceptionCode),
            CodeName(er->ExceptionCode), er->ExceptionAddress, where);
        if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
        {
            const ULONG_PTR op = er->ExceptionInformation[0];
            LOG("  %s address 0x%08X", op == 0 ? "reading" : op == 1 ? "writing" : "executing",
                static_cast<unsigned>(er->ExceptionInformation[1]));
        }
        LOG("Thread %u%s. Game base 0x%08X. Inside a Lua call: %s", static_cast<unsigned>(GetCurrentThreadId()),
            GetCurrentThreadId() == State::luaThreadId ? " (game/Lua thread)" : "",
            static_cast<unsigned>(Game::Base()), g_luaDepth > 0 ? "yes" : "no");

#if defined(_M_IX86) || defined(__i386__)
        LOG("EAX=%08X EBX=%08X ECX=%08X EDX=%08X ESI=%08X EDI=%08X",
            (unsigned)c->Eax, (unsigned)c->Ebx, (unsigned)c->Ecx, (unsigned)c->Edx, (unsigned)c->Esi, (unsigned)c->Edi);
        LOG("EBP=%08X ESP=%08X EIP=%08X EFL=%08X",
            (unsigned)c->Ebp, (unsigned)c->Esp, (unsigned)c->Eip, (unsigned)c->EFlags);

        // 1) EBP chain (most game functions use frame pointers).
        LOG("Call stack (frame chain):");
        uintptr_t ebp = c->Ebp;
        for (int i = 0; i < 32 && ebp; ++i)
        {
            uintptr_t next = 0, ret = 0;
            if (!ReadDword(ebp, &next) || !ReadDword(ebp + 4, &ret) || !IsCode(ret)) break;
            ModuleOf(reinterpret_cast<void*>(ret), where, sizeof(where));
            LOG("  #%02d %08X  %s", i, static_cast<unsigned>(ret), where);
            if (next <= ebp) break;
            ebp = next;
        }

        // 2) Raw stack scan: any value that points into code. Noisier, but works without frame pointers.
        LOG("Code addresses on the stack (newest first):");
        int shown = 0;
        for (uintptr_t sp = c->Esp; sp < c->Esp + 0x2000 && shown < 40; sp += 4)
        {
            uintptr_t v = 0;
            if (!ReadDword(sp, &v)) break;
            if (!IsCode(v)) continue;
            ModuleOf(reinterpret_cast<void*>(v), where, sizeof(where));
            LOG("  [esp+%03X] %08X  %s", static_cast<unsigned>(sp - c->Esp), static_cast<unsigned>(v), where);
            ++shown;
        }
#endif

        LOG("Recent SWBFE activity (oldest first):");
        const LONG next = g_crumbNext;
        const DWORD now = GetTickCount();
        for (int k = 0; k < kCrumbs; ++k)
        {
            const Crumb& cr = g_crumbs[(next + k) % kCrumbs];
            if (!cr.text[0]) continue;
            LOG("  -%5.2fs  thread %u  %s%s", (now - cr.tick) / 1000.0, static_cast<unsigned>(cr.thread), cr.text,
                cr.repeat > 1 ? " (repeated)" : "");
        }

        char dump[MAX_PATH];
        WriteDump(ep, dump, sizeof(dump));
        if (dump[0]) LOG("Minidump written: %s", dump);
        else         LOG("Minidump could not be written (error %u)", static_cast<unsigned>(GetLastError()));
        LOG("===============================================");
    }

    LONG WINAPI Filter(EXCEPTION_POINTERS* ep)
    {
        if (InterlockedExchange(&g_inHandler, 1) == 0)
            Report(ep);
        if (g_prevFilter) return g_prevFilter(ep);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    // Keeps our filter installed: the caller's filter is remembered and chained instead.
    LPTOP_LEVEL_EXCEPTION_FILTER WINAPI Hk_SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f)
    {
        if (f == &Filter) return oSetFilter(f);
        LPTOP_LEVEL_EXCEPTION_FILTER old = g_prevFilter;
        g_prevFilter = f;
        return old;
    }
}

void Crash::Install(const std::wstring& swbfeDir)
{
    wcsncpy(g_dumpDir, (swbfeDir + L"\\crashes").c_str(), MAX_PATH - 1);

    LPTOP_LEVEL_EXCEPTION_FILTER prev = SetUnhandledExceptionFilter(&Filter);
    if (prev != &Filter) g_prevFilter = prev;

    void* target = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetUnhandledExceptionFilter"));
    if (target)
        CreateAndEnableHook(target, reinterpret_cast<void*>(&Hk_SetUnhandledExceptionFilter),
                            reinterpret_cast<void**>(&oSetFilter), "kernel32!SetUnhandledExceptionFilter");
    LOG("Crash handler installed (dumps go to SWBFE\\crashes)");
}

void Crash::Breadcrumb(const char* kind, const char* name, const char* text, size_t len)
{
    char line[160];
    int n = snprintf(line, sizeof(line), "%s %s", kind ? kind : "", name ? name : "");
    if (n < 0) return;
    if (text && len && n < static_cast<int>(sizeof(line)) - 4)
    {
        // first line of the code, trimmed
        size_t room = sizeof(line) - n - 4, k = 0;
        line[n++] = ':'; line[n++] = ' ';
        while (k < len && k < room && text[k] && text[k] != '\n' && text[k] != '\r') line[n++] = text[k++];
        line[n] = 0;
    }
    line[sizeof(line) - 1] = 0;

    // Collapse repeats (SWBFE_OnUpdate runs 10 times a second).
    const LONG last = (g_crumbNext + kCrumbs - 1) % kCrumbs;
    Crumb& prev = g_crumbs[last];
    if (prev.text[0] && strcmp(prev.text, line) == 0)
    {
        prev.tick = GetTickCount();
        prev.thread = GetCurrentThreadId();
        ++prev.repeat;
        return;
    }
    const LONG slot = (InterlockedIncrement(&g_crumbNext) - 1) % kCrumbs;
    Crumb& c = g_crumbs[slot];
    c.text[0] = 0;
    c.tick = GetTickCount();
    c.thread = GetCurrentThreadId();
    c.repeat = 1;
    memcpy(c.text, line, sizeof(c.text));
}

void Crash::EnterLua() { InterlockedIncrement(&g_luaDepth); }
void Crash::LeaveLua() { InterlockedDecrement(&g_luaDepth); }
