-- Max units: more bots and reinforcements on every map.
-- Runs right after the mission's own setup (see 05_mapload.lua); set directly, the mission would
-- overwrite these values.
--
-- Lua 4 has no true/false: use 1 / 0 and compare with == 1.

MaxUnits = {
    enabled        = 1,     -- 1 = on, 0 = off
    unitCount      = 64,    -- units per team on the battlefield at once
    reinforcements = 1000,  -- tickets per team
    aggressiveness = 1.0,   -- AI aggressiveness 0..1
}

SWBFE_OnMapLoad(function()
    if MaxUnits.enabled ~= 1 then return end
    for team = 1, 2 do                      -- 1 and 2 are the two armies (3+ are natives/locals)
        SetUnitCount(team, MaxUnits.unitCount)
        SetReinforcementCount(team, MaxUnits.reinforcements)
        SetTeamAggressiveness(team, MaxUnits.aggressiveness)
    end
    print("max team/bots loaded! units=" .. MaxUnits.unitCount .. " tickets=" .. MaxUnits.reinforcements)
end)
