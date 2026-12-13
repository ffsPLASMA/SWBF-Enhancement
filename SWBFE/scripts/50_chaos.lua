-- SWBFE Chaos Mode
-- ================
-- Runs on every map load (single player only) and throws a random "chaos event" at the battle every
-- 20-40 seconds: drunk camera, civil war, berserk AI, god mode, ticket shuffles and more.
-- An on-screen banner announces each event. Everything is also written to SWBFE\swbfe.log.
--
-- Settings: change the values in the Chaos table below, or at runtime from the console, e.g.
--   SWBFE_Broadcast("Chaos.enabled = 0")              -- switch chaos off
--   SWBFE_Broadcast("Chaos_Trigger()")                -- start a random event now
--   SWBFE_Broadcast("Chaos_Trigger('Civil war')")     -- start a specific event
-- (The console talks to the interface's Lua state; chaos lives in the mission's state, so use
--  SWBFE_Broadcast to reach it.)
-- The F1 menu has entries for both.
--
-- Written for Lua 4.0 (the game's version): no "#", no "local function", and inner functions can
-- only see globals, so all state lives in the global Chaos table.

Chaos = {
    enabled     = 1,      -- 1 = on, 0 = off
    setupChaos  = 1,      -- 1 = also tweak the mission setup when the map loads (see Chaos_OnMapLoaded)
    firstDelay  = 15,     -- seconds after the map starts before the first event
    minDelay    = 5,     -- seconds between events (random between min and max)
    maxDelay    = 10,
    allowDeath  = 1,      -- 1 = include "Russian roulette" (may kill you)
    disabled    = {},     -- names of events to skip, e.g. Chaos.disabled["Ticket shuffle"] = 1

    -- internal state
    active = nil, effect = nil, nextAt = nil, lastReal = nil, lastMission = nil,
    aggr = { [1] = 0.9, [2] = 0.9 },        -- AI aggressiveness from the mission script (restored after events)
    spawnDelay = nil,                       -- SetSpawnDelay arguments from the mission script
    fov = nil,                              -- camera FOV before an FOV event
    teams = {},                             -- teams that got unit classes (team 3 = local natives)
    created = 0,                            -- when this Lua state ran the script (set below)
}

-- ---------------------------------------------------------------------------------------------
-- Helpers
-- ---------------------------------------------------------------------------------------------

function Chaos_Log(msg)
    if SWBFE_Log then SWBFE_Log("[chaos] " .. msg) else print("[chaos] " .. msg) end
end

function Chaos_Announce(text, seconds)
    Chaos_Log(text)
    if SWBFE_ShowText then SWBFE_ShowText(text, seconds or 4) end
end

-- Real time in seconds (keeps running while paused; pauses are detected separately).
function Chaos_Now()
    return SWBFE_GetTime()
end

-- Mission time, used only to notice that the game is paused (it stops advancing).
function Chaos_MissionTime()
    if type(ScriptCB_GetMissionTime) == "function" then return ScriptCB_GetMissionTime() end
    return nil
end

-- Runs an engine console command quietly and returns its output text ("" if none).
function Chaos_Exec(cmd)
    local out = SWBFE_Exec(cmd, 1)
    if type(out) == "string" then return out end
    return ""
end

-- Engine toggles ("debugmenu.invincible" etc.) print "name = 0/1"; this sets them to a known state.
function Chaos_SetToggle(cmd, want)
    local out = Chaos_Exec(cmd)
    local _, _, v = strfind(out, "=%s*(%d)")
    if v and tonumber(v) ~= want then Chaos_Exec(cmd) end
end

function Chaos_GetFov()
    local _, _, v = strfind(Chaos_Exec("fov"), "([%d%.]+)")
    return tonumber(v)
end

function Chaos_SetFov(deg)
    Chaos_Exec(format("fov %.1f", deg))
end

function Chaos_RestoreFov()
    if Chaos.fov then Chaos_SetFov(Chaos.fov) end
end

function Chaos_RestoreAggressiveness()
    SetTeamAggressiveness(1, Chaos.aggr[1] or 0.9)
    SetTeamAggressiveness(2, Chaos.aggr[2] or 0.9)
end

-- ---------------------------------------------------------------------------------------------
-- Events. Each has: name, text (banner), duration (0 = instant), start(), tick(elapsed), stop()
-- ---------------------------------------------------------------------------------------------

Chaos.events = {
    {
        name = "Drunk camera", text = "DRUNK CAMERA! Who spiked the blue milk?", duration = 15,
        start = function() Chaos.fov = Chaos_GetFov() or 70 end,
        tick  = function(e) Chaos_SetFov(Chaos.fov + 35 * sin(e * 140)) end,
        stop  = function() Chaos_RestoreFov() end,
    },
    {
        name = "Civil war", text = "CIVIL WAR! Trust no one, not even your own side!", duration = 20,
        start = function() SetTeamAsEnemy(1, 1); SetTeamAsEnemy(2, 2) end,
        stop  = function() SetTeamAsFriend(1, 1); SetTeamAsFriend(2, 2); Chaos_Announce("The civil war is over.", 3) end,
    },
    {
        name = "Ceasefire", text = "CEASEFIRE... for now", duration = 12,
        start = function() SetTeamAsNeutral(1, 2); SetTeamAsNeutral(2, 1) end,
        stop  = function() SetTeamAsEnemy(1, 2); SetTeamAsEnemy(2, 1); Chaos_Announce("Ceasefire over. FIGHT!", 3) end,
    },
    {
        name = "Berserkers", text = "BERSERKERS! The AI has lost its mind", duration = 25,
        start = function() SetTeamAggressiveness(1, 1.0); SetTeamAggressiveness(2, 1.0) end,
        stop  = function() Chaos_RestoreAggressiveness() end,
    },
    {
        name = "Pacifists", text = "PACIFISTS! Make love, not war", duration = 15,
        start = function() SetTeamAggressiveness(1, 0.0); SetTeamAggressiveness(2, 0.0) end,
        stop  = function() Chaos_RestoreAggressiveness() end,
    },
    {
        name = "God mode", text = "YOU ARE INVINCIBLE (for 15 seconds)", duration = 15,
        start = function() Chaos_SetToggle("debugmenu.invincible", 1) end,
        stop  = function() Chaos_SetToggle("debugmenu.invincible", 0); Chaos_Announce("Mortal again.", 3) end,
    },
    {
        name = "Bottomless clips", text = "UNLIMITED AMMO! Spray and pray", duration = 20,
        start = function() Chaos_SetToggle("debugmenu.unlimitedammo", 1) end,
        stop  = function() Chaos_SetToggle("debugmenu.unlimitedammo", 0) end,
    },
    {
        name = "Ticket shuffle", text = "TICKET SHUFFLE! Reinforcements redistributed", duration = 0,
        start = function()
            local a, b = random(40, 250), random(40, 250)
            SetReinforcementCount(1, a); SetReinforcementCount(2, b)
            Chaos_Log(format("tickets now %d / %d", a, b))
        end,
    },
    {
        name = "Russian roulette", text = "RUSSIAN ROULETTE...", duration = 3, needsDeath = 1,
        stop = function()
            if random(6) == 1 then Chaos_Announce("BANG!", 3); ScriptCB_PlayerSuicide(0)
            else Chaos_Announce("*click* ... you live.", 3) end
        end,
    },
}

-- ---------------------------------------------------------------------------------------------
-- Engine
-- ---------------------------------------------------------------------------------------------

function Chaos_FindEvent(name)
    for i = 1, getn(Chaos.events) do
        if Chaos.events[i].name == name then return Chaos.events[i] end
    end
    return nil
end

function Chaos_PickEvent()
    local pool = {}
    for i = 1, getn(Chaos.events) do
        local ev = Chaos.events[i]
        if not Chaos.disabled[ev.name] and (not ev.needsDeath or Chaos.allowDeath == 1)
           and ev ~= Chaos.lastEvent then
            tinsert(pool, ev)
        end
    end
    if getn(pool) == 0 then return nil end
    return pool[random(getn(pool))]
end

function Chaos_EndEffect()
    local ev = Chaos.effect
    Chaos.effect = nil
    if ev and ev.stop then ev.stop() end
end

function Chaos_StartEvent(ev, now)
    if Chaos.effect then Chaos_EndEffect() end
    Chaos.lastEvent = ev
    Chaos_Announce(ev.text, 4)
    if ev.start then ev.start() end
    if ev.duration and ev.duration > 0 then
        Chaos.effect = ev
        Chaos.effectStart = now
        Chaos.effectEnd = now + ev.duration
    elseif ev.stop then
        ev.stop()
    end
    Chaos.nextAt = now + (ev.duration or 0) + random(Chaos.minDelay, Chaos.maxDelay)
end

-- Console: SWBFE_Broadcast("Chaos_Status()") -- prints the current state to the log.
function Chaos_Status()
    if not Chaos.active then return end
    local now = Chaos_Now()
    Chaos_Log(format("enabled=%s now=%.1f next=%s effect=%s missionTime=%s",
        tostring(Chaos.enabled), now, Chaos.nextAt and format("%.1f", Chaos.nextAt) or "-",
        Chaos.effect and Chaos.effect.name or "-", tostring(Chaos_MissionTime())))
end

-- Console / menu: start an event now (random, or by name).
function Chaos_Trigger(name)
    if not Chaos.active then return end
    local ev
    if name then ev = Chaos_FindEvent(name) else ev = Chaos_PickEvent() end
    if not ev then Chaos_Log("no such event: " .. tostring(name)); return end
    Chaos_StartEvent(ev, Chaos_Now())
end

function Chaos_Toggle()
    if Chaos.enabled == 1 then
        Chaos.enabled = 0
        Chaos_EndEffect()
        Chaos_Announce("Chaos mode OFF", 3)
    else
        Chaos.enabled = 1
        Chaos.nextAt = nil
        Chaos_Announce("Chaos mode ON", 3)
    end
end

-- Called about 10 times a second by SWBFE (SWBFE_OnUpdate), in every Lua state.
--
-- The game runs the mission script (ScriptInit) in its own Lua state and then plays the match in a
-- second state created right after it, so the mission state only does the setup changes and leaves a
-- note (SWBFE_SetShared); the newest state created within a few seconds of that note runs the events.
function Chaos_Update()
    -- Fallback: if the map-load hook did not fire (ScriptInit already defined), start anyway.
    local mt0 = Chaos_MissionTime()
    if not Chaos.loadSeen and type(ScriptInit) == "function" and mt0 and mt0 > 0
       and (not Chaos.wrapped or mt0 > 5) then
        Chaos_OnMapLoaded(1)
    end

    if not SWBFE_IsNewestState() then return end
    if not Chaos.active then
        local t = tonumber(SWBFE_GetShared("chaos.mission") or "")
        if t and Chaos.created >= t - 2 and Chaos.created <= t + 10 then Chaos_Activate() end
    end
    if not Chaos.active or Chaos.enabled ~= 1 then return end

    local now = Chaos_Now()
    local mt = Chaos_MissionTime()
    local last = Chaos.lastReal or now
    Chaos.lastReal = now

    -- Paused (mission time not moving): push all timers back so nothing happens meanwhile.
    -- Only trusted once mission time has been seen to advance (in some states it is constant).
    if mt and Chaos.lastMission and mt ~= Chaos.lastMission then Chaos.mtMoves = 1 end
    if Chaos.mtMoves and mt and Chaos.lastMission and mt == Chaos.lastMission then
        local dt = now - last
        if Chaos.nextAt then Chaos.nextAt = Chaos.nextAt + dt end
        if Chaos.effect then
            Chaos.effectStart = Chaos.effectStart + dt
            Chaos.effectEnd = Chaos.effectEnd + dt
        end
        return
    end
    Chaos.lastMission = mt

    if Chaos.effect then
        if Chaos.effect.tick then Chaos.effect.tick(now - Chaos.effectStart) end
        if now >= Chaos.effectEnd then Chaos_EndEffect() end
    end

    if not Chaos.nextAt then
        Chaos.nextAt = now + Chaos.firstDelay
        Chaos_Log(format("first event in %d s", Chaos.firstDelay))
    end
    if not Chaos.effect and now >= Chaos.nextAt then
        local ev = Chaos_PickEvent()
        if ev then Chaos_StartEvent(ev, now) else Chaos.nextAt = now + Chaos.maxDelay end
    end
end

-- Starts the event loop in the state that plays the match.
function Chaos_Activate()
    Chaos.active = 1
    randomseed(floor(SWBFE_GetTime() * 1000))
    -- Values the mission script set (recorded in the mission state), restored after events.
    Chaos.aggr[1] = tonumber(SWBFE_GetShared("chaos.aggr1") or "") or Chaos.aggr[1]
    Chaos.aggr[2] = tonumber(SWBFE_GetShared("chaos.aggr2") or "") or Chaos.aggr[2]
    local d1 = tonumber(SWBFE_GetShared("chaos.spawn1") or "")
    local d2 = tonumber(SWBFE_GetShared("chaos.spawn2") or "")
    if d1 and d2 then Chaos.spawnDelay = { d1, d2 } end
    Chaos_Log("CHAOS MODE ACTIVE")
end

-- Runs right after the mission script's ScriptInit (or late, from the fallback above).
function Chaos_OnMapLoaded(late)
    if Chaos.loadSeen then return end
    Chaos.loadSeen = 1
    if Chaos.enabled ~= 1 then return end
    if (ScriptCB_InMultiplayer and ScriptCB_InMultiplayer()) or (ScriptCB_InNetGame and ScriptCB_InNetGame()) then
        Chaos_Log("multiplayer game - chaos mode stays off")
        return
    end

    if Chaos.setupChaos == 1 and not late then
        -- Load-time tweaks (only allowed while the mission is being set up):
        -- angrier AI, faster respawns, more reinforcements, and the local natives
        -- (team 3, e.g. Jawas, Ewoks, Gungans) hostile to everyone.
        Chaos_origAggr(1, 1.0); Chaos_origAggr(2, 1.0)
        Chaos.aggr[1] = 1.0; Chaos.aggr[2] = 1.0
        Chaos_origSpawnDelay(3.0, 0.25); Chaos.spawnDelay = { 3.0, 0.25 }
        if Chaos.tickets then
            for team = 1, 2 do
                if Chaos.tickets[team] and Chaos.tickets[team] > 0 then
                    Chaos_origTickets(team, floor(Chaos.tickets[team] * 1.5))
                end
            end
        end
        if Chaos.teams[3] then
            SetTeamAsEnemy(3, 1); SetTeamAsEnemy(3, 2); SetTeamAsEnemy(1, 3); SetTeamAsEnemy(2, 3)
        end
        Chaos_Log("mission setup changed (AI aggression, respawn, reinforcements, natives)")
    end

    SWBFE_SetShared("chaos.aggr1", tostring(Chaos.aggr[1]))
    SWBFE_SetShared("chaos.aggr2", tostring(Chaos.aggr[2]))
    if Chaos.spawnDelay then
        SWBFE_SetShared("chaos.spawn1", tostring(Chaos.spawnDelay[1]))
        SWBFE_SetShared("chaos.spawn2", tostring(Chaos.spawnDelay[2]))
    end
    SWBFE_SetShared("chaos.mission", tostring(SWBFE_GetTime()))
end

Chaos.created = SWBFE_GetTime()

-- ---------------------------------------------------------------------------------------------
-- Hooks
-- ---------------------------------------------------------------------------------------------

-- Remember what the mission script sets, so events can restore it afterwards.
if type(SetTeamAggressiveness) == "function" and not Chaos_origAggr then
    Chaos_origAggr = SetTeamAggressiveness
    SetTeamAggressiveness = function(team, value)
        if not Chaos.loadSeen then Chaos.aggr[team] = value end
        Chaos_origAggr(team, value)
    end
end
if type(SetSpawnDelay) == "function" and not Chaos_origSpawnDelay then
    Chaos_origSpawnDelay = SetSpawnDelay
    SetSpawnDelay = function(a, b)
        if not Chaos.loadSeen then Chaos.spawnDelay = { a, b } end
        Chaos_origSpawnDelay(a, b)
    end
end
if type(SetReinforcementCount) == "function" and not Chaos_origTickets then
    Chaos_origTickets = SetReinforcementCount
    SetReinforcementCount = function(team, count)
        if not Chaos.loadSeen then
            if not Chaos.tickets then Chaos.tickets = {} end
            Chaos.tickets[team] = count
        end
        Chaos_origTickets(team, count)
    end
end

if type(AddUnitClass) == "function" and not Chaos_origAddUnitClass then
    Chaos_origAddUnitClass = AddUnitClass
    AddUnitClass = function(team, class, count)
        Chaos.teams[team] = 1
        Chaos_origAddUnitClass(team, class, count)
    end
end

-- Map load: wrap the mission's ScriptInit when the mission script defines it.
function Chaos_WrapScriptInit(fn)
    Chaos.wrapped = 1
    Chaos.origInit = fn
    return function()
        Chaos.origInit()
        Chaos_OnMapLoaded()
    end
end

if type(ScriptInit) == "function" then
    ScriptInit = Chaos_WrapScriptInit(ScriptInit)
elseif type(rawset) == "function" and type(globals) == "function" then
    -- Lua 4 "setglobal" tag method on nil: fires when a new global is assigned.
    -- Must never fail: an error here stops the game. (The game's Lua build has no rawsetglobal.)
    Chaos.prevSetGlobal = gettagmethod(tag(nil), "setglobal")
    settagmethod(tag(nil), "setglobal", function(name, old, new)
        if name == "ScriptInit" and type(new) == "function" then new = Chaos_WrapScriptInit(new) end
        if Chaos.prevSetGlobal then Chaos.prevSetGlobal(name, old, new)
        else rawset(globals(), name, new) end
    end)
end
-- If neither applies, Chaos_Update's fallback still starts chaos a few seconds into the match.

-- Per-frame update (chain any SWBFE_OnUpdate defined by an earlier script).
Chaos.prevUpdate = SWBFE_OnUpdate
function SWBFE_OnUpdate()
    if Chaos.prevUpdate then Chaos.prevUpdate() end
    Chaos_Update()
end

-- F1 menu entries.
if type(SWBFE_Menu) == "table" then
    -- The menu runs in the interface's Lua state, chaos runs in the mission's: broadcast to all states.
    tinsert(SWBFE_Menu, { "Chaos: on / off",         function() SWBFE_Broadcast("if Chaos and Chaos.active then Chaos_Toggle() end") end })
    tinsert(SWBFE_Menu, { "Chaos: random event now", function() SWBFE_Broadcast("if Chaos and Chaos.active then Chaos_Trigger() end") end })
end
