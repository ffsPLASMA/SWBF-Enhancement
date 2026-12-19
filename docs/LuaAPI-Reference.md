# Star Wars Battlefront (2004) Lua API reference

Every Lua function available in the Steam `Battlefront.exe` (Lua 4.0.1, numbers are 32-bit floats), with parameters, return values and a short description.

## How to read this

* **Standard Lua functions** are documented from the Lua 4.0 manual.
* **Game functions** were analysed from the machine code of each function: which argument positions it reads and as which type, and what it pushes back. Parameter *names* are not stored in the exe, so they are shown as `arg1`, `arg2`... unless the meaning is known.
* Types: `number (0 if omitted)` and `string (may be omitted)` mean the engine reads the argument leniently and uses 0 / nothing when it is missing or the wrong type. `(optional)` means the function checks whether the argument is there. `boolean (1 or nil)` means the game returns 1 for true and nil for false.
* `interface object` is the table that represents an interface element (created by the game's shell scripts); the arguments after it are read from the following positions.
* **Summaries** marked *(from name)* are inferred from the function's name only. Others are known from the code or from SWBF modding experience. Treat everything here as a best effort: test before relying on it.
* Some functions use helpers this analysis can't follow, so their parameters may be incomplete. `?` means the return value could not be determined.

## Added by SWBFE

| Function | Description |
|---|---|
| `SWBFE_Log(...: any)` | Writes its arguments to the SWBFE log. |
| `SWBFE_GetVersion() -> string` | Version of SWBFE. |
| `SWBFE_GetTime() -> number` | Seconds since the game started. |
| `SWBFE_IsKeyDown(vk: number) -> 1|nil` | Whether a virtual key is held. |
| `SWBFE_Exec(commandLine: string, quiet: any?) -> string|1|nil` | Runs an engine console command line. Returns the command's console output (e.g. `"invincible = 1"`), `1` if it printed nothing, `nil` if the engine console is unavailable. A second argument suppresses logging of the output. |
| `SWBFE_ShowText(text: string, seconds: number?)` | Shows a centered message on screen (default 3 s). |
| `SWBFE_ToggleFreeCam() -> 1|nil` | Toggles the free camera (view and controls together). See FreeCam.md. |
| `SWBFE_OnUpdate()` *(you define it)* | If defined, SWBFE calls this global about 10 times a second during play. Chain the previous value if you replace it. |
| `SWBFE_Broadcast(code: string)` | Runs a chunk of Lua code in every open Lua state (the game keeps several). |
| `SWBFE_IsNewestState() -> 1|nil` | Whether the calling state is the newest open one (during a match, the one that keeps running). |
| `SWBFE_SetShared(key: string, value: string?)` / `SWBFE_GetShared(key) -> string|nil` | A string store shared by all Lua states. A nil value deletes the key. |
| `SWBFE_OnMapLoad(fn: function)` *(05_mapload.lua)* | Calls `fn()` in the mission script's state, right after the map's own `ScriptInit`. |
| Characters, position, velocity, rotation, health | `SWBFE_CharList`, `SWBFE_GetPos`, `SWBFE_SetPos`, `SWBFE_Kill` and more. See LuaUnits.md. |
| Events (spawn, death, damage) | `SWBFE_On(event, fn)`, `SWBFE_Off(id)`, `SWBFE_ClearEvents`. See LuaEvents.md. |
| Bonuses, scale, damage, friendly fire, gravity, light, fog, spawning | `SWBFE_Spawn`, `SWBFE_SetBonus`, `SWBFE_SetScale`, `SWBFE_SetDamageTaken`, `SWBFE_SetDamageDealt`, `SWBFE_SetTeamDamage`, `SWBFE_SetGravity`, `SWBFE_SetSunColor`, `SWBFE_SetFog` and more. See LuaProps.md. |

## Game: mission setup (55)

| Function | Parameters | Returns | Description |
|---|---|---|---|
| `ActivateBonus` | `team`: number<br>`bonus`: string, case-insensitive. Confirmed names: `"medical_supplies"`, `"hero"`, `"reserves"`, `"sabotage"`, `"sneak_attack"`, `"training"` | nothing | Switches on a Galactic Conquest planet bonus for a team. Stock missions only use `ActivateBonus(team, "HERO")`, which makes the team's hero (SetHeroClass) available. The game knows 8 bonus bits; the names for Sensor Jam and one unused "supplies" bonus are unknown. Use `ScriptCB_MetagameSetBonus` or `SWBFE_SetBonus` for those. Unknown names are ignored. See LuaParameters.md. |
| `AddBleedThreshold` | `team`: number (0 if omitted)<br>`threshold`: number (0 if omitted)<br>`rate`: number (0 if omitted) | nothing | Adds a reinforcement bleed rule (team, threshold, rate). |
| `AddCameraShot` | `qw`: number (0 if omitted)<br>`qx`: number (0 if omitted)<br>`qy`: number (0 if omitted)<br>`qz`: number (0 if omitted)<br>`x`: number (0 if omitted)<br>`y`: number (0 if omitted)<br>`z`: number (0 if omitted) | nothing | Adds a camera position for the spawn/overview screen: rotation quaternion (w, x, y, z) followed by position (x, y, z). |
| `AddDeathRegion` | `region`: string | nothing | Makes a region of the map's world file (.rgn) kill anyone who enters it. The name must exist in the loaded map. Stock names: `"DeathRegion"`, `"DeathRegion2"`, `"deathregion"`, `"Death"`, `"Water"`, `"Waterfall"`, `"FalltoDeath"`, `"Sarlac01"`. |
| `AddMissionObjective` | `team`: number<br>`color`: string, `"orange"` or `"red"` in stock scripts<br>`text`: string, a localization key such as `"level.tat1.objectives.1"` | nothing | Adds a line to the team's objective list. Stock missions use `"orange"` for the first (main) objective and `"red"` for the others. The text is looked up in the localization tables, so it must be a key, not plain text. |
| `AddUnitClass` | `team`: number<br>`class`: string, a soldier ODF name loaded with ReadDataFile, e.g. `"rep_inf_clone_trooper"`<br>`count`: number, optional (0 if omitted) | nothing | Adds a unit class to the team's spawn list. `count` is how many of the team's bots use this class. Stock classes are listed in LuaParameters.md. |
| `AddWalkerType` | `legPairs`: number (0 if omitted)<br>`count`: number (0 if omitted) | nothing | Reserves memory for walkers (leg-pair count, number of walkers). |
| `ClearWalkers` | none | nothing | Removes all walker type registrations. |
| `ReadDataFile` | `file`: string<br>`...`: more: string | nothing | Loads a .lvl file (path relative to GameData\Data\_lvl_pc, e.g. "tat\\tat2.lvl"). Extra string arguments select sub-sections inside the file (e.g. unit classes). |
| `ReadDataFileInGame` | `file`: string | nothing | Like ReadDataFile, but for loading data while a mission is already running. |
| `ScriptCB_PlayerSuicide` | `arg1`: number (whole) | nothing | Kills the given player. |
| `SetAIFormationRadius` | `arg1`: number (0 if omitted)<br>`arg2`: number (0 if omitted) | nothing | Formation radius for AI squads. |
| `SetAIVehicleNotifyRadius` | `arg1`: number (0 if omitted) | nothing | Radius in which AI is notified about vehicles. |
| `SetAllowBlindJetJumps` | `arg1`: number (0 if omitted) | nothing | Lets AI jet-jump without a visible landing spot. |
| `SetAttackerSnipeRange` | `arg1`: number (whole) | nothing | Snipe range for the attacking team's AI. |
| `SetBirdFlockMinHeight` | `arg1`: number (0 if omitted) | nothing | Minimum flight height of bird flocks. |
| `SetBirdType` | `index`: number (0 if omitted)<br>`size`: number (0 if omitted)<br>`texture`: string (may be omitted) | nothing | Defines an ambient bird type (index, size, texture). |
| `SetCameraPosition` | `x`: number (0 if omitted)<br>`y`: number (0 if omitted)<br>`z`: number (0 if omitted) | nothing | Sets the camera position (x, y, z). |
| `SetCameraRotation` | `w`: number (0 if omitted)<br>`x`: number (0 if omitted)<br>`y`: number (0 if omitted)<br>`z`: number (0 if omitted) | nothing | Sets the camera rotation as a quaternion (w, x, y, z). |
| `SetCarrierClass` | `team`: number (0 if omitted)<br>`class`: string (may be omitted) | nothing | Sets the carrier (transport) class used by a team. |
| `SetDefenderSnipeRange` | `arg1`: number (whole) | nothing | Snipe range for the defending team's AI. |
| `SetDenseEnvironment` | `flag`: string | nothing | "true"/"false": tells the AI the map is dense (forest etc.). |
| `SetEnemyTeamDifficulty` | `level`: number (whole), clamped to 1..20 | nothing | AI skill level of the enemy team (accuracy, reaction and so on, interpolated from tables in the game). Which direction is harder is not confirmed yet. The ...Easy/...Medium/...Hard variants below take an offset (stock scripts use -11 to +6) that is applied for that difficulty setting. |
| `SetEnemyTeamDifficultyEasy` | `arg1`: number (whole) | nothing | Sets enemy team difficulty easy. *(from name)* |
| `SetEnemyTeamDifficultyHard` | `arg1`: number (whole) | nothing | Sets enemy team difficulty hard. *(from name)* |
| `SetEnemyTeamDifficultyMedium` | `arg1`: number (whole) | nothing | Sets enemy team difficulty medium. *(from name)* |
| `SetFishType` | `index`: number (0 if omitted)<br>`size`: number (0 if omitted)<br>`texture`: string (may be omitted) | nothing | Defines an ambient fish type (index, size, texture). |
| `SetHeroClass` | `team`: number<br>`class`: string, a hero ODF name, e.g. `"imp_inf_darthvader"`, `"all_inf_lukeskywalker"`, `"all_inf_lukeskywalkersnow"`, `"cis_inf_countdooku"`, `"rep_inf_macewindu"` | nothing | Sets the team's hero class. The hero only appears once the bonus is active: stock scripts call `ActivateBonus(team, "HERO")` right after. The class must be loaded with ReadDataFile. |
| `SetHistorical` | none | nothing | Marks the mission as a historical battle. |
| `SetLevelModelMem` | `arg1`: number (0 if omitted) | nothing | Model memory budget for the level. |
| `SetMaxFlyHeight` | `arg1`: number (0 if omitted) | nothing | Highest altitude AI aircraft fly at. |
| `SetMaxPlayerFlyHeight` | `arg1`: number (0 if omitted) | nothing | Highest altitude the player can fly at. |
| `SetMemoryPoolSize` | `pool`: string (may be omitted)<br>`size`: number (0 if omitted)<br>`arg3`: number (0 if omitted) | nothing | Resizes an engine memory pool by name (e.g. "EntityHover"). |
| `SetMinFlyHeight` | `arg1`: number (0 if omitted) | nothing | Lowest altitude AI aircraft fly at. |
| `SetMinPlayerFlyHeight` | `arg1`: number (0 if omitted) | nothing | Lowest altitude the player can fly at. |
| `SetModelMemory` | `arg1`: number (whole) | nothing | Sets the memory budget for models. |
| `SetNumBirdTypes` | `arg1`: number (0 if omitted) | nothing | Number of ambient bird types. |
| `SetNumFishTypes` | `arg1`: number (0 if omitted) | nothing | Number of ambient fish types. |
| `SetPlayerTeamDifficulty` | `arg1`: number (whole) | nothing | AI difficulty of the player's team. |
| `SetPlayerTeamDifficultyEasy` | `arg1`: number (whole) | nothing | Sets player team difficulty easy. *(from name)* |
| `SetPlayerTeamDifficultyHard` | `arg1`: number (whole) | nothing | Sets player team difficulty hard. *(from name)* |
| `SetPlayerTeamDifficultyMedium` | `arg1`: number (whole) | nothing | Sets player team difficulty medium. *(from name)* |
| `SetReinforcementCount` | `team`: number (0 if omitted)<br>`count`: number (0 if omitted) | nothing | Reinforcement tickets of a team (-1 = unlimited). |
| `SetSpawnDelay` | `arg1`: number (0 if omitted)<br>`arg2`: number (0 if omitted) | nothing | Sets the respawn delay values. |
| `SetState` | `state`: string, `"shell"` or `"mission"` (case-insensitive) | nothing | Tells the engine whether the current Lua state is the front-end (`"shell"`) or a match (`"mission"`). Some callbacks check it, e.g. ScriptCB_PlayerSuicide only works in `"mission"`. Any other value clears the state. Not used by the stock scripts that ship in .lvl files; do not call it in normal scripts. |
| `SetStationaryWaitTime` | `arg1`: number (0 if omitted) | nothing | How long AI stays at a stationary position. |
| `SetStayInTurrets` | `arg1`: number (0 if omitted) | nothing | Whether AI stays in turrets. |
| `SetTeamAggressiveness` | `team`: number (0 if omitted)<br>`value`: number (0 if omitted) | nothing | Sets how aggressively a team's AI behaves (0..1). |
| `SetTeamAsEnemy` | `team`: number (0 if omitted)<br>`otherTeam`: number (0 if omitted) | nothing | Makes team a hostile towards team b. |
| `SetTeamAsFriend` | `team`: number (0 if omitted)<br>`otherTeam`: number (0 if omitted) | nothing | Makes team a friendly towards team b. |
| `SetTeamAsNeutral` | `team`: number (0 if omitted)<br>`otherTeam`: number (0 if omitted) | nothing | Makes team a neutral towards team b. |
| `SetTeamIcon` | `team`: number<br>`icon`: string, a texture name, stock: `"all_icon"`, `"imp_icon"`, `"cis_icon"`, `"rep_icon"`, `"GAR_icon"` | nothing | Sets the team's icon texture. The texture must be in a loaded .lvl (the side .lvl files contain them). |
| `SetTeamName` | `team`: number (0 if omitted)<br>`name`: string (may be omitted) | nothing | Names a team (e.g. SetTeamName(1, "rep")); the name selects the team's faction/localisation. |
| `SetUnitCount` | `team`: number (0 if omitted)<br>`count`: number (0 if omitted) | nothing | Number of units of a team on the battlefield at once. |
| `SetUrbanEnvironment` | `flag`: string | nothing | "true"/"false": tells the AI the map is urban. |

## Game: core, shell and profile (200)

| Function | Parameters | Returns | Description |
|---|---|---|---|
| `GetMaxMultisamplingModeForScreenSize` | `arg1`: number (whole)<br>`arg2`: number (whole) | 2 values: nil, nil | Returns max multisampling mode for screen size. *(from name)* |
| `GetMaxScreenSizeForMultisamplingMode` | `arg1`: number (whole)<br>`arg2`: number (whole) | nothing | Returns max screen size for multisampling mode. *(from name)* |
| `GetMultisamplingModeDescription` | `arg1`: number (whole)<br>`arg2`: number (whole) | nothing | Returns multisampling mode description. *(from name)* |
| `GetNumMultisamplingQualityModes` | none | number | Returns num multisampling quality modes. *(from name)* |
| `IsMultisamplingModeForcedFromDriver` | none | boolean (1 or nil) | Returns whether "multisampling mode forced from driver" is true. *(from name)* |
| `IsMultisamplingModeSupported` | `arg1`: number (whole)<br>`arg2`: number (whole) | nothing | Returns whether "multisampling mode supported" is true. *(from name)* |
| `IsVideoModeSupported` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: number (whole)<br>`arg4`: number (whole) | nothing | Returns whether "video mode supported" is true. *(from name)* |
| `ScriptCB_AddProfile` | `arg1`: string | number / nil | Adds profile. *(from name)* |
| `ScriptCB_AreHeroesOn` | none | boolean (1 or nil) | Returns whether "heroes on" is true. *(from name)* |
| `ScriptCB_AreHistoricalRulesOn` | none | boolean (1 or nil) | Returns whether "historical rules on" is true. *(from name)* |
| `ScriptCB_AreMetagameRulesOn` | none | boolean (1 or nil) | Returns whether "metagame rules on" is true. *(from name)* |
| `ScriptCB_CheckIfOkToExitMemoryMode` | none | boolean (1 or nil) | Checks if ok to exit memory mode. *(from name)* |
| `ScriptCB_CheckMemoryCardMark` | none | boolean (1 or nil) | Checks memory card mark. *(from name)* |
| `ScriptCB_CheckMouseMark` | none | boolean (1 or nil) | Checks mouse mark. *(from name)* |
| `ScriptCB_CheckPlayerListDone` | none | boolean (1 or nil) | Checks player list done. *(from name)* |
| `ScriptCB_ClientGotStats` | none | boolean (1 or nil) | Handles client got stats. *(from name)* |
| `ScriptCB_DeleteSavedMetagameState` | none | nothing | Deletes saved metagame state. *(from name)* |
| `ScriptCB_DoesMetagameExistOnCard` | `arg1`: string | nil / boolean (1 or nil) | Returns whether it does "metagame exist on card". *(from name)* |
| `ScriptCB_DoesMetagameExistOnCardSplitScreen` | `arg1`: string | nil / boolean (1 or nil) | Returns whether it does "metagame exist on card split screen". *(from name)* |
| `ScriptCB_DoesProfileExistOnCard` | `arg1`: number (whole) | boolean (1 or nil) | Returns whether it does "profile exist on card". *(from name)* |
| `ScriptCB_DoFile` | `scriptName`: string | nothing | Runs a script that is loaded in the game's data (by script name, not a disk path). |
| `ScriptCB_DoInitialMemcardCheck` | none | boolean (1 or nil) | Runs initial memcard check. *(from name)* |
| `ScriptCB_DoneCheckDNAS` | none | ? | Handles done check DNAS. *(from name)* |
| `ScriptCB_DoneCheckPatch` | none | ? | Handles done check patch. *(from name)* |
| `ScriptCB_EnterMission` | none | nothing | Starts the mission that was set up in the shell. |
| `ScriptCB_FillMultisampleTable` | none | nil / table / number | Fills multisample table. *(from name)* |
| `ScriptCB_FillResolutionTable` | none | nil / table / number | Fills resolution table. *(from name)* |
| `ScriptCB_FormatTimeString` | `arg1`: number | nothing | Formats time string. *(from name)* |
| `ScriptCB_Freecamera` | none | nothing | Toggles the free camera. |
| `ScriptCB_GetAutodetectPCVideoOptions` | none | 18 values: number, number, number, number, number, number, number, number, number, number, number, number, number, boolean, boolean, boolean, boolean, boolean | Returns autodetect PC video options. *(from name)* |
| `ScriptCB_GetAutoGetPlayerCount` | none | number | Returns auto get player count. *(from name)* |
| `ScriptCB_GetAutoNetGameName` | none | string | Returns auto net game name. *(from name)* |
| `ScriptCB_GetAutoNetIsDedicated` | none | boolean (1 or nil) | Returns auto net is dedicated. *(from name)* |
| `ScriptCB_GetAutoNetScript` | none | string | Returns auto net script. *(from name)* |
| `ScriptCB_GetAwardStats` | `arg1`: number | nil / table | Returns award stats. *(from name)* |
| `ScriptCB_GetBuildStr` | none | string | Returns build str. *(from name)* |
| `ScriptCB_GetControlMode` | none | number | Returns control mode. *(from name)* |
| `ScriptCB_GetControlScale` | none | number | Returns control scale. *(from name)* |
| `ScriptCB_GetCurrentProfileName` | none | string | Returns current profile name. *(from name)* |
| `ScriptCB_GetCurrentProfileNetName` | none | string / nil | Returns current profile net name. *(from name)* |
| `ScriptCB_GetDateStr` | none | string | Returns date str. *(from name)* |
| `ScriptCB_GetDifficulty` | none | number | Returns difficulty. *(from name)* |
| `ScriptCB_GetFriendlyFire` | none | number | Returns friendly fire. *(from name)* |
| `ScriptCB_GetFunctionIdForAnalogId` | `arg1`: number (whole)<br>`arg2`: number (whole) | number | Returns function id for analog id. *(from name)* |
| `ScriptCB_GetFunctionIdForButtonId` | `arg1`: number (whole) | number | Returns function id for button id. *(from name)* |
| `ScriptCB_GetIdealResolution` | none | 2 values: number, number | Returns ideal resolution. *(from name)* |
| `ScriptCB_GetJoySensitivity` | none | 3 values: number, number, number | Returns joy sensitivity. *(from name)* |
| `ScriptCB_GetLanguage` | none | 2 values: string, number | Returns language. *(from name)* |
| `ScriptCB_GetLastBattleVictory` | none | number | Returns last battle victory. *(from name)* |
| `ScriptCB_getlocalizestr` | `arg1`: string | nothing | Handles getlocalizestr. *(from name)* |
| `ScriptCB_GetLoginList` | `arg1`: string | table with fields `showstr`, `memslot` | Returns login list. *(from name)* |
| `ScriptCB_GetMaxMissionQueue` | none | number | Returns max mission queue. *(from name)* |
| `ScriptCB_GetMissionTime` | none | number | Returns mission time. *(from name)* |
| `ScriptCB_GetMouseSensitivity` | none | 3 values: number, number, number | Returns mouse sensitivity. *(from name)* |
| `ScriptCB_GetNumControllers` | none | number | Returns num controllers. *(from name)* |
| `ScriptCB_GetPausingViewport` | none | number | Returns pausing viewport. *(from name)* |
| `ScriptCB_GetPCVideoOptions` | none | number / boolean (1 or nil) | Returns PC video options. *(from name)* |
| `ScriptCB_GetPersonalStats` | `arg1`: number<br>`arg2`: number | nothing | Returns personal stats. *(from name)* |
| `ScriptCB_GetPlatform` | none | string | Returns platform. *(from name)* |
| `ScriptCB_GetProfileJoinIP` | none | string | Returns profile join IP. *(from name)* |
| `ScriptCB_GetProfileName` | `arg1`: number (whole) | string / nil | Returns profile name. *(from name)* |
| `ScriptCB_GetQuitPlayer` | none | number | Returns quit player. *(from name)* |
| `ScriptCB_GetSavedMetagameList` | `arg1`: string<br>`arg2`: any (optional) | table with fields `namestr`, `filename`, `datestr` | Returns saved metagame list. *(from name)* |
| `ScriptCB_GetSavedMetagameListSplitScreen` | `arg1`: string<br>`arg2`: any (optional) | table with fields `namestr`, `filename`, `datestr` | Returns saved metagame list split screen. *(from name)* |
| `ScriptCB_GetShellActive` | none | boolean (1 or nil) | Returns shell active. *(from name)* |
| `ScriptCB_GetSPProgress` | `arg1`: number (whole) | number | Returns SP progress. *(from name)* |
| `ScriptCB_GetTeamName` | `arg1`: number (whole) | string / nil | Returns team name. *(from name)* |
| `ScriptCB_GetTeamstats` | `arg1`: number | nil / table / number | Returns teamstats. *(from name)* |
| `ScriptCB_GetUniqueLoginName` | none | string | Returns unique login name. *(from name)* |
| `ScriptCB_GetVKeyboardCharacter` | `arg1`: number (whole) | string | Returns V keyboard character. *(from name)* |
| `ScriptCB_GetYAxisFlip` | none | number | Returns Y axis flip. *(from name)* |
| `ScriptCB_HasSeenDNASEULA` | none | boolean (1 or nil) | Returns whether it has "seen DNASEULA". *(from name)* |
| `ScriptCB_HideDownloadableContent` | none | boolean (1 or nil) | Hides downloadable content. *(from name)* |
| `ScriptCB_IndexMultipageText` | `arg1`: string<br>`arg2`: string | nothing | Handles index multipage text. *(from name)* |
| `ScriptCB_InMemoryProfileMode` | none | boolean (1 or nil) | Handles in memory profile mode. *(from name)* |
| `ScriptCB_IsAutoAimOn` | none | boolean (1 or nil) | Returns whether "auto aim on" is true. *(from name)* |
| `ScriptCB_IsCurProfileDirty` | none | boolean (1 or nil) | Returns whether "cur profile dirty" is true. *(from name)* |
| `ScriptCB_IsCurrentMetagame` | none | boolean (1 or nil) | Returns whether "current metagame" is true. *(from name)* |
| `ScriptCB_IsFirstPersonView` | none | boolean (1 or nil) | Returns whether "first person view" is true. *(from name)* |
| `ScriptCB_IsHorizontalSplitScreen` | none | boolean (1 or nil) | Returns whether "horizontal split screen" is true. *(from name)* |
| `ScriptCB_IsJoystickEnabled` | none | boolean (1 or nil) | Returns whether "joystick enabled" is true. *(from name)* |
| `ScriptCB_IsLastInputFromJoystick` | none | boolean (1 or nil) | Returns whether "last input from joystick" is true. *(from name)* |
| `ScriptCB_IsLegalGamespyString` | `arg1`: string | boolean (1 or nil) | Returns whether "legal gamespy string" is true. *(from name)* |
| `ScriptCB_IsMetaAllMapsOn` | none | boolean (1 or nil) | Returns whether "meta all maps on" is true. *(from name)* |
| `ScriptCB_IsMetagameStateSaved` | none | nothing | Returns whether "metagame state saved" is true. *(from name)* |
| `ScriptCB_IsPCVideoFixedFunction` | none | boolean (1 or nil) | Returns whether "PC video fixed function" is true. *(from name)* |
| `ScriptCB_IsPlayerLoggedIn` | none | number / nil | Returns whether "player logged in" is true. *(from name)* |
| `ScriptCB_IsProfileDirty` | `arg1`: number (whole) | boolean (1 or nil) | Returns whether "profile dirty" is true. *(from name)* |
| `ScriptCB_IsRumbleOn` | none | boolean (1 or nil) | Returns whether "rumble on" is true. *(from name)* |
| `ScriptCB_IsSplitscreen` | none | boolean (1 or nil) | Returns whether "splitscreen" is true. *(from name)* |
| `ScriptCB_IsSPStateSaved` | none | 3 values: nil, number, boolean | Returns whether "SP state saved" is true. *(from name)* |
| `ScriptCB_IsToolTipAuto` | none | boolean (1 or nil) | Returns whether "tool tip auto" is true. *(from name)* |
| `ScriptCB_IsToolTipOn` | none | boolean (1 or nil) | Returns whether "tool tip on" is true. *(from name)* |
| `ScriptCB_IsUniqueLoginName` | `arg1`: string | boolean (1 or nil) / nil | Returns whether "unique login name" is true. *(from name)* |
| `ScriptCB_LaunchDemo` | `arg1`: string | nothing | Launches demo. *(from name)* |
| `ScriptCB_LoadMetagameState` | none | nothing | Loads metagame state. *(from name)* |
| `ScriptCB_LoadSavePopupResult` | `arg1`: number (whole) | nothing | Loads save popup result. *(from name)* |
| `ScriptCB_Logout` | none | nothing | Logs out. *(from name)* |
| `ScriptCB_MarkCurrentProfile` | none | nothing | Marks current profile. *(from name)* |
| `ScriptCB_MarkMemoryCard` | none | nothing | Marks memory card. *(from name)* |
| `ScriptCB_MetagameSetBonus` | `team`: number<br>`bonus`: string, exactly one of `"None"`, `"Regeneration"`, `"SensorJam"`, `"Hero"`, `"Reinforcements"`, `"Sabotage"`, `"SneakAttack"`, `"AdvancedTraining"` (exactly 2 arguments) | nothing | Replaces the team's Galactic Conquest bonuses with this one (clears the others first). See LuaParameters.md. |
| `ScriptCB_NextToolTipState` | none | ? | Moves to the next tool tip state. *(from name)* |
| `ScriptCB_PersonalStatsSetTitles` | `arg1`: number<br>`arg2`: number | nothing | Handles personal stats set titles. *(from name)* |
| `ScriptCB_PrevToolTipState` | none | ? | Moves to the previous tool tip state. *(from name)* |
| `ScriptCB_QuitFromStats` | none | nothing | Quits from stats. *(from name)* |
| `ScriptCB_QuitToShell` | none | nothing | Leaves the mission and returns to the main menu. |
| `ScriptCB_QuitToWindows` | none | nothing | Exits the game. |
| `ScriptCB_random` | none | number | Handles random. *(from name)* |
| `ScriptCB_ReadAllControllers` | `arg1`: any (optional) | nothing | Reads all controllers. *(from name)* |
| `ScriptCB_ReadLeftstick` | `arg1`: number (whole) | 2 values: number, number | Reads leftstick. *(from name)* |
| `ScriptCB_Reboot` | none | nothing | Handles reboot. *(from name)* |
| `ScriptCB_ReloadMarkedProfile` | none | nothing | Reloads marked profile. *(from name)* |
| `ScriptCB_ResetControlsToDefault` | none | nothing | Resets controls to default. *(from name)* |
| `ScriptCB_ResetGameOptionsToDefault` | none | nothing | Resets game options to default. *(from name)* |
| `ScriptCB_ResetMouseMark` | none | nothing | Resets mouse mark. *(from name)* |
| `ScriptCB_ResetSkipToPlayerList` | none | nothing | Resets skip to player list. *(from name)* |
| `ScriptCB_ResetSoundToDefault` | none | nothing | Resets sound to default. *(from name)* |
| `ScriptCB_ResetToolTips` | none | ? | Resets tool tips. *(from name)* |
| `ScriptCB_RestartMission` | none | nothing | Restarts the current mission. |
| `ScriptCB_SaveMetagameState` | none | nothing | Saves metagame state. *(from name)* |
| `ScriptCB_SaveSPState` | `arg1`: any (optional)<br>`arg2`: number (whole)<br>`arg3`: any (optional)<br>`arg4`: number (whole) | nothing | Saves SP state. *(from name)* |
| `ScriptCB_SetAIDifficulty` | none | nothing | Sets AI difficulty. *(from name)* |
| `ScriptCB_SetAutoAcquireControllers` | `arg1`: any (optional) | nothing | Sets auto acquire controllers. *(from name)* |
| `ScriptCB_SetAutoAimOn` | `arg1`: number or string (optional) | nothing | Sets auto aim on. *(from name)* |
| `ScriptCB_SetCanSwitchSides` | `arg1`: any (optional) | nothing | Sets can switch sides. *(from name)* |
| `ScriptCB_SetControlMode` | `arg1`: number (whole) | nothing | Sets control mode. *(from name)* |
| `ScriptCB_SetControlScale` | `arg1`: number (whole) | nothing | Sets control scale. *(from name)* |
| `ScriptCB_SetDCMap` | `arg1`: string | nothing | Sets DC map. *(from name)* |
| `ScriptCB_SetDifficulty` | `arg1`: number (whole) | nothing | Sets difficulty. *(from name)* |
| `ScriptCB_SetFirstPersonView` | `arg1`: any (optional) | nothing | Sets first person view. *(from name)* |
| `ScriptCB_SetFriendlyFire` | `arg1`: number (whole) | nothing | Sets friendly fire. *(from name)* |
| `ScriptCB_SetFunctionIdForAnalogId` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: number (whole) | nothing | Sets function id for analog id. *(from name)* |
| `ScriptCB_SetFunctionIdForButtonId` | `arg1`: number (whole)<br>`arg2`: number (whole) | nothing | Sets function id for button id. *(from name)* |
| `ScriptCB_SetHasSeenDNASEULA` | none | nothing | Sets has seen DNASEULA. *(from name)* |
| `ScriptCB_SetHeroesOn` | `arg1`: number or string (optional) | nothing | Sets heroes on. *(from name)* |
| `ScriptCB_SetHistoricalRulesOn` | `arg1`: any (optional) | nothing | Sets historical rules on. *(from name)* |
| `ScriptCB_SetHorizontalSplitScreen` | none | nothing | Sets horizontal split screen. *(from name)* |
| `ScriptCB_SetIgnoreControllerRemoval` | `arg1`: any (optional) | nothing | Sets ignore controller removal. *(from name)* |
| `ScriptCB_SetJoystickEnabled` | `arg1`: number or string (optional) | nothing | Sets joystick enabled. *(from name)* |
| `ScriptCB_SetLastBattleVictoryValid` | `arg1`: any (optional) | nothing | Sets last battle victory valid. *(from name)* |
| `ScriptCB_SetMemoryProfileMode` | `arg1`: any (optional) | nothing | Sets memory profile mode. *(from name)* |
| `ScriptCB_SetMetaAllMapsOn` | `arg1`: number or string (optional) | nothing | Sets meta all maps on. *(from name)* |
| `ScriptCB_SetMetagameRulesOn` | `arg1`: any (optional) | nothing | Sets metagame rules on. *(from name)* |
| `ScriptCB_SetMetagameTeams` | none | nothing | Sets metagame teams. *(from name)* |
| `ScriptCB_SetMissionNames` | `arg1`: string<br>`arg2`: any (optional) | nothing | Sets mission names. *(from name)* |
| `ScriptCB_SetMouseMark` | none | nothing | Sets mouse mark. *(from name)* |
| `ScriptCB_SetMouseSensitivity` | `arg1`: number | nothing | Sets mouse sensitivity. *(from name)* |
| `ScriptCB_SetPCBrightnessContrast` | `arg1`: number<br>`arg2`: number | nothing | Sets PC brightness contrast. *(from name)* |
| `ScriptCB_SetPCVideoOptions` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: number (whole)<br>`arg4`: number (whole)<br>`arg5`: number (whole)<br>`arg6`: number (whole)<br>`arg7`: number (whole)<br>`arg8`: number (whole)<br>`arg9`: number (whole)<br>`arg10`: any (optional)<br>`arg11`: any (optional)<br>`arg12`: any (optional)<br>`arg13`: any (optional)<br>`arg14`: number<br>`arg15`: number<br>`arg16`: number<br>`arg17`: number<br>`arg18`: any (optional) | nothing | Sets PC video options. *(from name)* |
| `ScriptCB_SetPlayerSide` | `arg1`: number (whole)<br>`...`: more: number (whole) | nothing | Sets player side. *(from name)* |
| `ScriptCB_SetProfileJoinIP` | `arg1`: string | nothing | Sets profile join IP. *(from name)* |
| `ScriptCB_SetProfileNotDirty` | `arg1`: number (whole) | nothing | Sets profile not dirty. *(from name)* |
| `ScriptCB_SetQuitPlayer` | `arg1`: number (whole) | nothing | Sets quit player. *(from name)* |
| `ScriptCB_SetResolution` | `width`: number (whole)<br>`height`: number (whole) | nothing | Sets resolution. *(from name)* |
| `ScriptCB_SetRumbleOn` | `arg1`: number or string (optional) | nothing | Sets rumble on. *(from name)* |
| `ScriptCB_SetSplitscreen` | `arg1`: any (optional) | nothing | Sets splitscreen. *(from name)* |
| `ScriptCB_SetSPProgress` | `arg1`: number (whole)<br>`arg2`: number (whole) | nothing | Sets SP progress. *(from name)* |
| `ScriptCB_SetTeamNames` | `arg1`: string<br>`arg2`: string | nothing | Sets team names. *(from name)* |
| `ScriptCB_SetTeamStatsSortMode` | `arg1`: number (whole) | nothing | Sets team stats sort mode. *(from name)* |
| `ScriptCB_SetupAutoNetIsLan` | none | boolean (1 or nil) | Handles setup auto net is lan. *(from name)* |
| `ScriptCB_SetupAutoNetMissions` | none | nothing | Handles setup auto net missions. *(from name)* |
| `ScriptCB_SetYAxisFlip` | `arg1`: number (whole) | nothing | Sets Y axis flip. *(from name)* |
| `ScriptCB_ShouldCheckDNAS` | none | boolean (1 or nil) | Returns whether it should "check DNAS". *(from name)* |
| `ScriptCB_ShouldCheckPatch` | none | boolean (1 or nil) | Returns whether it should "check patch". *(from name)* |
| `ScriptCB_ShouldShowDemoPostscreen` | none | boolean (1 or nil) | Returns whether it should "show demo postscreen". *(from name)* |
| `ScriptCB_ShouldShowLegal` | none | boolean (1 or nil) | Returns whether it should "show legal". *(from name)* |
| `ScriptCB_ShowMultipageText` | `arg1`: string<br>`arg2`: number (whole) | nothing | Shows multipage text. *(from name)* |
| `ScriptCB_SkipToPlayerList` | none | boolean (1 or nil) | Handles skip to player list. *(from name)* |
| `ScriptCB_srand` | `arg1`: number (whole) | nothing | Handles srand. *(from name)* |
| `ScriptCB_StartDeleteMetagame` | `arg1`: string | nil | Starts delete metagame. *(from name)* |
| `ScriptCB_StartDeleteMetagameSplitScreen` | `arg1`: string | nil | Starts delete metagame split screen. *(from name)* |
| `ScriptCB_StartDeleteProfile` | `arg1`: string | nil | Starts delete profile. *(from name)* |
| `ScriptCB_StartInitialMemcardCheck` | none | nothing | Starts initial memcard check. *(from name)* |
| `ScriptCB_StartLoadMetagame` | `arg1`: string | nil | Starts load metagame. *(from name)* |
| `ScriptCB_StartLoadMetagameSplitScreen` | `arg1`: string | nil | Starts load metagame split screen. *(from name)* |
| `ScriptCB_StartLoadProfile` | `arg1`: string<br>`arg2`: string | nil | Starts load profile. *(from name)* |
| `ScriptCB_StartNewMetagame` | none | nil / number | Starts new metagame. *(from name)* |
| `ScriptCB_StartPreOp` | `arg1`: any (optional)<br>`arg2`: string<br>`arg3`: any (optional)<br>`arg4`: any (optional)<br>`arg5`: any (optional)<br>`arg6`: any (optional) | nothing | Starts pre op. *(from name)* |
| `ScriptCB_StartSaveMetagame` | `arg1`: string | nil | Starts save metagame. *(from name)* |
| `ScriptCB_StartSaveMetagameSplitScreen` | `arg1`: string | nil | Starts save metagame split screen. *(from name)* |
| `ScriptCB_StartSaveProfile` | `arg1`: number (whole) | nil | Starts save profile. *(from name)* |
| `ScriptCB_SwapActiveProfileSlots` | none | nothing | Swaps active profile slots. *(from name)* |
| `ScriptCB_TeamStatsGetTeam1` | none | number | Handles team stats get team1. *(from name)* |
| `ScriptCB_TeamStatsGetTeamColor` | `arg1`: number<br>`arg2`: number | 3 values: number, number, number | Handles team stats get team color. *(from name)* |
| `ScriptCB_TeamStatsSetTitles` | `arg1`: number | nothing | Handles team stats set titles. *(from name)* |
| `ScriptCB_TeamStatsValidatePos` | `arg1`: number<br>`arg2`: number | number | Handles team stats validate pos. *(from name)* |
| `ScriptCB_tounicode` | `arg1`: string | string | Handles tounicode. *(from name)* |
| `ScriptCB_TrimLoginName` | `arg1`: string | string / boolean (1 or nil) | Trims login name. *(from name)* |
| `ScriptCB_UnbindController` | `arg1`: number (whole) | nothing | Unbinds controller. *(from name)* |
| `ScriptCB_UnicodeStrCat` | `arg1`: string<br>`arg2`: string | nothing | Handles unicode str cat. *(from name)* |
| `ScriptCB_UnlockableState` | `arg1`: string | boolean (1 or nil) | Handles unlockable state. *(from name)* |
| `ScriptCB_UnlockUnlockable` | `arg1`: string | nothing | Unlocks unlockable. *(from name)* |
| `ScriptCB_Unpause` | `arg1`: number (whole) | nothing | Handles unpause. *(from name)* |
| `ScriptCB_ununicode` | `arg1`: string | string | Handles ununicode. *(from name)* |
| `ScriptCB_UpdateScreen` | none | nothing | Updates screen. *(from name)* |
| `ScriptCB_usprintf` | `arg1`: string<br>`...`: more: string | nothing | Handles usprintf. *(from name)* |
| `ScriptCB_ustrupper` | `arg1`: string | string | Handles ustrupper. *(from name)* |
| `ScriptCB_WasSplitscreen` | none | boolean (1 or nil) | Returns whether "splitscreen" is true. *(from name)* |
| `SetDefeatMovie` | `arg1`: number (whole)<br>`arg2`: string | nothing | Sets defeat movie. *(from name)* |
| `SetVictoryMovie` | `arg1`: number (whole)<br>`arg2`: string | nothing | Sets victory movie. *(from name)* |

## Game: interface / HUD (124)

| Function | Parameters | Returns | Description |
|---|---|---|---|
| `ScriptCB_AddIFContainer` | `arg1`: string | nothing | Adds IF container. *(from name)* |
| `ScriptCB_AddIFFlashyText` | `arg1`: string | nothing | Adds IF flashy text. *(from name)* |
| `ScriptCB_AddIFImage` | `arg1`: string | nothing | Adds IF image. *(from name)* |
| `ScriptCB_AddIFMaskImage` | `arg1`: string | nothing | Adds IF mask image. *(from name)* |
| `ScriptCB_AddIFModel` | `arg1`: string | nothing | Adds IF model. *(from name)* |
| `ScriptCB_AddIFScreen` | `arg1`: string | nothing | Adds IF screen. *(from name)* |
| `ScriptCB_AddIFText` | `arg1`: string | nothing | Adds IF text. *(from name)* |
| `ScriptCB_AreMoviePropertiesPlaying` | `arg1`: string | boolean (1 or nil) | Returns whether "movie properties playing" is true. *(from name)* |
| `ScriptCB_CancelLeaderBoardPlayerData` | none | nothing | Cancels leader board player data. *(from name)* |
| `ScriptCB_CloseErrorBox` | `arg1`: any (optional) | nothing | Closes error box. *(from name)* |
| `ScriptCB_CloseMovie` | none | nothing | Closes movie. *(from name)* |
| `ScriptCB_ClosePopup` | none | nothing | Closes popup. *(from name)* |
| `ScriptCB_DoConsoleCmd` | `command`: string | nothing | Runs an engine console command from the "debugmenu" directory (blocked in online sessions). |
| `ScriptCB_DownloadLeaderBoardData` | `arg1`: string | nothing | Downloads leader board data. *(from name)* |
| `ScriptCB_EnableCursor` | `arg1`: number (whole) | nothing | Enables cursor. *(from name)* |
| `ScriptCB_EndIFObj` | `arg1`: string | nothing | Ends IF obj. *(from name)* |
| `ScriptCB_EndIFScreen` | `arg1`: string | nothing | Ends IF screen. *(from name)* |
| `ScriptCB_GetConsoleCmds` | none | table with fields `ShowStr` | Fills the global table gConsoleCmdList with the names of the debugmenu console commands. |
| `ScriptCB_GetCurrentAspect` | none | number | Returns current aspect. *(from name)* |
| `ScriptCB_GetErrorLevel` | none | number | Returns error level. *(from name)* |
| `ScriptCB_GetFontHeight` | `arg1`: string | number | Returns font height. *(from name)* |
| `ScriptCB_GetKeyBoardCmds` | none | table with fields `actionStr`, `keyStr` | Returns key board cmds. *(from name)* |
| `ScriptCB_GetLeaderBoardPlayerData` | none | table with fields `name`, `level`, `title` | Returns leader board player data. *(from name)* |
| `ScriptCB_GetSafeScreenInfo` | none | 3 values: number, number, number | Returns safe screen info. *(from name)* |
| `ScriptCB_GetScreenInfo` | none | 4 values: number, number, number, number | Returns screen info. *(from name)* |
| `ScriptCB_GetStringWidth` | `arg1`: string<br>`arg2`: string | number | Returns string width. *(from name)* |
| `ScriptCB_GetTargetAspect` | none | number | Returns target aspect. *(from name)* |
| `ScriptCB_IFFlashyText_SetBackground` | `obj`: interface object (table) whose element is changed<br>`arg2`: string<br>`arg3`: string<br>`arg4`: string | nothing | Sets background (IFFlashyText element). *(from name)* |
| `ScriptCB_IFFlashyText_SetBackgroundRightJustify` | `obj`: interface object (table) whose element is changed | nothing | Sets background right justify (IFFlashyText element). *(from name)* |
| `ScriptCB_IFFlashyText_SetBackgroundSize` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number<br>`arg5`: number | nothing | Sets background size (IFFlashyText element). *(from name)* |
| `ScriptCB_IFFlashyText_SetTextColor` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets text color (IFFlashyText element). *(from name)* |
| `ScriptCB_IFFlashyText_Setup` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Handles setup (IFFlashyText element). *(from name)* |
| `ScriptCB_IFFlashyText_StartFlashiness` | `obj`: interface object (table) whose element is changed | nothing | Starts flashiness (IFFlashyText element). *(from name)* |
| `ScriptCB_IFImage_GetRect` | `obj`: interface object (table) whose element is changed | nothing | Returns rect (IFImage element). *(from name)* |
| `ScriptCB_IFImage_GetTexCoords` | `obj`: interface object (table) whose element is changed | nothing | Returns tex coords (IFImage element). *(from name)* |
| `ScriptCB_IFImage_SetRect` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number<br>`arg5`: number | nothing | Sets rect (IFImage element). *(from name)* |
| `ScriptCB_IFImage_SetTexCoords` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number<br>`arg5`: number | nothing | Sets tex coords (IFImage element). *(from name)* |
| `ScriptCB_IFImage_SetTexture` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets texture (IFImage element). *(from name)* |
| `ScriptCB_IFMaskImage_GetMaskTexCoords` | `obj`: interface object (table) whose element is changed | nothing | Handles IF mask image get mask tex coords. *(from name)* |
| `ScriptCB_IFMaskImage_SetMaskTexCoords` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number<br>`arg5`: number | nothing | Handles IF mask image set mask tex coords. *(from name)* |
| `ScriptCB_IFMaskImage_SetMaskTexture` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Handles IF mask image set mask texture. *(from name)* |
| `ScriptCB_IFModel_GetDepth` | `obj`: interface object (table) whose element is changed | number | Returns depth (IFModel element). *(from name)* |
| `ScriptCB_IFModel_GetRotation` | `obj`: interface object (table) whose element is changed | nothing | Returns rotation (IFModel element). *(from name)* |
| `ScriptCB_IFModel_GetScale` | `obj`: interface object (table) whose element is changed | number | Returns scale (IFModel element). *(from name)* |
| `ScriptCB_IFModel_GetTranslation` | `obj`: interface object (table) whose element is changed | nothing | Returns translation (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetAnimation` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets animation (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetDepth` | `obj`: interface object (table) whose element is changed<br>`arg2`: number | nothing | Sets depth (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetLighting` | `obj`: interface object (table) whose element is changed<br>`arg2`: number (whole) | nothing | Sets lighting (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetModel` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets model (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetOmegaY` | `obj`: interface object (table) whose element is changed<br>`arg2`: number | nothing | Sets omega Y (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetRotation` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number<br>`arg5`: number | nothing | Sets rotation (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetScale` | `obj`: interface object (table) whose element is changed<br>`arg2`: number | nothing | Sets scale (IFModel element). *(from name)* |
| `ScriptCB_IFModel_SetTranslation` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets translation (IFModel element). *(from name)* |
| `ScriptCB_IFObj_BringToFront` | `obj`: interface object (table) whose element is changed | nothing | Handles bring to front (IFObj element). *(from name)* |
| `ScriptCB_IFObj_CreateHotSpot` | `arg1`: unknown<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number<br>`...`: more: number | nothing | Handles create hot spot (IFObj element). *(from name)* |
| `ScriptCB_IFObj_Enable` | `obj`: interface object (table) whose element is changed<br>`arg2`: number (whole) | nothing | Enables  (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetAlpha` | `obj`: interface object (table) whose element is changed | number | Returns alpha (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetColor` | `obj`: interface object (table) whose element is changed | 3 values: number, number, number | Returns color (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetCPointer` | none | ? | Returns C pointer (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetPos` | `obj`: interface object (table) whose element is changed | nothing | Returns pos (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetPosition` | `obj`: interface object (table) whose element is changed | nothing | Returns position (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetVis` | `obj`: interface object (table) whose element is changed | boolean (1 or nil) | Returns vis (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetWidthHeight` | `obj`: interface object (table) whose element is changed | nothing | Returns width height (IFObj element). *(from name)* |
| `ScriptCB_IFObj_GetZOrder` | `obj`: interface object (table) whose element is changed | number | Returns Z order (IFObj element). *(from name)* |
| `ScriptCB_IFObj_IsEnabled` | `obj`: interface object (table) whose element is changed | number | Returns whether "enabled" is true (IFObj element). *(from name)* |
| `ScriptCB_IFObj_IsGroup` | `obj`: interface object (table) whose element is changed | number | Returns whether "group" is true (IFObj element). *(from name)* |
| `ScriptCB_IFObj_MouseOver` | `arg1`: unknown<br>`arg2`: number<br>`arg3`: number | nothing | Handles mouse over (IFObj element). *(from name)* |
| `ScriptCB_IFObj_RemoveHotSpot` | none | nothing | Removes hot spot (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SendToBack` | `obj`: interface object (table) whose element is changed | nothing | Sends to back (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetAlpha` | `obj`: interface object (table) whose element is changed<br>`arg2`: number | nothing | Sets alpha (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetBasicRotation` | `obj`: interface object (table) whose element is changed<br>`arg2`: number | nothing | Sets basic rotation (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetColor` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets color (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetPos` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets pos (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetPosition` | `obj`: interface object (table) whose element is changed | nothing | Sets position (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetRelativeRotation` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets relative rotation (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetRotation` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets rotation (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetScreenPosition` | `...`: more: number | nothing | Sets screen position (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetUseSafezone` | `...`: more: number | nothing | Sets use safezone (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetVis` | `obj`: interface object (table) whose element is changed | nothing | Sets vis (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetWidthHeight` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number | nothing | Sets width height (IFObj element). *(from name)* |
| `ScriptCB_IFObj_SetZOrder` | `obj`: interface object (table) whose element is changed<br>`arg2`: number (whole) | nothing | Sets Z order (IFObj element). *(from name)* |
| `ScriptCB_IFObj_TestHotSpot` | none | nothing | Handles test hot spot (IFObj element). *(from name)* |
| `ScriptCB_IFText_GetDisplayRect` | `obj`: interface object (table) whose element is changed | nothing | Returns display rect (IFText element). *(from name)* |
| `ScriptCB_IFText_GetIntercharacterSpacing` | `obj`: interface object (table) whose element is changed | number | Returns intercharacter spacing (IFText element). *(from name)* |
| `ScriptCB_IFText_GetLeading` | `obj`: interface object (table) whose element is changed | number | Returns leading (IFText element). *(from name)* |
| `ScriptCB_IFText_GetTextBox` | `obj`: interface object (table) whose element is changed | nothing | Returns text box (IFText element). *(from name)* |
| `ScriptCB_IFText_GetTextExtent` | `obj`: interface object (table) whose element is changed | number | Returns text extent (IFText element). *(from name)* |
| `ScriptCB_IFText_GetTextScaleX` | `obj`: interface object (table) whose element is changed | number | Returns text scale X (IFText element). *(from name)* |
| `ScriptCB_IFText_GetTextScaleY` | `obj`: interface object (table) whose element is changed | number | Returns text scale Y (IFText element). *(from name)* |
| `ScriptCB_IFText_SetFont` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets font (IFText element). *(from name)* |
| `ScriptCB_IFText_SetIntercharacterSpacing` | `obj`: interface object (table) whose element is changed<br>`arg2`: number (whole) | nothing | Sets intercharacter spacing (IFText element). *(from name)* |
| `ScriptCB_IFText_SetJustify` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets justify (IFText element). *(from name)* |
| `ScriptCB_IFText_SetLeading` | `obj`: interface object (table) whose element is changed<br>`arg2`: number (whole) | nothing | Sets leading (IFText element). *(from name)* |
| `ScriptCB_IFText_SetString` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets string (IFText element). *(from name)* |
| `ScriptCB_IFText_SetTextBox` | `obj`: interface object (table) whose element is changed<br>`arg2`: number (whole)<br>`arg3`: number (whole) | nothing | Sets text box (IFText element). *(from name)* |
| `ScriptCB_IFText_SetTextBreak` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets text break (IFText element). *(from name)* |
| `ScriptCB_IFText_SetTextPosition` | `obj`: interface object (table) whose element is changed | nothing | Sets text position (IFText element). *(from name)* |
| `ScriptCB_IFText_SetTextScale` | `obj`: interface object (table) whose element is changed<br>`arg2`: number<br>`arg3`: number | nothing | Sets text scale (IFText element). *(from name)* |
| `ScriptCB_IFText_SetTextStyle` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets text style (IFText element). *(from name)* |
| `ScriptCB_IFText_SetUString` | `obj`: interface object (table) whose element is changed<br>`arg2`: string | nothing | Sets U string (IFText element). *(from name)* |
| `ScriptCB_IsErrorBoxOpen` | none | boolean (1 or nil) | Returns whether "error box open" is true. *(from name)* |
| `ScriptCB_IsFileExist` | `path`: string | number | Returns whether "file exist" is true. *(from name)* |
| `ScriptCB_IsMoviePlaying` | none | boolean (1 or nil) | Returns whether "movie playing" is true. *(from name)* |
| `ScriptCB_IsPAL` | none | number | Returns whether "PAL" is true. *(from name)* |
| `ScriptCB_IsPopupOpen` | none | boolean (1 or nil) | Returns whether "popup open" is true. *(from name)* |
| `ScriptCB_IsPropertyPlayingNow` | `arg1`: string | boolean (1 or nil) | Returns whether "property playing now" is true. *(from name)* |
| `ScriptCB_LeaderBoardDownloadDone` | none | number | Handles leader board download done. *(from name)* |
| `ScriptCB_OpenErrorBox` | `arg1`: number<br>`arg2`: string | nothing | Opens error box. *(from name)* |
| `ScriptCB_OpenMovie` | `arg1`: string<br>`arg2`: string | nothing | Opens movie. *(from name)* |
| `ScriptCB_OpenPopup` | `arg1`: string | nothing | Opens popup. *(from name)* |
| `ScriptCB_PlayMovie` | `arg1`: string<br>`arg2`: number (whole)<br>`arg3`: string<br>`arg4`: number (whole)<br>`arg5`: number (whole)<br>`arg6`: number (whole)<br>`arg7`: number (whole) | nothing | Plays movie. *(from name)* |
| `ScriptCB_PopScreen` | `arg1`: string | nothing | Handles pop screen. *(from name)* |
| `ScriptCB_PushScreen` | `arg1`: string | nothing | Handles push screen. *(from name)* |
| `ScriptCB_ResetControl` | none | nothing | Resets control. *(from name)* |
| `ScriptCB_ResetLeaderBoardPlayerData` | `arg1`: string | nothing | Resets leader board player data. *(from name)* |
| `ScriptCB_SaveCalibration` | `arg1`: number (whole)<br>`arg2`: number (whole) | nothing | Saves calibration. *(from name)* |
| `ScriptCB_SetBinding` | `arg1`: number (whole) | number | Sets binding. *(from name)* |
| `ScriptCB_SetIFScreen` | `arg1`: string | nothing | Sets IF screen. *(from name)* |
| `ScriptCB_SetIFScreenViewport` | `arg1`: string<br>`arg2`: number (whole) | nothing | Sets IF screen viewport. *(from name)* |
| `ScriptCB_SetIgnoreInputs` | `arg1`: number (whole) | nothing | Sets ignore inputs. *(from name)* |
| `ScriptCB_SetMovieAudioBus` | `arg1`: string | nothing | Sets movie audio bus. *(from name)* |
| `ScriptCB_SetSunlight` | none | ? | Sets sunlight. *(from name)* |
| `ScriptCB_StopMovie` | none | nothing | Stops movie. *(from name)* |
| `ScriptCB_UpdateCalibration` | `arg1`: number (whole) | table with fields `padname`, `portid`, `axisname`, `currentvalue`, `minimum`, `center`, `maximum` | Updates calibration. *(from name)* |

## Game: network / multiplayer (127)

| Function | Parameters | Returns | Description |
|---|---|---|---|
| `ScriptCB_AllowSkipDNAS` | none | boolean (1 or nil) | Handles allow skip DNAS. *(from name)* |
| `ScriptCB_ApplyFilters` | `...`: more: string | nothing | Handles apply filters. *(from name)* |
| `ScriptCB_AutoNetJoin` | none | boolean (1 or nil) | Handles auto net join. *(from name)* |
| `ScriptCB_BeginDSSessionList` | none | nothing | Begins DS session list. *(from name)* |
| `ScriptCB_BeginFriends` | `arg1`: any (optional) | nothing | Begins friends. *(from name)* |
| `ScriptCB_BeginJoin` | `arg1`: string | nothing | Begins join. *(from name)* |
| `ScriptCB_BeginJoinIP` | `arg1`: string<br>`...`: more: string | nothing | Begins join IP. *(from name)* |
| `ScriptCB_BeginJoinSpecial` | none | nothing | Begins join special. *(from name)* |
| `ScriptCB_BeginLeave` | none | nothing | Begins leave. *(from name)* |
| `ScriptCB_BeginLobby` | none | table with fields `launchflag` | Begins lobby. *(from name)* |
| `ScriptCB_BeginMPMetagame` | none | nothing | Begins MP metagame. *(from name)* |
| `ScriptCB_BeginQuickmatch` | none | nothing | Begins quickmatch. *(from name)* |
| `ScriptCB_BeginSessionList` | none | boolean (1 or nil) | Begins session list. *(from name)* |
| `ScriptCB_CancelDSSessionList` | none | nothing | Cancels DS session list. *(from name)* |
| `ScriptCB_CancelFriends` | none | nothing | Cancels friends. *(from name)* |
| `ScriptCB_CancelJoin` | none | nothing | Cancels join. *(from name)* |
| `ScriptCB_CancelLeave` | none | nothing | Cancels leave. *(from name)* |
| `ScriptCB_CancelLobby` | none | nothing | Cancels lobby. *(from name)* |
| `ScriptCB_CancelLogin` | none | nothing | Cancels login. *(from name)* |
| `ScriptCB_CancelQuickmatch` | none | nothing | Cancels quickmatch. *(from name)* |
| `ScriptCB_CancelSessionList` | none | nothing | Cancels session list. *(from name)* |
| `ScriptCB_CanClientLeaveStats` | none | boolean (1 or nil) | Returns whether it can "client leave stats". *(from name)* |
| `ScriptCB_CanSupportMaxPlayers` | none | boolean (1 or nil) | Returns whether it can "support max players". *(from name)* |
| `ScriptCB_CheckForPatch` | `arg1`: number (whole) | number | Checks for patch. *(from name)* |
| `ScriptCB_ClearError` | none | nothing | Clears error. *(from name)* |
| `ScriptCB_ClearPrevSessionId` | none | nothing | Clears prev session id. *(from name)* |
| `ScriptCB_CloseNetShell` | `...`: more: number (whole) | nothing | Closes net shell. *(from name)* |
| `ScriptCB_DoFriendAction` | `arg1`: string | nothing | Runs friend action. *(from name)* |
| `ScriptCB_DownloadJournals` | none | nothing | Downloads journals. *(from name)* |
| `ScriptCB_EnableJournal` | none | nothing | Enables journal. *(from name)* |
| `ScriptCB_EnablePlayback` | none | nothing | Enables playback. *(from name)* |
| `ScriptCB_EndAutoNet` | none | nothing | Ends auto net. *(from name)* |
| `ScriptCB_GetAmHost` | none | boolean (1 or nil) | Returns am host. *(from name)* |
| `ScriptCB_GetAutoAssignTeams` | none | boolean (1 or nil) | Returns auto assign teams. *(from name)* |
| `ScriptCB_GetAutoNetMode` | none | string | Returns auto net mode. *(from name)* |
| `ScriptCB_GetCmdlineLogin` | none | 3 values: string, string, string | Returns cmdline login. *(from name)* |
| `ScriptCB_GetConnectType` | none | string | Returns connect type. *(from name)* |
| `ScriptCB_GetDSSessionList` | none | table with fields `indexstr`, `namestr` | Returns DS session list. *(from name)* |
| `ScriptCB_GetError` | none | number / string | Returns error. *(from name)* |
| `ScriptCB_GetExtraSessionInfo` | none | table with fields `text`, `kills`, `deaths`, `cps` | Returns extra session info. *(from name)* |
| `ScriptCB_GetFriendActions` | none | table | Returns friend actions. *(from name)* |
| `ScriptCB_GetFriendListIcon` | none | number | Returns friend list icon. *(from name)* |
| `ScriptCB_GetFriendStateStr` | none | string | Returns friend state str. *(from name)* |
| `ScriptCB_GetGameName` | none | string | Returns game name. *(from name)* |
| `ScriptCB_GetGSProfileInfo` | none | string / number | Returns GS profile info. *(from name)* |
| `ScriptCB_GetIPAddr` | none | string | Returns IP addr. *(from name)* |
| `ScriptCB_GetLatestError` | none | 2 values: number, string | Returns latest error. *(from name)* |
| `ScriptCB_GetLobbyPlayerCount` | none | number | Returns lobby player count. *(from name)* |
| `ScriptCB_GetLobbyPlayerFlags` | `arg1`: string<br>`arg2`: number (whole) | 3 values: boolean, boolean, boolean | Returns lobby player flags. *(from name)* |
| `ScriptCB_GetLobbyPlayerlist` | none | table with fields `indexstr`, `namestr`, `pingstr`, `killsstr`, `bwstr`, `iQOS`, `iTeam` | Returns lobby playerlist. *(from name)* |
| `ScriptCB_GetLoginName` | none | nil / string | Returns login name. *(from name)* |
| `ScriptCB_GetNetGameDefaults` | none | number / boolean (1 or nil) | Returns net game defaults. *(from name)* |
| `ScriptCB_GetOnlineOpts` | none | boolean (1 or nil) / number | Returns online opts. *(from name)* |
| `ScriptCB_GetOnlineService` | none | string | Returns online service. *(from name)* |
| `ScriptCB_GetSessionList` | none | table with fields `namestr`, `numplayers`, `mapname`, `servertype`, `pingint`, `sessionIdx`, `iNumSessions`, `SelectedIdx`, `CursorIdx` | Returns session list. *(from name)* |
| `ScriptCB_GetSessionListPercent` | none | number | Returns session list percent. *(from name)* |
| `ScriptCB_GetSessionSortMode` | none | number | Returns session sort mode. *(from name)* |
| `ScriptCB_GetSkipToNTGUIProfileName` | none | string | Returns skip to NTGUI profile name. *(from name)* |
| `ScriptCB_GetSortOrder` | none | boolean (1 or nil) | Returns sort order. *(from name)* |
| `ScriptCB_HasServerLaunched` | none | boolean (1 or nil) | Returns whether it has "server launched". *(from name)* |
| `ScriptCB_InMultiplayer` | none | boolean (1 or nil) | Handles in multiplayer. *(from name)* |
| `ScriptCB_InNetGame` | none | boolean (1 or nil) | Handles in net game. *(from name)* |
| `ScriptCB_InNetSession` | none | boolean (1 or nil) | Handles in net session. *(from name)* |
| `ScriptCB_IsAutoNet` | none | boolean (1 or nil) | Returns whether "auto net" is true. *(from name)* |
| `ScriptCB_IsBadNetworkConnection` | none | boolean (1 or nil) | Returns whether "bad network connection" is true. *(from name)* |
| `ScriptCB_IsBootInvitePending` | none | boolean (1 or nil) | Returns whether "boot invite pending" is true. *(from name)* |
| `ScriptCB_IsCmdlineJoinPending` | none | string / boolean (1 or nil) | Returns whether "cmdline join pending" is true. *(from name)* |
| `ScriptCB_IsDedicated` | none | boolean (1 or nil) | Returns whether "dedicated" is true. *(from name)* |
| `ScriptCB_IsInShell` | none | boolean (1 or nil) | Returns whether "in shell" is true. *(from name)* |
| `ScriptCB_IsJoinDone` | none | number | Returns whether "join done" is true. *(from name)* |
| `ScriptCB_IsLeaveDone` | none | number | Returns whether "leave done" is true. *(from name)* |
| `ScriptCB_IsLoggedIn` | none | boolean (1 or nil) | Returns whether "logged in" is true. *(from name)* |
| `ScriptCB_IsLoginDone` | none | number | Returns whether "login done" is true. *(from name)* |
| `ScriptCB_IsNetCableIn` | none | boolean (1 or nil) | Returns whether "net cable in" is true. *(from name)* |
| `ScriptCB_IsNetHWPresent` | none | boolean (1 or nil) | Returns whether "net HW present" is true. *(from name)* |
| `ScriptCB_IsNetworkOn` | none | boolean (1 or nil) | Returns whether "network on" is true. *(from name)* |
| `ScriptCB_IsQuickmatchDone` | none | number | Returns whether "quickmatch done" is true. *(from name)* |
| `ScriptCB_IsSessionReady` | none | boolean (1 or nil) | Returns whether "session ready" is true. *(from name)* |
| `ScriptCB_IsSpecialJoinPending` | none | boolean (1 or nil) | Returns whether "special join pending" is true. *(from name)* |
| `ScriptCB_LastSignInError` | none | string | Handles last sign in error. *(from name)* |
| `ScriptCB_LaunchDSSessionList` | none | nothing | Launches DS session list. *(from name)* |
| `ScriptCB_LaunchJoin` | none | nothing | Launches join. *(from name)* |
| `ScriptCB_LaunchLeave` | none | nothing | Launches leave. *(from name)* |
| `ScriptCB_LaunchLobby` | none | nothing | Launches lobby. *(from name)* |
| `ScriptCB_LaunchQuickmatch` | none | nothing | Launches quickmatch. *(from name)* |
| `ScriptCB_LaunchSessionList` | none | nothing | Launches session list. *(from name)* |
| `ScriptCB_LobbyAction` | `arg1`: number (whole)<br>`arg2`: string<br>`arg3`: string | nothing | Handles lobby action. *(from name)* |
| `ScriptCB_NetWasClient` | none | boolean (1 or nil) | Handles net was client. *(from name)* |
| `ScriptCB_NetWasDedicated` | none | boolean (1 or nil) | Handles net was dedicated. *(from name)* |
| `ScriptCB_NetWasDedicatedQuit` | none | number | Handles net was dedicated quit. *(from name)* |
| `ScriptCB_NetWasHost` | none | boolean (1 or nil) | Handles net was host. *(from name)* |
| `ScriptCB_NextHost` | none | nothing | Moves to the next host. *(from name)* |
| `ScriptCB_OpenNetShell` | `...`: more: number (whole) | nothing | Opens net shell. *(from name)* |
| `ScriptCB_PauseSessionList` | none | nothing | Pauses session list. *(from name)* |
| `ScriptCB_PreviousHost` | none | nothing | Handles previous host. *(from name)* |
| `ScriptCB_ResetSkipToNTGUI` | none | nothing | Resets skip to NTGUI. *(from name)* |
| `ScriptCB_SearchStatsRank` | none | ? | Handles search stats rank. *(from name)* |
| `ScriptCB_SetAmHost` | `arg1`: any (optional) | nothing | Sets am host. *(from name)* |
| `ScriptCB_SetConnectType` | `arg1`: string | nothing | Sets connect type. *(from name)* |
| `ScriptCB_SetDedicated` | `arg1`: any (optional) | nothing | Sets dedicated. *(from name)* |
| `ScriptCB_SetGameName` | `arg1`: string | nothing | Sets game name. *(from name)* |
| `ScriptCB_SetGSProfileInfo` | `arg1`: string<br>`arg2`: string<br>`arg3`: string<br>`arg4`: number (whole)<br>`arg5`: number (whole) | nothing | Sets GS profile info. *(from name)* |
| `ScriptCB_SetHostLimit` | `arg1`: number (whole) | nothing | Sets host limit. *(from name)* |
| `ScriptCB_SetInNetGame` | `arg1`: any (optional) | ? | Sets in net game. *(from name)* |
| `ScriptCB_SetNetGameDefaults` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: number (whole)<br>`arg4`: number (whole)<br>`arg5`: any (optional)<br>`arg6`: any (optional)<br>`arg7`: any (optional)<br>`arg8`: number (whole)<br>`arg9`: any (optional)<br>`arg10`: number (whole)<br>`arg11`: string<br>`arg12`: number (whole) | nothing | Sets net game defaults. *(from name)* |
| `ScriptCB_SetNetLoginName` | `arg1`: string | nothing | Sets net login name. *(from name)* |
| `ScriptCB_SetNoticeNoCable` | `arg1`: any (optional) | nothing | Sets notice no cable. *(from name)* |
| `ScriptCB_SetNumBots` | `arg1`: number (whole) | nothing | Sets num bots. *(from name)* |
| `ScriptCB_SetOnlineOpts` | `arg1`: any (optional)<br>`arg2`: any (optional)<br>`arg3`: number (whole)<br>`arg4`: number (whole)<br>`arg5`: number (whole)<br>`arg6`: number (whole)<br>`arg7`: number (whole)<br>`arg8`: number (whole)<br>`arg9`: any (optional) | nothing | Sets online opts. *(from name)* |
| `ScriptCB_SetSessionSortMode` | `arg1`: number (whole) | nothing | Sets session sort mode. *(from name)* |
| `ScriptCB_SetSortOrder` | none | nothing | Sets sort order. *(from name)* |
| `ScriptCB_SetVoiceLocalEchoEnable` | `arg1`: number (whole) | nothing | Sets voice local echo enable. *(from name)* |
| `ScriptCB_SkipToNTGUI` | none | boolean (1 or nil) | Handles skip to NTGUI. *(from name)* |
| `ScriptCB_StartLogin` | none | nothing | Starts login. *(from name)* |
| `ScriptCB_StartLoginDedicatedServer` | none | nothing | Starts login dedicated server. *(from name)* |
| `ScriptCB_TrackLoginErrors` | `arg1`: any (optional) | nothing | Handles track login errors. *(from name)* |
| `ScriptCB_UpdateDSSessionList` | none | nothing | Updates DS session list. *(from name)* |
| `ScriptCB_UpdateFriends` | `arg1`: any (optional) | nothing | Updates friends. *(from name)* |
| `ScriptCB_UpdateJoin` | none | nothing | Updates join. *(from name)* |
| `ScriptCB_UpdateLeave` | none | nothing | Updates leave. *(from name)* |
| `ScriptCB_UpdateLobby` | `arg1`: any (optional) | nothing | Updates lobby. *(from name)* |
| `ScriptCB_UpdateMPMetagame` | none | nothing | Updates MP metagame. *(from name)* |
| `ScriptCB_UpdateQuickmatch` | none | nothing | Updates quickmatch. *(from name)* |
| `ScriptCB_UpdateSessionList` | none | table with fields `CursorIdx` | Updates session list. *(from name)* |
| `ScriptCB_UploadJournals` | none | nothing | Handles upload journals. *(from name)* |
| `ScriptCB_VoteKick` | `arg1`: string | nothing | Handles vote kick. *(from name)* |
| `ScriptCB_VoteOrNominate` | none | nothing | Handles vote or nominate. *(from name)* |

## Game: sound and music (45)

| Function | Parameters | Returns | Description |
|---|---|---|---|
| `AudioStreamAppendSegments` | `arg1`: string<br>`arg2`: string<br>`arg3`: number (whole) | nothing | Handles audio stream append segments. *(from name)* |
| `AudioStreamComplete` | `arg1`: number (whole) | number | Handles audio stream complete. *(from name)* |
| `CloseAudioStream` | `arg1`: number (whole) | nothing | Closes audio stream. *(from name)* |
| `OpenAudioStream` | `arg1`: string<br>`arg2`: string | nothing | Opens audio stream. *(from name)* |
| `PlayAudioStream` | `arg1`: unknown<br>`arg2`: unknown<br>`arg3`: string<br>`arg4`: number<br>`arg5`: string<br>`...`: more: number (whole) / number | nothing | Plays audio stream. *(from name)* |
| `PlayAudioStreamUsingProperties` | `arg1`: string<br>`arg2`: string<br>`...`: more: number (whole) | nothing | Plays audio stream using properties. *(from name)* |
| `ScaleSoundParameter` | `arg1`: string<br>`arg2`: string<br>`arg3`: number | nothing | Handles scale sound parameter. *(from name)* |
| `ScriptCB_EffectsEnabled` | none | boolean (1 or nil) | Handles effects enabled. *(from name)* |
| `ScriptCB_GetBassManagement` | none | boolean (1 or nil) | Returns bass management. *(from name)* |
| `ScriptCB_GetEAXVersion` | none | number | Returns EAX version. *(from name)* |
| `ScriptCB_GetMixConfig` | none | number | Returns mix config. *(from name)* |
| `ScriptCB_GetMixConfigChanged` | none | boolean (1 or nil) | Returns mix config changed. *(from name)* |
| `ScriptCB_GetOutputMode` | none | number | Returns output mode. *(from name)* |
| `ScriptCB_GetVoiceEnable` | none | boolean (1 or nil) | Returns voice enable. *(from name)* |
| `ScriptCB_GetVolumes` | none | 5 values: number, number, number, number, number | Returns volumes. *(from name)* |
| `ScriptCB_HWSupport` | none | 2 values: boolean, boolean | Handles HW support. *(from name)* |
| `ScriptCB_IsShellMusicPlaying` | `arg1`: string | number | Returns whether "shell music playing" is true. *(from name)* |
| `ScriptCB_NextMixConfig` | none | nothing | Moves to the next mix config. *(from name)* |
| `ScriptCB_NextOutputMode` | none | nothing | Moves to the next output mode. *(from name)* |
| `ScriptCB_PlayAuditionEffect` | none | nothing | Plays audition effect. *(from name)* |
| `ScriptCB_PreviousMixConfig` | none | nothing | Handles previous mix config. *(from name)* |
| `ScriptCB_PreviousOutputMode` | none | nothing | Handles previous output mode. *(from name)* |
| `ScriptCB_SetBassManagement` | `arg1`: any (optional) | nothing | Sets bass management. *(from name)* |
| `ScriptCB_SetBleedingRepeatTime` | `arg1`: number | nothing | Sets bleeding repeat time. *(from name)* |
| `ScriptCB_SetShellMusic` | `arg1`: string | nothing | Sets shell music. *(from name)* |
| `ScriptCB_SetShellMusicInterval` | `...`: more: number | nothing | Sets shell music interval. *(from name)* |
| `ScriptCB_SetVolumes` | `arg1`: number<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Sets volumes. *(from name)* |
| `ScriptCB_ShellPlayDelayedStream` | `arg1`: string<br>`arg2`: number (whole)<br>`arg3`: number<br>`arg4`: string<br>`arg5`: number (whole) | nothing | Handles shell play delayed stream. *(from name)* |
| `ScriptCB_SndBusFade` | `arg1`: string<br>`arg2`: number<br>`arg3`: number<br>`arg4`: number | nothing | Handles sound bus fade. *(from name)* |
| `ScriptCB_SndPlaySound` | `sound`: string<br>`arg2`: number (whole)<br>`arg3`: string | nothing | Handles sound play sound. *(from name)* |
| `ScriptCB_SoundDisable` | none | nothing | Handles sound disable. *(from name)* |
| `ScriptCB_SoundEnable` | none | nothing | Handles sound enable. *(from name)* |
| `ScriptCB_ToggleEffects` | none | nothing | Toggles effects. *(from name)* |
| `ScriptCB_VoiceEnable` | `arg1`: any (optional) | nothing | Handles voice enable. *(from name)* |
| `SetAmbientMusic` | `arg1`: number (whole)<br>`arg2`: number (whole) or number<br>`arg3`: string<br>`arg4`: number (whole)<br>`...`: more: number (whole) | nothing | Sets ambient music. *(from name)* |
| `SetAttackingTeam` | `arg1`: number (whole) | nothing | Sets attacking team. *(from name)* |
| `SetBleedingVoiceOver` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: string<br>`arg4`: number (whole) | nothing | Sets bleeding voice over. *(from name)* |
| `SetDefeatMusic` | `arg1`: number (whole)<br>`arg2`: string | nothing | Sets defeat music. *(from name)* |
| `SetLowReinforcementsVoiceOver` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: string<br>`arg4`: number (whole) or number<br>`...`: more: number (whole) | nothing | Sets low reinforcements voice over. *(from name)* |
| `SetOutOfBoundsVoiceOver` | `arg1`: number (whole)<br>`arg2`: string | nothing | Sets out of bounds voice over. *(from name)* |
| `SetPlanetaryBonusVoiceOver` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: number (whole) or string<br>`arg4`: string | nothing | Sets planetary bonus voice over. *(from name)* |
| `SetReservesVO` | `arg1`: number (whole)<br>`arg2`: number (whole)<br>`arg3`: string | nothing | Sets reserves VO. *(from name)* |
| `SetSoundEffect` | `arg1`: string<br>`arg2`: string | nothing | Sets sound effect. *(from name)* |
| `SetVictoryMusic` | `arg1`: number (whole)<br>`arg2`: string | nothing | Sets victory music. *(from name)* |
| `StopAudioStream` | `arg1`: number (whole)<br>`...`: more: number (whole) | nothing | Stops audio stream. *(from name)* |

## Lua 4.0 base library (37)

| Function | Description |
|---|---|
| `_ALERT(message: string)` | Low-level error output. The retail game discards it; SWBFE logs it as [lua error]. |
| `_ERRORMESSAGE(message: string)` | Called with the message (plus traceback) when a Lua error occurs; passes it on to _ALERT. |
| `assert(v: any, message: string?) -> v` | Raises an error with message (default "assertion failed!") if v is nil. |
| `call(func: function, args: table, mode: string?, errhandler: function?) -> ...` | Calls func with the elements of args as arguments. mode "x" catches errors, "p" packs results into a table. |
| `collectgarbage(limit: number?)` | Sets the garbage-collector threshold (in KB) and forces a collection. |
| `copytagmethods(tagto: number, tagfrom: number) -> number` | Copies all tag methods from one tag to another. |
| `dofile(filename: string) -> ...` | Runs a Lua file from disk. Returns its results, or nil on error. |
| `dostring(code: string, chunkname: string?) -> ...` | Runs a string of Lua code. Returns its results, or nil on error. |
| `error(message: string?)` | Raises an error; message is passed to _ERRORMESSAGE. |
| `foreach(t: table, func: function(key, value)) -> any` | Calls func for every key/value pair of t; stops early if func returns non-nil and returns that value. |
| `foreachi(t: table, func: function(index, value)) -> any` | Like foreach but only for integer indices 1..getn(t), in order. |
| `foreachvar(func: function(name, value)) -> any` | Deprecated (Lua 3.2): iterates over all global variables. |
| `gcinfo() -> number, number` | Returns the memory in use (KB) and the current GC threshold (KB). |
| `getglobal(name: string) -> any` | Returns the value of the global variable name (respects tag methods). |
| `getn(t: table) -> number` | Returns the size of a list table (field n, or the largest integer index). |
| `gettagmethod(tag: number, event: string) -> function` | Returns the tag method for the given tag and event. |
| `globals(t: table?) -> table` | Returns the table of globals; if t is given it becomes the new global table. |
| `newtag() -> number` | Creates a new tag for use with settag/settagmethod. |
| `next(t: table, key: any?) -> key, value` | Returns the next key/value pair of t after key (nil starts the traversal). |
| `nextvar(name: string?) -> name, value` | Deprecated (Lua 3.2): traverses global variables. |
| `print(...)` | Prints its arguments. Retail game: no output; SWBFE sends it to the log/console. |
| `rawget(t: table, key: any) -> any` | Reads t[key] without calling tag methods. |
| `rawgetglobal(name: string) -> any` | Deprecated alias: reads a global without tag methods. |
| `rawgettable(t: table, key: any) -> any` | Deprecated alias of rawget. |
| `rawset(t: table, key: any, value: any)` | Sets t[key] = value without calling tag methods. |
| `rawsetglobal(name: string, value: any)` | Deprecated alias: sets a global without tag methods. |
| `rawsettable(t: table, key: any, value: any)` | Deprecated alias of rawset. |
| `setglobal(name: string, value: any)` | Sets the global variable name to value. |
| `settag(t: table, tag: number) -> table` | Sets the tag of a table. |
| `settagmethod(tag: number, event: string, func: function) -> function` | Sets a tag method (metamethod) and returns the old one. |
| `sort(t: table, comp: function(a, b)?)` | Sorts the list t in place; comp is an optional less-than function. |
| `tag(v: any) -> number` | Returns the tag of a value. |
| `tinsert(t: table, [pos: number,] value: any)` | Inserts value into list t at pos (default: at the end). |
| `tonumber(v: any, base: number?) -> number` | Converts v to a number, or returns nil. base 2..36 for integer strings. |
| `tostring(v: any) -> string` | Converts any value to a readable string. |
| `tremove(t: table, pos: number?) -> any` | Removes and returns element pos (default: the last) from list t. |
| `type(v: any) -> string` | Returns the type name: "nil", "number", "string", "table", "function" or "userdata". |

## Lua 4.0 string library (11)

| Function | Description |
|---|---|
| `ascii(s: string, i: number?) -> number` | Engine-specific alias of strbyte: character code of s at position i. |
| `format(fmt: string, ...) -> string` | printf-style formatting (%d %s %f %x %q ...). |
| `gsub(s: string, pattern: string, repl: string|table|function, n: number?) -> string, number` | Global pattern substitution; returns the new string and the number of matches. |
| `strbyte(s: string, i: number?) -> number` | Character code of s at position i (default 1). |
| `strchar(...: number) -> string` | Builds a string from character codes. |
| `strfind(s: string, pattern: string, init: number?, plain: any?) -> start, end, captures...` | Finds pattern in s; returns positions and captures, or nil. |
| `strlen(s: string) -> number` | Length of s. |
| `strlower(s: string) -> string` | Lower-case copy of s. |
| `strrep(s: string, n: number) -> string` | s repeated n times. |
| `strsub(s: string, i: number, j: number?) -> string` | Substring from i to j (negative values count from the end). |
| `strupper(s: string) -> string` | Upper-case copy of s. |

## Lua 4.0 math library (23)

| Function | Description |
|---|---|
| `abs(x: number) -> number` | Absolute value. |
| `acos(x: number) -> number` | Arc cosine, in degrees. |
| `asin(x: number) -> number` | Arc sine, in degrees. |
| `atan(x: number) -> number` | Arc tangent, in degrees. |
| `atan2(y: number, x: number) -> number` | Arc tangent of y/x, in degrees. |
| `ceil(x: number) -> number` | Rounds up. |
| `cos(deg: number) -> number` | Cosine of an angle in degrees. |
| `deg(rad: number) -> number` | Radians to degrees. |
| `exp(x: number) -> number` | e^x. |
| `floor(x: number) -> number` | Rounds down. |
| `frexp(x: number) -> number, number` | Splits x into mantissa and exponent. |
| `ldexp(m: number, e: number) -> number` | m * 2^e. |
| `log(x: number) -> number` | Natural logarithm. |
| `log10(x: number) -> number` | Base-10 logarithm. |
| `max(x: number, ...) -> number` | Largest argument. |
| `min(x: number, ...) -> number` | Smallest argument. |
| `mod(a: number, b: number) -> number` | Remainder of a / b (C fmod). |
| `rad(deg: number) -> number` | Degrees to radians. |
| `random(m: number?, n: number?) -> number` | No args: float in [0,1). random(m): integer 1..m. random(m, n): integer m..n. |
| `randomseed(seed: number)` | Seeds the random generator. |
| `sin(deg: number) -> number` | Sine of an angle in degrees. |
| `sqrt(x: number) -> number` | Square root. |
| `tan(deg: number) -> number` | Tangent of an angle in degrees. |

## Lua 4.0 I/O and OS library (19)

| Function | Description |
|---|---|
| `appendto(filename: string) -> handle` | Opens filename for appending and makes it the current output. |
| `clock() -> number` | CPU time used by the program, in seconds. |
| `closefile(handle: userdata) -> boolean` | Closes a file handle. |
| `date(format: string?) -> string` | Formatted date/time (strftime format, default "%c"). |
| `debug()` | Interactive debug prompt reading stdin ("lua_debug>"). Not usable in the game window. |
| `execute(command: string) -> number` | Runs an operating-system shell command. Returns its exit status. |
| `exit(code: number?)` | Terminates the program immediately. |
| `flush(handle: userdata?)` | Flushes a file (default: current output). |
| `getenv(name: string) -> string` | Value of an environment variable, or nil. |
| `openfile(filename: string, mode: string) -> handle` | Opens a file with a C fopen mode ("r", "w", "a", "rb" ...). |
| `read([handle,] format...) -> ...` | Reads from the current input (or handle). Formats: "*l" line, "*n" number, "*a" all, or a byte count. |
| `readfrom(filename: string?) -> handle` | Sets the current input file; no argument restores stdin. |
| `remove(filename: string) -> boolean` | Deletes a file. |
| `rename(old: string, new: string) -> boolean` | Renames a file. |
| `seek(handle: userdata, whence: string?, offset: number?) -> number` | Moves the file position ("set", "cur", "end"). |
| `setlocale(locale: string, category: string?) -> string` | Sets the C locale. |
| `tmpname() -> string` | A name usable for a temporary file. |
| `write([handle,] ...: string|number)` | Writes values to the current output (or handle). |
| `writeto(filename: string?) -> handle` | Sets the current output file; no argument restores stdout. |

## Lua 4.0 debug library (5)

| Function | Description |
|---|---|
| `getinfo(level_or_func: number|function, what: string?) -> table` | Information about a function or stack level (source, currentline, name...). |
| `getlocal(level: number, index: number) -> name, value` | Name and value of a local variable at a stack level. |
| `setcallhook(func: function?)` | Sets a hook called on every function call/return. |
| `setlinehook(func: function?)` | Sets a hook called on every new source line. |
| `setlocal(level: number, index: number, value: any) -> name` | Sets a local variable at a stack level. |
