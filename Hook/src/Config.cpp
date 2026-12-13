#include "Config.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <string>

namespace
{
    // "F1", "Space", "0x70", "112", "A" ... -> virtual-key code. Returns -1 if not understood.
    int ParseKey(std::wstring s)
    {
        while (!s.empty() && iswspace(s.back())) s.pop_back();
        while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
        if (s.empty()) return -1;
        std::wstring u;
        for (wchar_t c : s) u += static_cast<wchar_t>(towupper(c));

        if (u == L"0" || u == L"NONE" || u == L"OFF") return 0;
        if (u.size() == 1 && ((u[0] >= L'A' && u[0] <= L'Z') || (u[0] >= L'0' && u[0] <= L'9'))) return u[0];
        if (u.size() >= 2 && u[0] == L'F' && iswdigit(u[1]))
        {
            const int n = _wtoi(u.c_str() + 1);
            if (n >= 1 && n <= 24) return VK_F1 + n - 1;
        }
        static const struct { const wchar_t* name; int vk; } kNames[] = {
            { L"SPACE", VK_SPACE }, { L"CTRL", VK_CONTROL }, { L"CONTROL", VK_CONTROL }, { L"SHIFT", VK_SHIFT },
            { L"ALT", VK_MENU }, { L"PAGEUP", VK_PRIOR }, { L"PGUP", VK_PRIOR }, { L"PAGEDOWN", VK_NEXT },
            { L"PGDN", VK_NEXT }, { L"HOME", VK_HOME }, { L"END", VK_END }, { L"INSERT", VK_INSERT },
            { L"INS", VK_INSERT }, { L"DELETE", VK_DELETE }, { L"DEL", VK_DELETE }, { L"TAB", VK_TAB },
            { L"LCTRL", VK_LCONTROL }, { L"RCTRL", VK_RCONTROL }, { L"LSHIFT", VK_LSHIFT }, { L"RSHIFT", VK_RSHIFT },
            { L"NUMPAD+", VK_ADD }, { L"NUMPAD-", VK_SUBTRACT }, { L"PAUSE", VK_PAUSE }, { L"SCROLLLOCK", VK_SCROLL },
        };
        for (const auto& k : kNames) if (u == k.name) return k.vk;

        wchar_t* end = nullptr;
        const long v = wcstol(s.c_str(), &end, 0);
        if (end && *end == 0 && v > 0 && v < 256) return static_cast<int>(v);
        return -1;
    }
}

Config& Config::Get()
{
    static Config instance;
    return instance;
}

void Config::Load(const std::wstring& iniPath)
{
    auto b = [&](const wchar_t* key, bool def) {
        return GetPrivateProfileIntW(L"Hook", key, def ? 1 : 0, iniPath.c_str()) != 0;
    };
    console        = b(L"Console", console);
    luaPrint       = b(L"LuaPrint", luaPrint);
    autorunScripts = b(L"AutorunScripts", autorunScripts);
    showFpsInTitle = b(L"ShowFpsInTitle", showFpsInTitle);
    borderless     = b(L"Borderless", borderless);
    runInBackground= b(L"RunInBackground", runInBackground);
    debugMenu      = b(L"DebugMenu", debugMenu);
    devMenus       = b(L"DevMenus", devMenus);
    freeCamKeys    = b(L"FreeCamKeys", freeCamKeys);

    auto key = [&](const wchar_t* name, int def) {
        wchar_t buf[64] = {};
        GetPrivateProfileStringW(L"Hook", name, L"", buf, 64, iniPath.c_str());
        const int vk = ParseKey(buf);
        return vk < 0 ? def : vk;   // missing or unreadable -> default
    };
    menuKey              = key(L"MenuKey", menuKey);
    if (menuKey == 0) menuKey = 0x70;
    freeCamToggleKey     = key(L"FreeCamToggleKey", freeCamToggleKey);
    freeCamUpKey         = key(L"FreeCamUpKey", freeCamUpKey);
    freeCamDownKey       = key(L"FreeCamDownKey", freeCamDownKey);
    freeCamFasterKey     = key(L"FreeCamFasterKey", freeCamFasterKey);
    freeCamSlowerKey     = key(L"FreeCamSlowerKey", freeCamSlowerKey);
    freeCamTurnFasterKey = key(L"FreeCamTurnFasterKey", freeCamTurnFasterKey);
    freeCamTurnSlowerKey = key(L"FreeCamTurnSlowerKey", freeCamTurnSlowerKey);

    char title[256] = {};
    char path[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, iniPath.c_str(), -1, path, sizeof(path), nullptr, nullptr);
    GetPrivateProfileStringA("Hook", "WindowTitle", "", title, sizeof(title), path);
    windowTitle = title;
}
