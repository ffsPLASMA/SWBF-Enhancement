-- 07_events.lua -- event listeners for game events raised by SWBFE.dll (Events.cpp).
--
--   local id = SWBFE_On("death", function(e) print(SWBFE_CharName(e.victim) .. " died") end)
--   SWBFE_Off(id)
--
-- Events (each handler gets one table e; e.name is the event name):
--   "spawn"  e.char, e.team, e.health, e.x, e.y, e.z
--   "death"  e.victim, e.killer (nil if none), e.kind ("kill", "teamkill", "suicide", "died"),
--            e.team, e.killerTeam, e.x, e.y, e.z (where the victim died)
--   "damage" e.char, e.attacker (nil if unknown), e.amount, e.health, e.maxHealth, e.team, e.x, e.y, e.z
--   "*"      every event
-- Character indices work with the SWBFE_Char*/GetPos/... functions (see docs/LuaUnits.md).
-- Events are delivered once per frame in the newest Lua state (the one running the match).

if not SWBFE_Events then
    SWBFE_Events = { handlers = {}, nextId = 1 }
end

-- SWBFE_On(eventName, fn) -> id
function SWBFE_On(name, fn)
    if type(name) ~= "string" or type(fn) ~= "function" then
        print("SWBFE_On: usage SWBFE_On(\"death\", function(e) ... end)")
        return nil
    end
    local id = SWBFE_Events.nextId
    SWBFE_Events.nextId = id + 1
    local list = SWBFE_Events.handlers[name]
    if not list then
        list = {}
        SWBFE_Events.handlers[name] = list
    end
    tinsert(list, { id = id, fn = fn })
    return id
end

-- SWBFE_Off(id) -> 1 if a listener was removed
function SWBFE_Off(id)
    local name, list = next(SWBFE_Events.handlers, nil)
    while name do
        local i = 1
        while i <= getn(list) do
            if list[i].id == id then
                tremove(list, i)
                return 1
            end
            i = i + 1
        end
        name, list = next(SWBFE_Events.handlers, name)
    end
    return nil
end

-- SWBFE_ClearEvents([name]) -- removes every listener (of one event, or all)
function SWBFE_ClearEvents(name)
    if name then SWBFE_Events.handlers[name] = nil else SWBFE_Events.handlers = {} end
end

function SWBFE__RunHandlers(list, e)
    if not list then return end
    -- copy first, so handlers may add or remove listeners while running
    local copy, n = {}, getn(list)
    local i = 1
    while i <= n do copy[i] = list[i].fn; i = i + 1 end
    i = 1
    while i <= n do
        call(copy[i], { e }, "x")   -- an error in one handler is logged and does not stop the rest
        i = i + 1
    end
end

-- Called by SWBFE.dll.
function SWBFE__Dispatch(name, e)
    e.name = name
    SWBFE__RunHandlers(SWBFE_Events.handlers[name], e)
    SWBFE__RunHandlers(SWBFE_Events.handlers["*"], e)
end
