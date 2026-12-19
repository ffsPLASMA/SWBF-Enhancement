-- 09_spawn.lua -- load entity classes and spawn them.
-- Class names: docs/EntityList.md. Needs SWBFE_Spawn / SWBFE_ClassExists / SWBFE_LoadClasses (SWBFE.dll),
-- 05_mapload.lua and 08_world.lua.
--
-- Loading: a class can only be spawned once the map has loaded it.
--   * com_... classes are always loaded.
--   * Side classes (all_, imp_, cis_, rep_, gar_, des_, ewk_, wok_, gun_, geo_) live in SIDE\xxx.lvl.
--     SWBFE_SideFile finds the file from the name.
--   * Map classes (tat_, kas_, ...) need their file given, e.g. "TAT\\tat2.lvl".
--
-- Two ways to load:
--   SWBFE_PreloadClass(name [, file])  -- call from an autorun script; the class is loaded with the
--                                         map, the same way the mission loads its own units (safe).
--   SWBFE_LoadClassNow(name [, file])  -- loads during a match (EXPERIMENTAL: uses the game's in-game
--                                         loader; may stutter, run out of memory or crash).

SWBFE__sides = { all = 1, imp = 1, cis = 1, rep = 1, gar = 1, des = 1, ewk = 1, wok = 1, gun = 1, geo = 1 }

-- SWBFE_SideFile(name) -> "SIDE\\all.lvl" for "all_inf_soldier", nil if not a side class
function SWBFE_SideFile(name)
    local p = strlower(strsub(name, 1, 3))
    if strsub(name, 4, 4) == "_" and SWBFE__sides[p] then return "SIDE\\" .. p .. ".lvl" end
    return nil
end

-- file for a class: given file, or the side file, or nil (com_ classes need none)
function SWBFE__ClassFile(name, file)
    return file or SWBFE_SideFile(name)
end

-- ---------------------------------------------------------------- load with the map
if not SWBFE__preload then
    SWBFE__preload = {}   -- { {file, name}, ... }
    if SWBFE_OnMapLoad then
        SWBFE_OnMapLoad(function()
            for k = 1, getn(SWBFE__preload) do
                local e = SWBFE__preload[k]
                ReadDataFile(e[1], e[2])
                print("SWBFE_PreloadClass: loaded " .. e[2] .. " from " .. e[1])
            end
        end)
    end
end

-- SWBFE_PreloadClass(name [, file]) -> 1 or nil. Call from an autorun script (before the map loads).
function SWBFE_PreloadClass(name, file)
    file = SWBFE__ClassFile(name, file)
    if not file then
        print("SWBFE_PreloadClass: no file known for '" .. name .. "', pass it as the 2nd argument")
        return nil
    end
    for k = 1, getn(SWBFE__preload) do
        if SWBFE__preload[k][2] == name then return 1 end
    end
    tinsert(SWBFE__preload, { file, name })
    return 1
end

-- ---------------------------------------------------------------- load during a match
-- SWBFE_LoadClassNow(name [, file]) -> 1 if the class is loaded afterwards, else nil. EXPERIMENTAL.
function SWBFE_LoadClassNow(name, file)
    if SWBFE_ClassExists(name) then return 1 end
    file = SWBFE__ClassFile(name, file)
    if not file then
        print("SWBFE_LoadClassNow: no file known for '" .. name .. "', pass it as the 2nd argument")
        return nil
    end
    SWBFE_LoadClasses(file, name)
    if SWBFE_ClassExists(name) then return 1 end
    print("SWBFE_LoadClassNow: '" .. name .. "' is still not available after loading " .. file)
    return nil
end

-- SWBFE_SpawnClass(name [, i [, distance [, file]]]) -> 1 or nil
-- Like SWBFE_TrySpawn, but loads the class first (in-game loader) if it is missing.
function SWBFE_SpawnClass(name, i, distance, file)
    if not SWBFE_ClassExists(name) and not SWBFE_LoadClassNow(name, file) then
        SWBFE_ShowText(name .. " could not be loaded", 2)
        return nil
    end
    return SWBFE_TrySpawn(name, i, distance)
end

-- SWBFE_TrySpawn(name [, i [, distance [, height]]]) -> 1 or nil
-- Spawns `name` distance metres (default 4) in front of character i (default 0 = you).
-- If the class is not loaded, nothing is spawned and a message is shown instead.
function SWBFE_TrySpawn(name, i, distance, height)
    if not SWBFE_ClassExists(name) then
        print("SWBFE_TrySpawn: '" .. name .. "' is not loaded on this map")
        SWBFE_ShowText(name .. " is not loaded on this map", 2)
        return nil
    end
    if not SWBFE_SpawnNear(name, i or 0, distance or 4, height or 0) then
        print("SWBFE_TrySpawn: spawning '" .. name .. "' failed (see swbfe.log)")
        return nil
    end
    return 1
end

-- SWBFE_TrySpawnAt(name, x, y, z [, yaw]) -> 1 or nil: same, at a fixed position.
function SWBFE_TrySpawnAt(name, x, y, z, yaw)
    if not SWBFE_ClassExists(name) then
        print("SWBFE_TrySpawnAt: '" .. name .. "' is not loaded on this map")
        return nil
    end
    return SWBFE_Spawn(name, x, y, z, yaw or 0)
end

-- SWBFE_TrySpawnFirst({name1, name2, ...} [, i [, distance]]) -> name spawned, or nil
-- Spawns the first class in the list that is loaded. Handy for "any vehicle":
--   SWBFE_TrySpawnFirst({"imp_hover_speederbike", "all_hover_combatspeeder", "rep_hover_speederbike", "cis_hover_stap"})
function SWBFE_TrySpawnFirst(names, i, distance)
    for k = 1, getn(names) do
        if SWBFE_ClassExists(names[k]) then
            if SWBFE_SpawnNear(names[k], i or 0, distance or 6, 0) then return names[k] end
        end
    end
    print("SWBFE_TrySpawnFirst: none of the classes is loaded on this map")
    return nil
end

-- SWBFE_LoadedClasses({names}) -> table of the names that are loaded right now
function SWBFE_LoadedClasses(names)
    local out = {}
    for k = 1, getn(names) do
        if SWBFE_ClassExists(names[k]) then tinsert(out, names[k]) end
    end
    return out
end
