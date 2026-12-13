# Easter eggs and developer leftovers in Star Wars Battlefront (2004, Steam)

Found by analysing `Battlefront.exe` (decrypted copy) and the Lua scripts inside `shell.lvl`, `common.lvl` and `mission.lvl`. Nothing here needs game files to be changed.

## 1. "Jub Jub" profile (confirmed)

* **Where:** `Battlefront.exe`, function at `0x5F9E90` (RVA `0x1F9E90`).
* **How it works:** when the active profile changes, the game hashes the profile name with FNV-1a and compares it with `0xC6961FF7`, which is the hash of exactly `Jub Jub`. The check is case-sensitive, so it has to be a capital J, one space, capital J. The name never appears as text in the exe, which is why it was hard to find.
* **Effect:** sets a global flag (`0x8E0541`). Soldier setup code (`0x512100`, `0x516E15`) then loads the Jawa's data (`tat_inf_jawa` / `tat_inf_jawa_lowres`) and scales the soldiers' `bone_root` to 0.6, which gives the well-known tiny characters. It's skipped in one engine mode, probably online play (`0x467DB0`).
* This is the **only** hashed profile name in the exe. There are no other secret profile names.

## 2. Campaign "unlock all missions" button code (confirmed, previously undocumented as far as I know)

* **Where:** `shell.lvl` → script `ifs_sp_briefing` (the historical campaign mission briefing screen).
* **How it works:** the screen counts presses in `iCheatStage`:
  `Input_Misc` → `Input_Misc2` → `Input_Misc` → `Input_Misc2`.
  Any other input (up/down/left/right/accept/back) resets the counter. On the 4th correct press, `iProgress` is set to `iMaxMissions`, which unlocks every mission of that campaign in the list. It plays the accept sound.
* `Misc` and `Misc2` are the menu's two extra buttons. On a controller they are most likely the X/Y-style face buttons. I haven't confirmed which keyboard keys (if any) send them on PC.
* **SWBFE alternative:** on that screen, type in the console:
  ```lua
  ifs_sp_briefing.iProgress = ifs_sp_briefing.iMaxMissions; ifs_sp_briefing_fnUpdateScreen(ifs_sp_briefing)
  ```

## 3. The developers' Fake Console and Free Cam in the pause menu (confirmed)

* **Where:** `common.lvl` → `ifs_pausemenu` and `ifs_fakeconsole`.
* The pause menu has a **"Fake Console"** entry (a list of the engine's `debugmenu` commands) and a **"Free Cam"** entry. Both are hidden when the Lua global `gFinalBuild` (or `gDemoBuild`) is set.
* The engine sets `gFinalBuild = 1` from a single byte in the exe's data (`0x8776CC`, RVA `0x4776CC`).
* **SWBFE now clears that byte at start-up** (`DevMenus=1` in `SWBFE.ini`, on by default). Both entries come back in the pause menu. SWBFE also makes sure the engine console object exists before the Fake Console runs a command, because the retail game never creates it.
* The Fake Console's commands are invincibility, unlimited ammo, frame-rate display, collision rendering, hologram toggle and skip player.

## 4. Other developer leftovers

| What | Where | Notes |
|---|---|---|
| Hidden command-line options | exe | `/noai`, `/heroes`, `/bots`, `/tps`, `/firstperson`, `/nonames`, `/randomize`, `/sideselect`, `/spawn`, `/difficulty`, `/noaim`, `/noteamdamage`, `/gameslice`, `/fixedrate`, `/norender`, `/nowait`, `/nosound`, `/lan`, `/autonet`, `/playercount`, `/playerlimit`, `/gamename`, `/bandwidth`, `/latency`, `/loss`, `/record`, `/playback`, `/loadspam`, `/profile`, `/ShowAllSessions`, `/ShowAllServers`, `/logfinalscore`… Add them to `Arguments=` in `SWBFE.ini`. Many are debug/test switches, so their effect is not guaranteed. |
| Engine debug console | exe | The full "RedConsole" (command directories, help listing, "Unrecognized Command") is still compiled in but never created. SWBFE brings it back (`/debugmenu` in the SWBFE console). |
| Test message | exe `0x681530` | A console function prints "This is a test of the emergency broadcast system". |
| Unfinished localisation | exe | `FIXME--localize "game.mapdisplay.objectives"` and `FIXME: Localize game.tooltips.leaving_battlefield`. |
| Demo / E3 builds | Lua | The scripts still check `gDemoBuild`, `gDemoHost` and a lobby `bE3Mode` (trade-show build). |
| Developer e-mail check | `shell.lvl` → `ifs_mpgs_login` | The online login screen checks for `@pandemicstudios.com` addresses together with `gFinalBuild`. |
| Console platform code | Lua | Xbox Live (friends, voicemail, feedback screens) and PS2 code paths are still in the PC scripts. |

## Free camera on PC (notes)

- `ScriptCB_Freecamera()` toggles `FreeCamera` for player 1. Its up/down (`+0xB0/+0xB4`) and speed buttons
  (`+0xC0/+0xC4/+0xC8/+0xCC` in the controller input block) are only fed by console pads, so on PC the camera
  is stuck at one height. SWBFE hooks the six getters (RVAs 0x13E4B0..0x13E550) and adds keys:
  Space/Ctrl up/down, PageUp/PageDown move speed, Home/End turn speed (all in `SWBFE.ini`).
- Leftover engine commands (run with `/` in the SWBFE console or `SWBFE_Exec`):
  `FreeCameraQuakeMode` (fly in the direction you look), `FreeCameraInvertAxis`, `FreeCameraStop`
  (freeze the camera), `freecamlight`, `fov`, `aspectratio`, `nearplane`, `setviewrange`.
- The stock toggle (`ScriptCB_Freecamera()`, the pause menu button) switches the player's controls every
  time, but switches the *view* (`SetFreeCameraView`, RVA 0x142D90, camera manager at [0x8A1F80]) only while
  the pause menu is open. Used anywhere else, view and controls get out of step: stuck in the free camera
  while the soldier and minimap react to the mouse, or the reverse. From the pause menu it also pops the
  menu's input map without unpausing the game (frozen world, Esc dead).
  Use F9 / `SWBFE_ToggleFreeCam()`, which switches both together; it also repairs an out-of-step state.
