# Character and world properties (bonuses, scale, damage, gravity, light, fog)

Functions added by SWBFE.dll (`Hook/src/Props.cpp`) and `SWBFE/scripts/08_world.lua`.
Characters are given by index, as in LuaUnits.md (0 = local player). Functions return `nil`
when the character or value is not available, otherwise a value or `1`.

> **Status: untested in game.** The addresses come from static analysis of the Steam exe
> (see LuaParameters.md). Gravity is a plain memory write, scale also calls the game's bone-scale function; damage multipliers hook the
> game's damage function (Health::ApplyDamage, RVA 0xC71A0).

## Team bonuses

| Function | Description |
|---|---|
| `SWBFE_SetBonus(team, bonus, on?)` | Turns a bonus on (or off with `on = 0`) for a team, keeping its other bonuses. |
| `SWBFE_HasBonus(team, bonus)` | `1` if the team has it, else `nil`. |
| `SWBFE_GetBonusMask(team)` / `SWBFE_SetBonusMask(team, mask)` | The raw bit mask. |

`bonus` is a name (case, `_`, `-` and spaces ignored) or a bit number:

| Name(s) | Bit | Effect |
|---|---|---|
| `regeneration`, `medical`, `medical_supplies` | 1 | Soldiers slowly regain health. |
| `supplies` | 2 | Unused bonus: drops a random ammo / small health / large health power-up at each of the team's command posts every 10 s. |
| `sensorjam`, `sensor` | 4 | Jams the enemy radar. |
| `hero` | 8 | Hero available (needs SetHeroClass). |
| `reinforcements`, `reserves` | 16 | Extra reinforcements. |
| `sabotage` | 32 | Sabotage. |
| `sneakattack`, `sneak_attack`, `sneak` | 64 | One-off: enemy loses 20% of its starting reinforcements. |
| `advancedtraining`, `training` | 128 | Advanced Training. |

Set bonuses in the mission setup (`SWBFE_OnMapLoad`) so the game sees them from the start. It is not yet known whether the game clears the masks again when the match starts; if a bonus has no effect, set it again from the console once in the match.

## Soldier scale

| Function | Description |
|---|---|
| `SWBFE_GetScale(i)` | Scale of character `i`'s soldier class (1 = normal). `nil` if `i` is not on foot. |
| `SWBFE_SetScale(i, s)` | Scales **every soldier of the same class** as character `i` (e.g. all Rebel soldiers). Clamped to 0.1..10. |
| `SWBFE_SetScaleAll(s)` | Scales every soldier class that has someone on foot right now. Returns how many classes changed. |

This is the mechanism the "Jub Jub" easter egg uses: the scale belongs to the soldier class and is
applied to the `bone_root` bone of the class's animation skeleton. That means:

- It is per skeleton, not per soldier. Most human soldier classes share one default skeleton, so
  scaling any of them scales all of them (the game itself only scales classes with their own
  skeleton, like Jub Jub's Jawa). Classes with their own skeleton (likely droids, Wookiees and
  similar) scale on their own.
- The walk/run animation speed is adjusted to match the size.
- It is visual only. Hitboxes, collision, camera height and weapon positions stay the same size.
- It lasts the whole match, including respawns, and needs no re-applying. Classes nobody is using
  yet are not changed by `SWBFE_SetScaleAll`; call it again later if needed.
- Characters in vehicles are skipped (`nil`).

## Damage

| Function | Description |
|---|---|
| `SWBFE_SetDamageTaken(i, m)` / `SWBFE_GetDamageTaken(i)` | Multiplies all damage character `i` receives (0 = invulnerable, 2 = double). |
| `SWBFE_SetDamageDealt(i, m)` / `SWBFE_GetDamageDealt(i)` | Multiplies all damage character `i` causes. |
| `SWBFE_ResetDamage()` | All multipliers back to 1. |
| `SWBFE_SetTeamDamage(m)` / `SWBFE_GetTeamDamage()` | The game's own friendly-fire factor (default 1). |

Multipliers belong to the character slot and stay until changed, also across matches; call
`SWBFE_ResetDamage()` in your map-load code if you set them. Both multipliers apply together
(attacker dealt x victim taken). Damage to vehicles works too while someone drives them.

## Spawning objects

