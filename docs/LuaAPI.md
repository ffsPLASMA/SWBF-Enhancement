# Star Wars Battlefront (2004) – Lua functions and globals

Extracted from the Steam `Battlefront.exe` (SHA-256 `deca98fb…5b772`) by reading the game's registration tables. 652 functions in total.

The game runs **Lua 4.0.1** with `float` numbers. There is no `local function`, `#` or `table.*`/`string.*` syntax from newer Lua: use `getn(t)`, `tinsert`, `strsub` and so on.

## Global variables

Set by the engine (C code):

| Name | Type | Notes |
|---|---|---|
| `_VERSION` | string | `"Lua 4.0.1"` |
| `PI` | number | from the math library |
| `_INPUT`, `_OUTPUT`, `_STDIN`, `_STDOUT`, `_STDERR` | userdata | file handles from the I/O library |
| `_ALERT`, `_ERRORMESSAGE` | function | error output; SWBFE routes `_ALERT` to its log |

Every other global is created by the game's Lua scripts inside the `.lvl` files, for example interface tables (`ifs_*`), mission callbacks (`ScriptInit`, `ScriptPostLoad`) and helper functions. They depend on which screen or mission is loaded, so they can't be read from the exe. To list the globals at any moment, type this into the SWBFE console:

```lua
foreach(globals(), function(k, v) print(k, type(v)) end)
```

## Functions

### Lua 4.0 base library (37)

Standard Lua 4.0.1 functions (`baselib`). The 4 deprecated Lua 3.2 aliases are included.

`_ALERT`, `_ERRORMESSAGE`, `assert`, `call`, `collectgarbage`, `copytagmethods`, `dofile`, `dostring`, `error`, `foreach`, `foreachi`, `foreachvar`, `gcinfo`, `getglobal`, `getn`, `gettagmethod`, `globals`, `newtag`, `next`, `nextvar`, `print`, `rawget`, `rawgetglobal`, `rawgettable`, `rawset`, `rawsetglobal`, `rawsettable`, `setglobal`, `settag`, `settagmethod`, `sort`, `tag`, `tinsert`, `tonumber`, `tostring`, `tremove`, `type`

### Lua 4.0 string library (11)

`ascii`, `format`, `gsub`, `strbyte`, `strchar`, `strfind`, `strlen`, `strlower`, `strrep`, `strsub`, `strupper`

### Lua 4.0 math library (23)

Also sets the global number `PI`. Angles are in degrees (Lua 4 convention).

`abs`, `acos`, `asin`, `atan`, `atan2`, `ceil`, `cos`, `deg`, `exp`, `floor`, `frexp`, `ldexp`, `log`, `log10`, `max`, `min`, `mod`, `rad`, `random`, `randomseed`, `sin`, `sqrt`, `tan`

### Lua 4.0 I/O and OS library (20)

Also sets the globals `_INPUT`, `_OUTPUT`, `_STDIN`, `_STDOUT`, `_STDERR`.

`_ERRORMESSAGE`, `appendto`, `clock`, `closefile`, `date`, `debug`, `execute`, `exit`, `flush`, `getenv`, `openfile`, `read`, `readfrom`, `remove`, `rename`, `seek`, `setlocale`, `tmpname`, `write`, `writeto`

### Lua 4.0 debug library (5)

`getinfo`, `getlocal`, `setcallhook`, `setlinehook`, `setlocal`

### Game: core / shell / profile (ScriptCB) (200)

Registered in every Lua state by `RegisterScriptCallbacks` (the function SWBFE hooks).

