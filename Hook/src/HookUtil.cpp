#include "Hooks.h"
#include "Log.h"
#include <MinHook.h>

bool CreateAndEnableHook(void* target, void* detour, void** original, const char* name)
{
    MH_STATUS s = MH_CreateHook(target, detour, original);
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK)
    {
        LOG("Hook %s at %p failed: %s", name, target, MH_StatusToString(s));
        return false;
    }
    LOG("Hooked %s at %p", name, target);
    return true;
}
