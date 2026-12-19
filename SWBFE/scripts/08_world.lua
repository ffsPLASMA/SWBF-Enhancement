-- 08_world.lua -- lighting and fog helpers.
-- Lighting uses the engine console's own commands (found in the exe):
--   Lighting.SunColor / ShadowColor / AmbientColor / TopAmbientColor / BottomAmbientColor  "r g b" (0..255)
--   Lighting.SunDirection  "a b" (two angles in degrees, as printed by the game)
--   setfognear / setfogfar / setfogcolor
-- The colour commands read "%d %d %d" (checked in the exe); the fog syntax is a guess (untested).
-- Changes last until the map is reloaded. They need a running match.

function SWBFE__Light(cmd, r, g, b)
    if not r then return SWBFE_Exec("Lighting." .. cmd, 1) end   -- no args: returns current value
    return SWBFE_Exec(format("Lighting.%s %d %d %d", cmd, r, g or r, b or r), 1)
end

function SWBFE_SetSunColor(r, g, b)           return SWBFE__Light("SunColor", r, g, b) end
function SWBFE_SetShadowColor(r, g, b)        return SWBFE__Light("ShadowColor", r, g, b) end
function SWBFE_SetAmbientColor(r, g, b)       return SWBFE__Light("AmbientColor", r, g, b) end
function SWBFE_SetTopAmbientColor(r, g, b)    return SWBFE__Light("TopAmbientColor", r, g, b) end
function SWBFE_SetBottomAmbientColor(r, g, b) return SWBFE__Light("BottomAmbientColor", r, g, b) end

-- SWBFE_SetSunDirection(a, b): the two angles the game prints for Lighting.SunDirection
function SWBFE_SetSunDirection(a, b)
    return SWBFE_Exec(format("Lighting.SunDirection %f %f", a, b or 0), 1)
end

-- SWBFE_SetFog(near, far [, r, g, b])   (untested syntax)
function SWBFE_SetFog(near, far, r, g, b)
    if near then SWBFE_Exec(format("setfognear %f", near), 1) end
    if far then SWBFE_Exec(format("setfogfar %f", far), 1) end
    if r then SWBFE_Exec(format("setfogcolor %d %d %d", r, g or r, b or r), 1) end
end

-- Preset: dark, red-tinted night. Example of combining the functions above.
function SWBFE_NightMode()
    SWBFE_SetSunColor(40, 40, 70)
    SWBFE_SetAmbientColor(20, 20, 40)
    SWBFE_SetTopAmbientColor(25, 25, 50)
    SWBFE_SetBottomAmbientColor(10, 10, 20)
end

-- SWBFE_SpawnNear(name [, i [, distance [, height]]]) -> 1 or nil
-- Spawns an entity class distance metres (default 4) in front of character i (default 0, the player),
-- facing the same way. The class must be loaded on this map (SWBFE_ClassExists).
function SWBFE_SpawnNear(name, i, distance, height)
    i = i or 0
    distance = distance or 4
    local x, y, z = SWBFE_GetPos(i)
    if not x then return nil end
    local yaw = SWBFE_GetRotation(i) or 0
    -- Lua 4 math functions take degrees
    return SWBFE_Spawn(name, x + sin(yaw) * distance, y + (height or 0), z + cos(yaw) * distance, yaw)
end
