-- SWBFE map-load helper
-- Lets other scripts run code right after a mission's own setup (its ScriptInit function).
--
-- Why: SWBFE runs autorun scripts as soon as a Lua state is created, which is BEFORE the mission
-- script runs. Anything you set directly (SetUnitCount, SetReinforcementCount, ...) is then
-- overwritten by the mission. Register a function instead:
--
--   SWBFE_OnMapLoad(function()
--       SetUnitCount(1, 64)
--   end)
--
-- Lua 4 note: there is no true/false in Lua 4. Use 1 and nil (0 counts as true!).

if not SWBFE_MapLoadHandlers then
    SWBFE_MapLoadHandlers = {}

    function SWBFE_OnMapLoad(fn)
        tinsert(SWBFE_MapLoadHandlers, fn)
    end

    function SWBFE__RunMapLoad()
        for i = 1, getn(SWBFE_MapLoadHandlers) do
            -- "x": an error in one handler is logged and does not stop the others or the game.
            call(SWBFE_MapLoadHandlers[i], {}, "x")
        end
    end

    function SWBFE__WrapInit(fn)
        SWBFE__OrigInit = fn
        return function()
            SWBFE__OrigInit()
            SWBFE__RunMapLoad()
        end
    end

    if type(ScriptInit) == "function" then
        ScriptInit = SWBFE__WrapInit(ScriptInit)
    elseif type(rawset) == "function" and type(globals) == "function" then
        -- Fires when the mission script defines ScriptInit. Must never fail (an error here stops the game).
        SWBFE__PrevSetGlobal = gettagmethod(tag(nil), "setglobal")
        settagmethod(tag(nil), "setglobal", function(name, old, new)
            if name == "ScriptInit" and type(new) == "function" then new = SWBFE__WrapInit(new) end
            if SWBFE__PrevSetGlobal then SWBFE__PrevSetGlobal(name, old, new)
            else rawset(globals(), name, new) end
        end)
    end
end
