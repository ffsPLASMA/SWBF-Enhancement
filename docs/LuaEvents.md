# SWBFE: game events for Lua

Scripts can listen for things that happen during a match: a character spawning, dying or taking
damage. The listener gets a table with the details. Events are raised by SWBFE.dll
(`Hook/src/Events.cpp`), and the listener functions come from `SWBFE/scripts/07_events.lua`.

> **Status: confirmed working in game (2026-12-18).** Deaths come from a hook on the game's own death handler. Spawns
> and damage are found by checking every character once per frame.

## Listening

| Function | Returns | What it does |
|---|---|---|
| `SWBFE_On(event, fn)` | id | Calls `fn(e)` every time `event` happens. Use `"*"` for every event. |
| `SWBFE_Off(id)` | 1 or nil | Removes a listener. |
| `SWBFE_ClearEvents([event])` | nothing | Removes all listeners, or all listeners of one event. |

If a listener raises an error, the error is written to the log and the other listeners still run.

Register listeners at the top level of a script in `SWBFE\scripts` (or from the console). Events go
to the Lua state that runs the match, and that state runs every autorun script. Do not register
inside `SWBFE_OnMapLoad`: that state closes right after the map has loaded.

## Events

Characters are given by index, so the functions in LuaUnits.md work on them (`SWBFE_CharName`,
`SWBFE_GetPos`, `SWBFE_SetHealth` and so on). Index 0 is the local player. `e.name` is always the
event name.

| Event | Fields |
|---|---|
| `"spawn"` | `char`, `team`, `health`, `x`, `y`, `z` |
| `"death"` | `victim`, `killer` (nil if nobody), `kind`, `team`, `killerTeam`, `x`, `y`, `z` (where the victim died) |
| `"damage"` | `char`, `attacker` (nil if unknown), `amount`, `health`, `maxHealth`, `team`, `x`, `y`, `z` |

`kind` is `"kill"`, `"teamkill"`, `"suicide"` or `"died"` (no killer, e.g. a fall). These are the
same rules the game uses for its "X killed Y" messages.

Notes:
- The killing blow raises `"death"` only, with no `"damage"` event.
- Healing raises no event.
- At the start of a match everyone already on the map raises `"spawn"`.
- Events are collected during the frame and delivered together, just before the frame is drawn.
  Changing characters in a listener (teleport, health, kill) is therefore safe.

## Examples

```lua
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

-- Throw the player into the air when they spawn
SWBFE_On("spawn", function(e)
    if e.char == 0 then SWBFE_Launch(0, 30) end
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
```

Lua 4 functions cannot change the local variables of the function around them, so keep state such
as the streak counter in a global table.

## How it works

- **Death:** `Character::OnDeath` (RVA `0x9B360`) is hooked. It runs once for each soldier death,
  before the game posts its HUD message. The killer is the first field of the health object's
  last-damage record (game object `+0x28`).
- **Spawn and damage:** every frame, each character's health is compared with the previous frame.
  A character counts as alive when it has a body with health above 0.
- **Delivery:** events are queued and then run in the newest Lua state as
  `SWBFE__Dispatch(name, table)`.