`GetMaxMultisamplingModeForScreenSize`, `GetMaxScreenSizeForMultisamplingMode`, `GetMultisamplingModeDescription`, `GetNumMultisamplingQualityModes`, `IsMultisamplingModeForcedFromDriver`, `IsMultisamplingModeSupported`, `IsVideoModeSupported`, `ScriptCB_AddProfile`, `ScriptCB_AreHeroesOn`, `ScriptCB_AreHistoricalRulesOn`, `ScriptCB_AreMetagameRulesOn`, `ScriptCB_CheckIfOkToExitMemoryMode`, `ScriptCB_CheckMemoryCardMark`, `ScriptCB_CheckMouseMark`, `ScriptCB_CheckPlayerListDone`, `ScriptCB_ClientGotStats`, `ScriptCB_DeleteSavedMetagameState`, `ScriptCB_DoesMetagameExistOnCard`, `ScriptCB_DoesMetagameExistOnCardSplitScreen`, `ScriptCB_DoesProfileExistOnCard`, `ScriptCB_DoFile`, `ScriptCB_DoInitialMemcardCheck`, `ScriptCB_DoneCheckDNAS`, `ScriptCB_DoneCheckPatch`, `ScriptCB_EnterMission`, `ScriptCB_FillMultisampleTable`, `ScriptCB_FillResolutionTable`, `ScriptCB_FormatTimeString`, `ScriptCB_Freecamera`, `ScriptCB_GetAutodetectPCVideoOptions`, `ScriptCB_GetAutoGetPlayerCount`, `ScriptCB_GetAutoNetGameName`, `ScriptCB_GetAutoNetIsDedicated`, `ScriptCB_GetAutoNetScript`, `ScriptCB_GetAwardStats`, `ScriptCB_GetBuildStr`, `ScriptCB_GetControlMode`, `ScriptCB_GetControlScale`, `ScriptCB_GetCurrentProfileName`, `ScriptCB_GetCurrentProfileNetName`, `ScriptCB_GetDateStr`, `ScriptCB_GetDifficulty`, `ScriptCB_GetFriendlyFire`, `ScriptCB_GetFunctionIdForAnalogId`, `ScriptCB_GetFunctionIdForButtonId`, `ScriptCB_GetIdealResolution`, `ScriptCB_GetJoySensitivity`, `ScriptCB_GetLanguage`, `ScriptCB_GetLastBattleVictory`, `ScriptCB_getlocalizestr`, `ScriptCB_GetLoginList`, `ScriptCB_GetMaxMissionQueue`, `ScriptCB_GetMissionTime`, `ScriptCB_GetMouseSensitivity`, `ScriptCB_GetNumControllers`, `ScriptCB_GetPausingViewport`, `ScriptCB_GetPCVideoOptions`, `ScriptCB_GetPersonalStats`, `ScriptCB_GetPlatform`, `ScriptCB_GetProfileJoinIP`, `ScriptCB_GetProfileName`, `ScriptCB_GetQuitPlayer`, `ScriptCB_GetSavedMetagameList`, `ScriptCB_GetSavedMetagameListSplitScreen`, `ScriptCB_GetShellActive`, `ScriptCB_GetSPProgress`, `ScriptCB_GetTeamName`, `ScriptCB_GetTeamstats`, `ScriptCB_GetUniqueLoginName`, `ScriptCB_GetVKeyboardCharacter`, `ScriptCB_GetYAxisFlip`, `ScriptCB_HasSeenDNASEULA`, `ScriptCB_HideDownloadableContent`, `ScriptCB_IndexMultipageText`, `ScriptCB_InMemoryProfileMode`, `ScriptCB_IsAutoAimOn`, `ScriptCB_IsCurProfileDirty`, `ScriptCB_IsCurrentMetagame`, `ScriptCB_IsFirstPersonView`, `ScriptCB_IsHorizontalSplitScreen`, `ScriptCB_IsJoystickEnabled`, `ScriptCB_IsLastInputFromJoystick`, `ScriptCB_IsLegalGamespyString`, `ScriptCB_IsMetaAllMapsOn`, `ScriptCB_IsMetagameStateSaved`, `ScriptCB_IsPCVideoFixedFunction`, `ScriptCB_IsPlayerLoggedIn`, `ScriptCB_IsProfileDirty`, `ScriptCB_IsRumbleOn`, `ScriptCB_IsSplitscreen`, `ScriptCB_IsSPStateSaved`, `ScriptCB_IsToolTipAuto`, `ScriptCB_IsToolTipOn`, `ScriptCB_IsUniqueLoginName`, `ScriptCB_LaunchDemo`, `ScriptCB_LoadMetagameState`, `ScriptCB_LoadSavePopupResult`, `ScriptCB_Logout`, `ScriptCB_MarkCurrentProfile`, `ScriptCB_MarkMemoryCard`, `ScriptCB_MetagameSetBonus`, `ScriptCB_NextToolTipState`, `ScriptCB_PersonalStatsSetTitles`, `ScriptCB_PrevToolTipState`, `ScriptCB_QuitFromStats`, `ScriptCB_QuitToShell`, `ScriptCB_QuitToWindows`, `ScriptCB_random`, `ScriptCB_ReadAllControllers`, `ScriptCB_ReadLeftstick`, `ScriptCB_Reboot`, `ScriptCB_ReloadMarkedProfile`, `ScriptCB_ResetControlsToDefault`, `ScriptCB_ResetGameOptionsToDefault`, `ScriptCB_ResetMouseMark`, `ScriptCB_ResetSkipToPlayerList`, `ScriptCB_ResetSoundToDefault`, `ScriptCB_ResetToolTips`, `ScriptCB_RestartMission`, `ScriptCB_SaveMetagameState`, `ScriptCB_SaveSPState`, `ScriptCB_SetAIDifficulty`, `ScriptCB_SetAutoAcquireControllers`, `ScriptCB_SetAutoAimOn`, `ScriptCB_SetCanSwitchSides`, `ScriptCB_SetControlMode`, `ScriptCB_SetControlScale`, `ScriptCB_SetDCMap`, `ScriptCB_SetDifficulty`, `ScriptCB_SetFirstPersonView`, `ScriptCB_SetFriendlyFire`, `ScriptCB_SetFunctionIdForAnalogId`, `ScriptCB_SetFunctionIdForButtonId`, `ScriptCB_SetHasSeenDNASEULA`, `ScriptCB_SetHeroesOn`, `ScriptCB_SetHistoricalRulesOn`, `ScriptCB_SetHorizontalSplitScreen`, `ScriptCB_SetIgnoreControllerRemoval`, `ScriptCB_SetJoystickEnabled`, `ScriptCB_SetLastBattleVictoryValid`, `ScriptCB_SetMemoryProfileMode`, `ScriptCB_SetMetaAllMapsOn`, `ScriptCB_SetMetagameRulesOn`, `ScriptCB_SetMetagameTeams`, `ScriptCB_SetMissionNames`, `ScriptCB_SetMouseMark`, `ScriptCB_SetMouseSensitivity`, `ScriptCB_SetPCBrightnessContrast`, `ScriptCB_SetPCVideoOptions`, `ScriptCB_SetPlayerSide`, `ScriptCB_SetProfileJoinIP`, `ScriptCB_SetProfileNotDirty`, `ScriptCB_SetQuitPlayer`, `ScriptCB_SetResolution`, `ScriptCB_SetRumbleOn`, `ScriptCB_SetSplitscreen`, `ScriptCB_SetSPProgress`, `ScriptCB_SetTeamNames`, `ScriptCB_SetTeamStatsSortMode`, `ScriptCB_SetupAutoNetIsLan`, `ScriptCB_SetupAutoNetMissions`, `ScriptCB_SetYAxisFlip`, `ScriptCB_ShouldCheckDNAS`, `ScriptCB_ShouldCheckPatch`, `ScriptCB_ShouldShowDemoPostscreen`, `ScriptCB_ShouldShowLegal`, `ScriptCB_ShowMultipageText`, `ScriptCB_SkipToPlayerList`, `ScriptCB_srand`, `ScriptCB_StartDeleteMetagame`, `ScriptCB_StartDeleteMetagameSplitScreen`, `ScriptCB_StartDeleteProfile`, `ScriptCB_StartInitialMemcardCheck`, `ScriptCB_StartLoadMetagame`, `ScriptCB_StartLoadMetagameSplitScreen`, `ScriptCB_StartLoadProfile`, `ScriptCB_StartNewMetagame`, `ScriptCB_StartPreOp`, `ScriptCB_StartSaveMetagame`, `ScriptCB_StartSaveMetagameSplitScreen`, `ScriptCB_StartSaveProfile`, `ScriptCB_SwapActiveProfileSlots`, `ScriptCB_TeamStatsGetTeam1`, `ScriptCB_TeamStatsGetTeamColor`, `ScriptCB_TeamStatsSetTitles`, `ScriptCB_TeamStatsValidatePos`, `ScriptCB_tounicode`, `ScriptCB_TrimLoginName`, `ScriptCB_UnbindController`, `ScriptCB_UnicodeStrCat`, `ScriptCB_UnlockableState`, `ScriptCB_UnlockUnlockable`, `ScriptCB_Unpause`, `ScriptCB_ununicode`, `ScriptCB_UpdateScreen`, `ScriptCB_usprintf`, `ScriptCB_ustrupper`, `ScriptCB_WasSplitscreen`, `SetDefeatMovie`, `SetVictoryMovie`

