#pragma once
#include <string>

// Values from the [Hook] section of SWBFE.ini (next to SWBFE.dll).
struct Config
{
    bool        console         = false;  // Console=1      open a console window with the log
    bool        luaPrint        = true;   // LuaPrint=1     route Lua print() to the log
    bool        autorunScripts  = true;   // AutorunScripts=1  run SWBFE\scripts\*.lua in every Lua state
    bool        showFpsInTitle  = false;  // ShowFpsInTitle=1  FPS counter in the window title
    bool        borderless      = false;  // Borderless=1   strip the window frame (use with /win)
    bool        debugMenu       = true;   // DebugMenu=1   overlay menu built from the Lua table SWBFE_Menu
    int         menuKey         = 0x70;   // MenuKey=0x70  virtual-key code that opens it (0x70 = F1)
    bool        runInBackground = true;   // RunInBackground=1  keep running when the window loses focus
    std::string windowTitle;              // WindowTitle=   custom window title (empty = keep)

    static Config& Get();
    void Load(const std::wstring& iniPath);
};
