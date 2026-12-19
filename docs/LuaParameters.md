# Mission setup functions: exact parameters, and what else can be changed

This page has two parts. The first gives the exact parameters of eight setup functions, worked out
from the game code (Battlefront.exe) and from every stock mission script in `mission.lvl`. The
second covers which character and world properties could be changed at runtime.

## 1. Parameters

### ActivateBonus(team, bonus)

`bonus` is a string. The game lowercases it, hashes it (FNV-1a) and compares the hash with 8 known
bonus types. Each type sets one bit in a per-team bonus mask (RVA 0x58A2FC + team*4), and gameplay
code checks that mask. An unknown name does nothing.

The same bits are the Galactic Conquest bonuses. Their real names come from the GC bonus table
(VA 0x87A4B0) used by `ScriptCB_MetagameSetBonus(team, name)`.

| Bit | ActivateBonus name | GC name (MetagameSetBonus) | What the code does |
|---|---|---|---|
| 0x01 | `"medical_supplies"` | `"Regeneration"` (medical) | Each tick every soldier of the team regains 1% of max health times a rate. |
| 0x02 | *unknown* (hash 0xA32B2CE9) | none | Every 10 s drops a random `com_item_powerup_ammo`, `com_item_powerup_health25` or `com_item_powerup_health100` at each of the team's command posts. An unused "supplies" bonus. |
| 0x04 | *unknown* (hash 0x7B0F9B57) | `"SensorJam"` | Checked by the radar / minimap code (0x58EC90): jams the enemy's radar. |
| 0x08 | `"hero"` | `"Hero"` | Makes the team's hero (SetHeroClass) available. Stock missions call `ActivateBonus(team, "HERO")`. |
| 0x10 | `"reserves"` | `"Reinforcements"` | Extra reinforcements. |
| 0x20 | `"sabotage"` | `"Sabotage"` | Checked in 0x63CB20 (enemy vehicles/turrets). |
| 0x40 | `"sneak_attack"` | `"SneakAttack"` | Once, at the start: the enemy team loses 20% of its starting reinforcements, then the bit clears itself. |
| 0x80 | `"training"` | `"AdvancedTraining"` | Advanced Training. |

So **medical (Regeneration) and Sensor Jam are both used** by the game code. The engine hashes
names with FNV-1a over `byte | 0x20`, which turns `_` into a different character than a normal
lowercase hash does; with the right hash, `"medical_supplies"` and `"sneak_attack"` were found. The
names for bits 2 and 4 (sensor jam) are still unknown (nothing matched a dictionary search of
two- and three-word combinations). Two ways to set any bit anyway:

- `ScriptCB_MetagameSetBonus(team, "Regeneration")` (stock function, exactly 2 arguments). It
  clears the team's other bonuses first, so set the hero last with ActivateBonus.
- `SWBFE_SetBonus(team, "regeneration")` (SWBFE, see LuaProps.md). It keeps the other bonuses.

### AddDeathRegion(region)

`region` is the name of a region in the loaded map's world file (.rgn). Anything that enters it
dies. Names used by the stock maps: `DeathRegion`, `DeathRegion2`, `deathregion`, `Death`, `Water`,
`Waterfall`, `FalltoDeath`, `Sarlac01`. Other maps may name their regions differently.

### AddMissionObjective(team, color, text)

| Arg | Type | Values |
|---|---|---|
| `team` | number | 1 or 2 |
| `color` | string | `"orange"` or `"red"`. Stock scripts use orange for the first, main objective and red for the rest. The engine checks the name against a small color table that contains `"red"`. |
| `text` | string | A localization key, e.g. `"level.tat1.objectives.1"`, `"level.geo1.objectives.2r"`. Plain text will not show. |

### AddUnitClass(team, class, count)

| Arg | Type | Values |
|---|---|---|
| `team` | number | 1, 2, or 3+ for natives (e.g. Wookiees, Jawas, Tuskens use 3) |
| `class` | string | A soldier ODF name that a `ReadDataFile` call has loaded |
| `count` | number, optional | How many of the team's bots use this class (0 if omitted) |

Classes used by the stock missions:
- **Alliance:** all_inf_soldier / soldierdesert / soldierjungle / soldierurban / soldiersnow, all_inf_vanguard (+jungle, +snow), all_inf_pilot, all_inf_marksman (+jungle, +snow), all_inf_smuggler (+snow)
- **Empire:** imp_inf_storm_trooper (+snow), imp_inf_shock_trooper (+snow), imp_inf_scout_trooper (+snow), imp_inf_dark_trooper (+snow), imp_inf_pilotatst / pilotatat / pilottie
- **Republic:** rep_inf_clone_trooper, rep_inf_arc_trooper, rep_inf_clone_pilot, rep_inf_clone_sharpshooter, rep_inf_jet_trooper
- **CIS:** cis_inf_battledroid, cis_inf_assault, cis_inf_pilotdroid, cis_inf_assassindroid, cis_inf_droideka
- **Natives:** wok_inf_warrior / rocketeer / mechanic, ewk_inf_trooper / repair, tat_inf_jawa, tat_inf_tuskenraider / tuskenhunter