### Game: interface / HUD (IF) (124)

User-interface building blocks used by the shell and in-game screens.

`ScriptCB_AddIFContainer`, `ScriptCB_AddIFFlashyText`, `ScriptCB_AddIFImage`, `ScriptCB_AddIFMaskImage`, `ScriptCB_AddIFModel`, `ScriptCB_AddIFScreen`, `ScriptCB_AddIFText`, `ScriptCB_AreMoviePropertiesPlaying`, `ScriptCB_CancelLeaderBoardPlayerData`, `ScriptCB_CloseErrorBox`, `ScriptCB_CloseMovie`, `ScriptCB_ClosePopup`, `ScriptCB_DoConsoleCmd`, `ScriptCB_DownloadLeaderBoardData`, `ScriptCB_EnableCursor`, `ScriptCB_EndIFObj`, `ScriptCB_EndIFScreen`, `ScriptCB_GetConsoleCmds`, `ScriptCB_GetCurrentAspect`, `ScriptCB_GetErrorLevel`, `ScriptCB_GetFontHeight`, `ScriptCB_GetKeyBoardCmds`, `ScriptCB_GetLeaderBoardPlayerData`, `ScriptCB_GetSafeScreenInfo`, `ScriptCB_GetScreenInfo`, `ScriptCB_GetStringWidth`, `ScriptCB_GetTargetAspect`, `ScriptCB_IFFlashyText_SetBackground`, `ScriptCB_IFFlashyText_SetBackgroundRightJustify`, `ScriptCB_IFFlashyText_SetBackgroundSize`, `ScriptCB_IFFlashyText_SetTextColor`, `ScriptCB_IFFlashyText_Setup`, `ScriptCB_IFFlashyText_StartFlashiness`, `ScriptCB_IFImage_GetRect`, `ScriptCB_IFImage_GetTexCoords`, `ScriptCB_IFImage_SetRect`, `ScriptCB_IFImage_SetTexCoords`, `ScriptCB_IFImage_SetTexture`, `ScriptCB_IFMaskImage_GetMaskTexCoords`, `ScriptCB_IFMaskImage_SetMaskTexCoords`, `ScriptCB_IFMaskImage_SetMaskTexture`, `ScriptCB_IFModel_GetDepth`, `ScriptCB_IFModel_GetRotation`, `ScriptCB_IFModel_GetScale`, `ScriptCB_IFModel_GetTranslation`, `ScriptCB_IFModel_SetAnimation`, `ScriptCB_IFModel_SetDepth`, `ScriptCB_IFModel_SetLighting`, `ScriptCB_IFModel_SetModel`, `ScriptCB_IFModel_SetOmegaY`, `ScriptCB_IFModel_SetRotation`, `ScriptCB_IFModel_SetScale`, `ScriptCB_IFModel_SetTranslation`, `ScriptCB_IFObj_BringToFront`, `ScriptCB_IFObj_CreateHotSpot`, `ScriptCB_IFObj_Enable`, `ScriptCB_IFObj_GetAlpha`, `ScriptCB_IFObj_GetColor`, `ScriptCB_IFObj_GetCPointer`, `ScriptCB_IFObj_GetPos`, `ScriptCB_IFObj_GetPosition`, `ScriptCB_IFObj_GetVis`, `ScriptCB_IFObj_GetWidthHeight`, `ScriptCB_IFObj_GetZOrder`, `ScriptCB_IFObj_IsEnabled`, `ScriptCB_IFObj_IsGroup`, `ScriptCB_IFObj_MouseOver`, `ScriptCB_IFObj_RemoveHotSpot`, `ScriptCB_IFObj_SendToBack`, `ScriptCB_IFObj_SetAlpha`, `ScriptCB_IFObj_SetBasicRotation`, `ScriptCB_IFObj_SetColor`, `ScriptCB_IFObj_SetPos`, `ScriptCB_IFObj_SetPosition`, `ScriptCB_IFObj_SetRelativeRotation`, `ScriptCB_IFObj_SetRotation`, `ScriptCB_IFObj_SetScreenPosition`, `ScriptCB_IFObj_SetUseSafezone`, `ScriptCB_IFObj_SetVis`, `ScriptCB_IFObj_SetWidthHeight`, `ScriptCB_IFObj_SetZOrder`, `ScriptCB_IFObj_TestHotSpot`, `ScriptCB_IFText_GetDisplayRect`, `ScriptCB_IFText_GetIntercharacterSpacing`, `ScriptCB_IFText_GetLeading`, `ScriptCB_IFText_GetTextBox`, `ScriptCB_IFText_GetTextExtent`, `ScriptCB_IFText_GetTextScaleX`, `ScriptCB_IFText_GetTextScaleY`, `ScriptCB_IFText_SetFont`, `ScriptCB_IFText_SetIntercharacterSpacing`, `ScriptCB_IFText_SetJustify`, `ScriptCB_IFText_SetLeading`, `ScriptCB_IFText_SetString`, `ScriptCB_IFText_SetTextBox`, `ScriptCB_IFText_SetTextBreak`, `ScriptCB_IFText_SetTextPosition`, `ScriptCB_IFText_SetTextScale`, `ScriptCB_IFText_SetTextStyle`, `ScriptCB_IFText_SetUString`, `ScriptCB_IsErrorBoxOpen`, `ScriptCB_IsFileExist`, `ScriptCB_IsMoviePlaying`, `ScriptCB_IsPAL`, `ScriptCB_IsPopupOpen`, `ScriptCB_IsPropertyPlayingNow`, `ScriptCB_LeaderBoardDownloadDone`, `ScriptCB_OpenErrorBox`, `ScriptCB_OpenMovie`, `ScriptCB_OpenPopup`, `ScriptCB_PlayMovie`, `ScriptCB_PopScreen`, `ScriptCB_PushScreen`, `ScriptCB_ResetControl`, `ScriptCB_ResetLeaderBoardPlayerData`, `ScriptCB_SaveCalibration`, `ScriptCB_SetBinding`, `ScriptCB_SetIFScreen`, `ScriptCB_SetIFScreenViewport`, `ScriptCB_SetIgnoreInputs`, `ScriptCB_SetMovieAudioBus`, `ScriptCB_SetSunlight`, `ScriptCB_StopMovie`, `ScriptCB_UpdateCalibration`

