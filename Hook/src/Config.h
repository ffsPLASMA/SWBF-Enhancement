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
    bool        devMenus        = true;   // DevMenus=1   show the developers' "Fake Console" and "Free Cam" in the pause menu

    // Free camera. Keys accept names (F1..F24, Space, Ctrl, Shift, Alt, PageUp, PageDown, Home, End,
    // Insert, Delete, A..Z, 0..9) or virtual-key codes (0x20). 0 / None disables a key.
    bool        freeCamKeys     = true;   // FreeCamKeys=1  add keyboard keys to the free camera
    int         freeCamToggleKey= 0x78;   // FreeCamToggleKey=F9   toggle the free camera in-game
    int         freeCamUpKey    = 0x20;   // FreeCamUpKey=Space
    int         freeCamDownKey  = 0x11;   // FreeCamDownKey=Ctrl
    int         freeCamFasterKey= 0x21;   // FreeCamFasterKey=PageUp     each tap: move speed x1.25
    int         freeCamSlowerKey= 0x22;   // FreeCamSlowerKey=PageDown   each tap: move speed x0.8
    int         freeCamTurnFasterKey = 0x24; // FreeCamTurnFasterKey=Home  each tap: turn speed x1.25
    int         freeCamTurnSlowerKey = 0x23; // FreeCamTurnSlowerKey=End   each tap: turn speed x0.8
    std::string windowTitle;              // WindowTitle=   custom window title (empty = keep)

    static Config& Get();
    void Load(const std::wstring& iniPath);
};
