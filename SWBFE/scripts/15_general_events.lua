-- Kill feed in the log
SWBFE_On("death", function(e)
    local victim = SWBFE_CharName(e.victim) or "?"
    if e.killer then
        print((SWBFE_CharName(e.killer) or "?") .. " -> " .. victim .. " (" .. e.kind .. ")")
    else
        print(victim .. " died")
    end
end)

-- Heal the killer to full after every kill
SWBFE_On("death", function(e)
    if e.kind == "kill" and e.killer then
        local hp, maxHp = SWBFE_GetHealth(e.killer)
        if maxHp then SWBFE_SetHealth(e.killer, maxHp) end
    end
end)

-- Throw player/bots into the air when they spawn
SWBFE_On("spawn", function(e)
    SWBFE_Launch(e.char, 10)
end)

-- Kill streaks for the local player
Streak = { count = 0 }
SWBFE_On("death", function(e)
    if e.victim == 0 then Streak.count = 0 end
    if e.killer == 0 and e.kind == "kill" then
        Streak.count = Streak.count + 1
        if Streak.count == 5 then SWBFE_ShowText("5 kills in a row!", 3) end
    end
end)