### Game: mission setup (55)

Used by mission scripts (`ScriptInit`, `ScriptPostLoad`) to load levels, define teams and units.

`ActivateBonus`, `AddBleedThreshold`, `AddCameraShot`, `AddDeathRegion`, `AddMissionObjective`, `AddUnitClass`, `AddWalkerType`, `ClearWalkers`, `ReadDataFile`, `ReadDataFileInGame`, `ScriptCB_PlayerSuicide`, `SetAIFormationRadius`, `SetAIVehicleNotifyRadius`, `SetAllowBlindJetJumps`, `SetAttackerSnipeRange`, `SetBirdFlockMinHeight`, `SetBirdType`, `SetCameraPosition`, `SetCameraRotation`, `SetCarrierClass`, `SetDefenderSnipeRange`, `SetDenseEnvironment`, `SetEnemyTeamDifficulty`, `SetEnemyTeamDifficultyEasy`, `SetEnemyTeamDifficultyHard`, `SetEnemyTeamDifficultyMedium`, `SetFishType`, `SetHeroClass`, `SetHistorical`, `SetLevelModelMem`, `SetMaxFlyHeight`, `SetMaxPlayerFlyHeight`, `SetMemoryPoolSize`, `SetMinFlyHeight`, `SetMinPlayerFlyHeight`, `SetModelMemory`, `SetNumBirdTypes`, `SetNumFishTypes`, `SetPlayerTeamDifficulty`, `SetPlayerTeamDifficultyEasy`, `SetPlayerTeamDifficultyHard`, `SetPlayerTeamDifficultyMedium`, `SetReinforcementCount`, `SetSpawnDelay`, `SetState`, `SetStationaryWaitTime`, `SetStayInTurrets`, `SetTeamAggressiveness`, `SetTeamAsEnemy`, `SetTeamAsFriend`, `SetTeamAsNeutral`, `SetTeamIcon`, `SetTeamName`, `SetUnitCount`, `SetUrbanEnvironment`

