-- Example autorun script. Every *.lua file in SWBFE\scripts runs once in each Lua state
-- the game creates (front-end shell and every mission), right after the game has registered
-- its ScriptCB_* functions. Output goes to SWBFE\swbfe.log (and the console if enabled).
--
-- Functions added by SWBFE:
--   SWBFE_Log(...)         like print, always logged
--   SWBFE_GetVersion()     -> "0.1.0"
--   SWBFE_GetTime()        -> seconds since the game started
--   SWBFE_IsKeyDown(vk)    -> 1 if the virtual key is held, otherwise nil
--
-- This is Lua 4.0 (no "local function", use "local f = function() ... end"; no # operator, use getn).

print("SWBFE " .. SWBFE_GetVersion() .. " autorun at t=" .. SWBFE_GetTime() .. "s")

