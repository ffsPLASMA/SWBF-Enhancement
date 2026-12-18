# SWBFE: Lua functions for characters and units

These functions let scripts find players and bots and move, turn, push, heal or kill them.
They are added by SWBFE.dll (`Hook/src/Units.cpp`); the table helpers come from
`SWBFE/scripts/06_units.lua`. They only work during a match.

> **Status: untested in game.** The memory layout was worked out from Battlefront.exe, not
> observed live. Every call is guarded: if something is wrong it returns `nil` instead of
> crashing. Please report what works and what returns nil.

## Characters

A *character* is a player slot (you or a bot), addressed by an **index**. Index `0` is the local
player. A character keeps its index for the whole match, through deaths and respawns. When it is
dead, functions that need a body (position, health and so on) return `nil`.

Teams are numbers: `1` and `2` are the two armies. The other numbers (0 to 7) are probably
neutral units and local natives such as Ewoks or Jawas.

| Function | Returns | What it does |
|---|---|---|
| `SWBFE_CharCount()` | number | Number of character slots. |
| `SWBFE_CharList([team], [aliveOnly])` | string | Indices as a comma-separated string, e.g. `"0,3,5"`. `team` -1 or nil means every team; `aliveOnly` 1 skips dead characters. |
| `SWBFE_CharName(i)` | string or nil | Name shown in game (player name, or the bot's name). |
| `SWBFE_CharTeam(i)` | number or nil | Team of the character. |
| `SWBFE_CharIsAlive(i)` | 1 or nil | Whether the character currently has a body. |

Helpers from 06_units.lua:

| Function | Returns | What it does |
|---|---|---|
| `SWBFE_GetChars([team], [aliveOnly])` | table | Same as `SWBFE_CharList`, as a table of indices. |
| `SWBFE_GetBots([team], [aliveOnly])` | table | Same, without the local player (index 0). |
| `SWBFE_GetPlayer()` | 0 | Index of the local player. |
| `SWBFE_FindCharacter(name, [exact])` | index or nil | Case-insensitive name search. Matches part of the name unless `exact` is 1. |
| `SWBFE_ListChars([team])` | nothing | Prints index, team, alive or dead, name and position for each character. |
| `SWBFE_Launch(i, [up])` | 1 or nil | Throws the character upwards (default 15 units/s). |
| `SWBFE_TeleportTo(i, j, [height])` | 1 or nil | Puts character `i` on top of character `j` (default 2 units above). |

## The controlled object

These work on whatever the character controls right now. That is usually its soldier, but for
a character sitting in a vehicle or turret it is probably the vehicle (untested).

| Function | Returns | What it does |
|---|---|---|
| `SWBFE_GetPos(i)` | x, y, z | World position. Y is up. |
| `SWBFE_SetPos(i, x, y, z)` | 1 or nil | Teleports. Leave an argument nil to keep that coordinate. |
| `SWBFE_GetVelocity(i)` | x, y, z | Velocity in units per second. |
| `SWBFE_SetVelocity(i, x, y, z)` | 1 or nil | Sets velocity. Nil arguments keep the current value. |
| `SWBFE_GetRotation(i)` | yaw, pitch | Heading in degrees, from the object's forward vector. |
| `SWBFE_SetRotation(i, yaw)` | 1 or nil | Turns the object to face `yaw` degrees and stands it upright. Soldiers may snap back to the aim direction of their controller. |
| `SWBFE_GetMatrix(i)` | 16 numbers | Full transform: right xyzw, up xyzw, forward xyzw, position xyzw. |
| `SWBFE_SetMatrix(i, m1 .. m16)` | 1 or nil | Sets the full transform; nil arguments keep the current value. |
| `SWBFE_GetHealth(i)` | hp, maxHp | Current and maximum health. |
| `SWBFE_SetHealth(i, hp)` | 1 or nil | Sets health through the game's damage code, so `0` kills properly. |
| `SWBFE_Kill(i)` | 1 or nil | Kills the character, the same way the game's suicide does. |

## Examples

Type these into the console window (or put them in a script):

```lua
SWBFE_ListChars()                         -- who is on the map
SWBFE_Launch(0, 40)                       -- launch yourself
local b = SWBFE_FindCharacter("wookiee")  -- first bot whose name contains "wookiee"
if b then SWBFE_TeleportTo(b, 0) end      -- drop it on your head

-- kill every bot on team 2
local bots = SWBFE_GetBots(2, 1)
local k = 1
while k <= getn(bots) do SWBFE_Kill(bots[k]); k = k + 1 end
```

Per-frame effects belong in `SWBFE_OnUpdate` (about 10 times a second). During a match, guard
them with `if SWBFE_IsNewestState() then ... end`, because the update runs in every Lua state.

## How it works

The character manager is a global pointer at RVA `0x62EA50`. It holds the character array
(`+0x3C`, count at `+0x38`, 0xE8 bytes per character) and eight team objects (`+0x18`). Each
character stores its name at `+0x1C`, its team at `+0xA0` and the object it controls at `+0xB4`. That object's
virtual functions give the game object, and the game object's virtual functions read and write
its transform and velocity. Health lives at game object `+0x08`; `SWBFE_SetHealth` calls the
game's own setter at RVA `0xC80A0`.
