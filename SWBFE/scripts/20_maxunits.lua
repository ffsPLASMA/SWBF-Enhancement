MaxUnits = {
    enabled        = 1,
    unitCount      = 64,
    reinforcements = 1000,
    aggressiveness = 1.0,
}

SWBFE_OnMapLoad(function()
    if MaxUnits.enabled ~= 1 then return end
	
	ScriptCB_SetNumBots(192)
	
    for team = 0, 2 do
        SetUnitCount(team, MaxUnits.unitCount)
        SetReinforcementCount(team, MaxUnits.reinforcements)
        SetTeamAggressiveness(team, MaxUnits.aggressiveness)
    end
	
    print("max team/bots loaded! units=" .. MaxUnits.unitCount .. " tickets=" .. MaxUnits.reinforcements)
end)