### Game: network / multiplayer (127)

`ScriptCB_AllowSkipDNAS`, `ScriptCB_ApplyFilters`, `ScriptCB_AutoNetJoin`, `ScriptCB_BeginDSSessionList`, `ScriptCB_BeginFriends`, `ScriptCB_BeginJoin`, `ScriptCB_BeginJoinIP`, `ScriptCB_BeginJoinSpecial`, `ScriptCB_BeginLeave`, `ScriptCB_BeginLobby`, `ScriptCB_BeginMPMetagame`, `ScriptCB_BeginQuickmatch`, `ScriptCB_BeginSessionList`, `ScriptCB_CancelDSSessionList`, `ScriptCB_CancelFriends`, `ScriptCB_CancelJoin`, `ScriptCB_CancelLeave`, `ScriptCB_CancelLobby`, `ScriptCB_CancelLogin`, `ScriptCB_CancelQuickmatch`, `ScriptCB_CancelSessionList`, `ScriptCB_CanClientLeaveStats`, `ScriptCB_CanSupportMaxPlayers`, `ScriptCB_CheckForPatch`, `ScriptCB_ClearError`, `ScriptCB_ClearPrevSessionId`, `ScriptCB_CloseNetShell`, `ScriptCB_DoFriendAction`, `ScriptCB_DownloadJournals`, `ScriptCB_EnableJournal`, `ScriptCB_EnablePlayback`, `ScriptCB_EndAutoNet`, `ScriptCB_GetAmHost`, `ScriptCB_GetAutoAssignTeams`, `ScriptCB_GetAutoNetMode`, `ScriptCB_GetCmdlineLogin`, `ScriptCB_GetConnectType`, `ScriptCB_GetDSSessionList`, `ScriptCB_GetError`, `ScriptCB_GetExtraSessionInfo`, `ScriptCB_GetFriendActions`, `ScriptCB_GetFriendListIcon`, `ScriptCB_GetFriendStateStr`, `ScriptCB_GetGameName`, `ScriptCB_GetGSProfileInfo`, `ScriptCB_GetIPAddr`, `ScriptCB_GetLatestError`, `ScriptCB_GetLobbyPlayerCount`, `ScriptCB_GetLobbyPlayerFlags`, `ScriptCB_GetLobbyPlayerlist`, `ScriptCB_GetLoginName`, `ScriptCB_GetNetGameDefaults`, `ScriptCB_GetOnlineOpts`, `ScriptCB_GetOnlineService`, `ScriptCB_GetSessionList`, `ScriptCB_GetSessionListPercent`, `ScriptCB_GetSessionSortMode`, `ScriptCB_GetSkipToNTGUIProfileName`, `ScriptCB_GetSortOrder`, `ScriptCB_HasServerLaunched`, `ScriptCB_InMultiplayer`, `ScriptCB_InNetGame`, `ScriptCB_InNetSession`, `ScriptCB_IsAutoNet`, `ScriptCB_IsBadNetworkConnection`, `ScriptCB_IsBootInvitePending`, `ScriptCB_IsCmdlineJoinPending`, `ScriptCB_IsDedicated`, `ScriptCB_IsInShell`, `ScriptCB_IsJoinDone`, `ScriptCB_IsLeaveDone`, `ScriptCB_IsLoggedIn`, `ScriptCB_IsLoginDone`, `ScriptCB_IsNetCableIn`, `ScriptCB_IsNetHWPresent`, `ScriptCB_IsNetworkOn`, `ScriptCB_IsQuickmatchDone`, `ScriptCB_IsSessionReady`, `ScriptCB_IsSpecialJoinPending`, `ScriptCB_LastSignInError`, `ScriptCB_LaunchDSSessionList`, `ScriptCB_LaunchJoin`, `ScriptCB_LaunchLeave`, `ScriptCB_LaunchLobby`, `ScriptCB_LaunchQuickmatch`, `ScriptCB_LaunchSessionList`, `ScriptCB_LobbyAction`, `ScriptCB_NetWasClient`, `ScriptCB_NetWasDedicated`, `ScriptCB_NetWasDedicatedQuit`, `ScriptCB_NetWasHost`, `ScriptCB_NextHost`, `ScriptCB_OpenNetShell`, `ScriptCB_PauseSessionList`, `ScriptCB_PreviousHost`, `ScriptCB_ResetSkipToNTGUI`, `ScriptCB_SearchStatsRank`, `ScriptCB_SetAmHost`, `ScriptCB_SetConnectType`, `ScriptCB_SetDedicated`, `ScriptCB_SetGameName`, `ScriptCB_SetGSProfileInfo`, `ScriptCB_SetHostLimit`, `ScriptCB_SetInNetGame`, `ScriptCB_SetNetGameDefaults`, `ScriptCB_SetNetLoginName`, `ScriptCB_SetNoticeNoCable`, `ScriptCB_SetNumBots`, `ScriptCB_SetOnlineOpts`, `ScriptCB_SetSessionSortMode`, `ScriptCB_SetSortOrder`, `ScriptCB_SetVoiceLocalEchoEnable`, `ScriptCB_SkipToNTGUI`, `ScriptCB_StartLogin`, `ScriptCB_StartLoginDedicatedServer`, `ScriptCB_TrackLoginErrors`, `ScriptCB_UpdateDSSessionList`, `ScriptCB_UpdateFriends`, `ScriptCB_UpdateJoin`, `ScriptCB_UpdateLeave`, `ScriptCB_UpdateLobby`, `ScriptCB_UpdateMPMetagame`, `ScriptCB_UpdateQuickmatch`, `ScriptCB_UpdateSessionList`, `ScriptCB_UploadJournals`, `ScriptCB_VoteKick`, `ScriptCB_VoteOrNominate`

