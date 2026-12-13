-- Entries for the SWBFE in-game debug menu (open with F1, see MenuKey in SWBFE.ini).
-- Each entry is { "label", function() ... end }. The table is re-read every time the menu opens,
-- so you can change it from the console too, e.g.
--   tinsert(SWBFE_Menu, { "Say hi", function() print("hi") end })
--
-- Engine debug commands (from the game's leftover "debugmenu" console directory) are toggles.
-- Their output appears in the SWBFE console/log as [engine] ...

SWBFE_Menu = {
    { "Toggle invincibility",       function() SWBFE_Exec("debugmenu.invincible") end },
    { "Toggle unlimited ammo",      function() SWBFE_Exec("debugmenu.unlimitedammo") end },
    { "Toggle frame-rate display",  function() SWBFE_Exec("debugmenu.framerate") end },
    { "Toggle collision rendering", function() SWBFE_Exec("debugmenu.rendercollision") end },
    { "Toggle holograms",           function() SWBFE_Exec("debugmenu.ToggleHolos") end },
    { "Toggle free camera (F9)",    function() SWBFE_ToggleFreeCam() end },
    { "Free cam: fly where you look", function() SWBFE_Exec("FreeCameraQuakeMode") end },
    { "Free cam: invert mouse Y",   function() SWBFE_Exec("FreeCameraInvertAxis") end },
    { "Free cam: freeze camera",    function() SWBFE_Exec("FreeCameraStop") end },
    { "Skip player",                function() SWBFE_Exec("debugmenu.skipplayer") end },
    { "List engine commands",       function() SWBFE_Exec("debugmenu") end },
    { "Print game time",            function() print("Time since start: " .. SWBFE_GetTime() .. "s") end },
}
