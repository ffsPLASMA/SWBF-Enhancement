#include "Game.h"
#include "Log.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>

uintptr_t Game::Base()
{
    static uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}

bool Game::Matches(const Func& f)
{
    // .text is always mapped readable (encrypted or not), so a plain compare is safe.
    return std::memcmp(Addr<const void*>(f), f.sig, sizeof(f.sig)) == 0;
}

static bool IsExecutable(const void* addr)
{
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return false;
    return (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

bool Game::WaitForUnpack(unsigned timeoutMs)
{
    // SteamStub first decrypts .text while it is mapped read/write, and only afterwards restores
    // the execute permission. MinHook refuses non-executable targets (MH_ERROR_NOT_EXECUTABLE),
    // so wait for both: decrypted bytes AND executable pages.
    const ULONGLONG start = GetTickCount64();
    while (GetTickCount64() - start < timeoutMs)
    {
        if (Matches(Rva::RegisterScriptCallbacks) && Matches(Rva::LuaPrint) &&
            IsExecutable(Addr<const void*>(Rva::RegisterScriptCallbacks)) &&
            IsExecutable(Addr<const void*>(Rva::LuaPrint)))
            return true;
        Sleep(1);
    }
    return false;
}

// Reads the global behind a "mov eax, [imm32] ; ret" getter function.
static bool IsGlobalGetter(uint32_t rva)
{
    const uint8_t* fn = reinterpret_cast<const uint8_t*>(Game::Base() + rva);
    return fn[0] == 0xA1 && fn[5] == 0xC3;
}

static void* ReadGetterGlobal(uint32_t rva)
{
    if (!IsGlobalGetter(rva)) return nullptr;
    const uint8_t* fn = reinterpret_cast<const uint8_t*>(Game::Base() + rva);
    void* const* global = *reinterpret_cast<void* const* const*>(fn + 1);
    return *global;
}

void* Game::GetLuaState()   { return ReadGetterGlobal(Rva::GetLuaState); }
void* Game::GetRedConsole() { return ReadGetterGlobal(Rva::GetRedConsole); }

bool Game::VerifyAll()
{
    bool ok = true;
    for (uint32_t rva : { Rva::GetLuaState, Rva::GetRedConsole })
    {
        if (!IsGlobalGetter(rva))
        {
            LOG("Signature mismatch: global getter at +0x%06X", rva);
            ok = false;
        }
    }
    for (const Func& f : kAllFuncs)
    {
        if (!Matches(f))
        {
            const uint8_t* p = Addr<const uint8_t*>(f);
            LOG("Signature mismatch: %s at +0x%06X (found %02X %02X %02X %02X)", f.name, f.rva, p[0], p[1], p[2], p[3]);
            ok = false;
        }
    }
    return ok;
}