| Function | Description |
|---|---|
| `SWBFE_Spawn(name, x, y, z, yaw?)` | Creates an object of entity class `name` at a position, facing `yaw` degrees. Returns `1`, or `nil` (reason in the log: class not loaded, entity limit, game error). |
| `SWBFE_SpawnNear(name, i?, distance?, height?)` *(08_world.lua)* | Spawns in front of character `i` (default the player, 4 m ahead). |
| `SWBFE_ClassExists(name)` | `1` if the class is loaded on this map. |
| `SWBFE_TrySpawn(name, i?, distance?, height?)` *(09_spawn.lua)* | Checks the class is loaded, then spawns it in front of character `i`; otherwise shows "not loaded" on screen. |
| `SWBFE_TrySpawnAt(name, x, y, z, yaw?)` *(09_spawn.lua)* | The same at a fixed position. |
| `SWBFE_TrySpawnFirst({names}, i?, distance?)` *(09_spawn.lua)* | Spawns the first loaded class of a list and returns its name. |
| `SWBFE_LoadedClasses({names})` *(09_spawn.lua)* | Returns the names from the list that are loaded right now. |
| `SWBFE_PreloadClass(name, file?)` *(09_spawn.lua)* | Call from an autorun script: loads the class together with the map (`ReadDataFile` right after the mission's setup). `file` is found automatically for side classes (`all_`, `imp_`, `cis_`, `rep_`, ...); map classes need it, e.g. `"TAT\\tat2.lvl"`. |
| `SWBFE_LoadClassNow(name, file?)` *(09_spawn.lua)* | **Experimental.** Loads a class during a match with the game's in-game loader (`SWBFE_LoadClasses`). May stutter, run out of memory or crash. |
| `SWBFE_SpawnClass(name, i?, distance?, file?)` *(09_spawn.lua)* | Loads the class during the match if needed, then spawns it in front of character `i`. |
| `SWBFE_LoadClasses(file, name1, ...)` | DLL function behind `SWBFE_LoadClassNow`: calls the game's loader (0x56B430) with the in-game heap and only the named sub-sections. |

This uses the same calls as the game's own "supplies" bonus. Every class name is listed in
[EntityList.md](EntityList.md). Only classes the current map has loaded can be spawned: Common
classes always, side classes only the ones the mission loads with `ReadDataFile`, map classes only on
their map. To make more classes available, preload them from your own autorun script (untested):

```lua
-- e.g. SWBFE\scripts\30_myspawns.lua
SWBFE_PreloadClass("imp_walk_atat")              -- SIDE\imp.lvl found from the name
SWBFE_PreloadClass("all_hover_combatspeeder")
```

then in a match: `SWBFE_TrySpawn("imp_walk_atat", 0, 15)`. Or, experimental, without preloading:
`SWBFE_SpawnClass("imp_walk_atat", 0, 15)`.

What to expect: power-ups, turrets, props and mines are plain objects and should simply appear.
Vehicles should appear empty and can be entered. A soldier class creates a body with no one
controlling it (bots are created through the team system, not this way). Objects spawned this way
are not synchronised in multiplayer.

Examples: `SWBFE_SpawnNear("com_item_powerup_health100")`, `SWBFE_SpawnNear("com_weap_gunturret", 0, 8)`.

## Gravity

| Function | Description |
|---|---|
| `SWBFE_GetGravity()` / `SWBFE_SetGravity(g)` | Gravity strength (default 9.8, clamped to -100..100). |

It changes the game's gravity constant, so it affects every soldier, projectile and physics
object that uses it, for the rest of the session (set 9.8 to go back). Some objects may use their
own gravity values from their ODF and ignore it.

## Lighting and fog *(08_world.lua)*

| Function | Description |
|---|---|
| `SWBFE_SetSunColor(r, g, b)` | Sun colour, 0..255. With no arguments returns the current value. |
| `SWBFE_SetShadowColor(r, g, b)` | Shadow colour. |
| `SWBFE_SetAmbientColor(r, g, b)` | Ambient light. |
| `SWBFE_SetTopAmbientColor(r, g, b)` / `SWBFE_SetBottomAmbientColor(r, g, b)` | Sky / ground ambient. |
| `SWBFE_SetSunDirection(a, b)` | The two angles the game prints for `Lighting.SunDirection`. |
| `SWBFE_SetFog(near, far, r?, g?, b?)` | Fog distances and colour. Syntax not yet checked. |
| `SWBFE_NightMode()` | Example preset: dark blue light. |

These call the engine console commands `Lighting.SunColor` etc. through `SWBFE_Exec`; the exe reads
`r g b` for colours. They need a running match.

## Example

```lua
SWBFE_OnMapLoad(function()
    SWBFE_ResetDamage()
    SWBFE_SetBonus(1, "regeneration")
    SWBFE_SetBonus(2, "sensorjam")
end)

-- in game console:
-- SWBFE_SetScaleAll(2)         giant soldiers
-- SWBFE_SetDamageTaken(0, 0.5)   player takes half damage
-- SWBFE_SetGravity(3)            moon jumps
-- SWBFE_NightMode()
```