### SetEnemyTeamDifficulty(level) / SetPlayerTeamDifficulty(level)

`level` is a whole number, clamped to **1..20**. The engine turns it into AI parameters
(accuracy, reaction and so on) by interpolating between values in its tables. Which direction is
harder has not been confirmed. The `...Easy`, `...Medium` and `...Hard` variants take an
**offset** that applies on that difficulty setting. Stock scripts use offsets from -11 to +6.

### SetHeroClass(team, class)

`class` is a hero ODF name: `imp_inf_darthvader`, `all_inf_lukeskywalker`,
`all_inf_lukeskywalkersnow`, `cis_inf_countdooku`, `rep_inf_macewindu`. The class must be loaded
(ReadDataFile). Stock missions follow it with `ActivateBonus(team, "HERO")`.

### SetState(state)

`state` is `"shell"` or `"mission"` (case-insensitive). Any other value clears it. It tells the
engine whether the current Lua state is the front-end or a match, and some callbacks check it:
ScriptCB_PlayerSuicide, for example, only works in `"mission"`. The engine sets this itself, and no
stock script that ships in the .lvl files calls it, so leave it alone.

### SetTeamIcon(team, icon)

`icon` is a texture name: `all_icon`, `imp_icon`, `cis_icon`, `rep_icon`, `GAR_icon` in stock
scripts. The texture must come from a loaded .lvl; the side .lvl files contain these.

## 2. Characters: what can be changed

| Property | Possible? | How |
|---|---|---|
| Position, rotation, velocity, health | Yes, already in SWBFE | `SWBFE_SetPos`, `SWBFE_SetRotation`, `SWBFE_SetVelocity`, `SWBFE_SetHealth` (LuaUnits.md). |
| **Model scale** | Yes, per class | The scale (+0x1BD4) is in the soldier *class* (EntitySoldierClass, shared by all soldiers of that class). Every frame the soldier update applies it to the class model's `bone_root` bone, which is how "Jub Jub" shrinks everyone. Visual only. `SWBFE_SetScale` / `SWBFE_SetScaleAll` (LuaProps.md). |
| **Damage dealt / received** | Yes, with a hook | All damage goes through the health object (entity+8). Hooking its damage function would allow per-character multipliers, e.g. `SWBFE_SetDamageTaken(i, 0.5)` and `SWBFE_SetDamageDealt(i, 2)`. The attacker is known at that point, because the game records it for kill messages. |
| **Run speed, jump height** | Possible, needs more research | These come from the soldier class (the ODF values MaxSpeed, JumpHeight and so on). The engine reads ODF keys as hashes, so their offsets in the class object still have to be found. A rough version works today: scale velocity every frame, or add upward velocity when a jump starts. |
| Weapons, ammo, energy | Possible, needs research | Same as above: class and weapon objects. |

## 3. World and environment: what can be changed

| Property | Possible? | How |
|---|---|---|
| **Fog** | Yes, engine commands | `setfognear <n>`, `setfogfar <n>`, `setfogcolor <r> <g> <b>` exist in the engine console (`SWBFE_Exec("setfogfar 200")`). Untested. |
| **Sun and ambient light** | Very likely | The game has setters for sun colour, sun direction and ambient colour (RVAs 0x7CF80, 0x7D3C0, 0x7D3E0, used by ScriptCB_SetSunlight). SWBFE could expose them as `SWBFE_SetSunColor`, `SWBFE_SetSunDirection` and `SWBFE_SetAmbientColor`. Lighting.* values from the map's .lgt file are only read at load time. |
| **Gravity** | Very likely | Gravity is a constant -9.8 (RVA 0x414520, plus a +9.8 copy at RVA 0x414514). Eight physics routines read it, including soldier and ordnance movement. Writing that constant would change gravity for everything that uses it. |
| Field of view, view range | Yes, engine commands | `fov`, `setviewrange`, `nearplane`, `aspectratio`. |
| **Weather (rain)** | Research needed | Rain, wind and fog-cloud effects exist as classes (pcRainShader, WindEffect, FogCloudEffect). They are set up from the map's world files, and no runtime switch has been found yet. |
| Time of day, sky | Not found | The sky is fixed per map (SkyDome / SkySun objects); there is no day/night system. |

Scale, damage multipliers, friendly fire, gravity, sun/ambient light and fog are now Lua functions:
see LuaProps.md. The lighting functions use the engine's own `Lighting.*` console commands, which take
`r g b` (0..255) for colours and two angles for `Lighting.SunDirection`.