### Game: sound and music (45)

`AudioStreamAppendSegments`, `AudioStreamComplete`, `CloseAudioStream`, `OpenAudioStream`, `PlayAudioStream`, `PlayAudioStreamUsingProperties`, `ScaleSoundParameter`, `ScriptCB_EffectsEnabled`, `ScriptCB_GetBassManagement`, `ScriptCB_GetEAXVersion`, `ScriptCB_GetMixConfig`, `ScriptCB_GetMixConfigChanged`, `ScriptCB_GetOutputMode`, `ScriptCB_GetVoiceEnable`, `ScriptCB_GetVolumes`, `ScriptCB_HWSupport`, `ScriptCB_IsShellMusicPlaying`, `ScriptCB_NextMixConfig`, `ScriptCB_NextOutputMode`, `ScriptCB_PlayAuditionEffect`, `ScriptCB_PreviousMixConfig`, `ScriptCB_PreviousOutputMode`, `ScriptCB_SetBassManagement`, `ScriptCB_SetBleedingRepeatTime`, `ScriptCB_SetShellMusic`, `ScriptCB_SetShellMusicInterval`, `ScriptCB_SetVolumes`, `ScriptCB_ShellPlayDelayedStream`, `ScriptCB_SndBusFade`, `ScriptCB_SndPlaySound`, `ScriptCB_SoundDisable`, `ScriptCB_SoundEnable`, `ScriptCB_ToggleEffects`, `ScriptCB_VoiceEnable`, `SetAmbientMusic`, `SetAttackingTeam`, `SetBleedingVoiceOver`, `SetDefeatMusic`, `SetLowReinforcementsVoiceOver`, `SetOutOfBoundsVoiceOver`, `SetPlanetaryBonusVoiceOver`, `SetReservesVO`, `SetSoundEffect`, `SetVictoryMusic`, `StopAudioStream`

### Game: other (1)

Registered individually.

`AddDownloadableContent`

### Added by SWBFE (5)

Provided by `SWBFE.dll` (`Hook/src/LuaHooks.cpp`).

`SWBFE_Exec`, `SWBFE_GetTime`, `SWBFE_GetVersion`, `SWBFE_IsKeyDown`, `SWBFE_Log`

## Engine debug console

The engine still contains its developer command console. Run commands from the SWBFE console with a leading `/`, or from Lua with `SWBFE_Exec("...")`. Output appears as `[engine] ...`.

| Command | Effect |
|---|---|
| `/debugmenu` | list the debug menu commands |
| `/debugmenu.invincible` | toggle invincibility |
| `/debugmenu.unlimitedammo` | toggle unlimited ammo |
| `/debugmenu.framerate` | toggle the frame-rate display |
| `/debugmenu.rendercollision` | toggle collision rendering |
| `/debugmenu.ToggleHolos` | toggle holograms |
| `/debugmenu.skipplayer` | skip player |

Typing a directory name lists its commands. The game's own `ScriptCB_DoConsoleCmd("invincible")` runs `debugmenu.invincible` too, but refuses while `[0x9789DB]` (likely an online-session flag) is set.
