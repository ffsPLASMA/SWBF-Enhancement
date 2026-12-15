-- 06_units.lua -- table-based helpers on top of the SWBFE_Char*/Get*/Set* functions (Units.cpp).
-- Characters are addressed by index: 0 is the local player, the rest are other players and bots.
-- Works only while a match is running; outside a match the lists are empty.

-- SWBFE_SplitIndices("0,3,5") -> {0, 3, 5}
function SWBFE_SplitIndices(s)
    local t = {}
    if not s or s == "" then return t end
    local pos = 1
    while 1 do
        local a, b = strfind(s, ",", pos, 1)
        if not a then
            tinsert(t, tonumber(strsub(s, pos)))
            break
        end
        tinsert(t, tonumber(strsub(s, pos, a - 1)))
        pos = b + 1
    end
    return t
end

-- SWBFE_GetChars([team [, aliveOnly]]) -> table of indices (team nil = every team)
function SWBFE_GetChars(team, aliveOnly)
    return SWBFE_SplitIndices(SWBFE_CharList(team or -1, aliveOnly or 0))
end

-- SWBFE_GetBots([team [, aliveOnly]]) -> like SWBFE_GetChars, without the local player (index 0)
function SWBFE_GetBots(team, aliveOnly)
    local all, out = SWBFE_GetChars(team, aliveOnly), {}
    local i = 1
    while i <= getn(all) do
        if all[i] ~= 0 then tinsert(out, all[i]) end
        i = i + 1
    end
    return out
end

-- SWBFE_GetPlayer() -> 0 (index of the local player)
function SWBFE_GetPlayer()
    return 0
end

-- SWBFE_FindCharacter(name [, exact]) -> index or nil. Case-insensitive; matches a part of
-- the name unless exact is 1.
function SWBFE_FindCharacter(name, exact)
    if not name then return nil end
    local want = strlower(name)
    local all = SWBFE_GetChars()
    local i = 1
    while i <= getn(all) do
        local n = SWBFE_CharName(all[i])
        if n then
            n = strlower(n)
            if n == want or (exact ~= 1 and strfind(n, want, 1, 1)) then return all[i] end
        end
        i = i + 1
    end
    return nil
end

-- SWBFE_ListChars([team]) -- prints "index  team  alive  name  x y z" for each character.
function SWBFE_ListChars(team)
    local all = SWBFE_GetChars(team)
    local i = 1
    while i <= getn(all) do
        local c = all[i]
        local x, y, z = SWBFE_GetPos(c)
        local alive = "dead"
        if SWBFE_CharIsAlive(c) then alive = "alive" end
        local where = ""
        if x then where = format("%.1f %.1f %.1f", x, y, z) end
        print(format("%3d  team %s  %-5s  %s  %s", c, tostring(SWBFE_CharTeam(c)), alive,
                     SWBFE_CharName(c) or "?", where))
        i = i + 1
    end
    print(getn(all) .. " characters")
end

-- SWBFE_Launch(i [, up]) -- throws a character into the air (default 15 units/s upwards).
function SWBFE_Launch(i, up)
    local vx, vy, vz = SWBFE_GetVelocity(i)
    if not vx then return nil end
    return SWBFE_SetVelocity(i, vx, up or 15, vz)
end

-- SWBFE_TeleportTo(i, j [, height]) -- moves character i on top of character j.
function SWBFE_TeleportTo(i, j, height)
    local x, y, z = SWBFE_GetPos(j)
    if not x then return nil end
    return SWBFE_SetPos(i, x, y + (height or 2), z)
end
