# SWBF Enhancement

A launcher plus hook DLL for the Steam release of **Star Wars Battlefront (Classic, 2004)**.
`SWBFELauncher.exe` starts `Battlefront.exe` suspended, injects `SWBFE.dll`, and resumes the game.
The DLL uses [MinHook](https://github.com/TsudaKageyu/minhook) (vendored in `external/minhook`, BSD-2) to hook the game.

## What it does today

| Area | Hook | Effect |
|---|---|---|
| Lua | `luaB_print` | `print()` from game/mod scripts is written to `SWBFE\swbfe.log` (retail build drops it) |
| Lua | `RegisterScriptCallbacks` | adds `SWBFE_Log`, `SWBFE_GetVersion`, `SWBFE_GetTime`, `SWBFE_IsKeyDown` to every Lua state and runs `SWBFE\scripts\*.lua` |
| Window | `user32!CreateWindowExA` | custom title, optional borderless window |
| D3D9 | `Direct3DCreate9` → `CreateDevice` → `EndScene` / `Present` / `Reset` | FPS in title; ready-made spot for an overlay such as Dear ImGui |
| Launcher | | passes extra game arguments from `SWBFE.ini` (`/win`, `/resolution W H`, `/nointro`, ...) |

## Building

1. Open `SWBFEnhancement.sln` in Visual Studio 2022 (workload "Desktop development with C++").
2. Pick **Release | x86** and build. Everything is 32-bit because the game is.
3. Output lands in `bin\Release\`: `SWBFELauncher.exe`, `SWBFE.dll`, `SWBFE.ini`, `SWBFE\scripts\`, `LvlViewer.exe`, `LvlEditor.exe`.

Optional: set the environment variable `SWBF_GAMEDATA` to the game's `GameData` folder
(e.g. `C:\Program Files (x86)\Steam\steamapps\common\Star Wars Battlefront (Classic 2004)\GameData`)
before starting Visual Studio, and every build copies the files there automatically.

## LvlViewer

`LvlViewer.exe` is a standalone browser for the game's `.lvl` files (chunk tree, texture/model/sound previews,
reconstructed ODF and effect files, Lua disassembly, exports to TGA/DDS/OBJ/WAV). See `LvlViewer/README.md`
and the format notes in `docs/LvlFormat.md`.

## LvlEditor

`LvlEditor.exe` is a standalone 3D map viewer: open a map `.lvl` (e.g. `Data\_LVL_PC\GEO\geo1.lvl`) and fly
around the terrain, water, sky and every placed object, with the invisible parts of a map drawn on top
(dummies such as vehicle spawns, control/capture regions, barriers, AI hint nodes, spawn paths, the AI
planning graph). No gameplay or AI runs. It shares the `.lvl` parser with LvlViewer. See `LvlEditor/README.md`.

## Running

Copy the build output into `GameData` (next to `Battlefront.exe`) and start `SWBFELauncher.exe`, **or**
keep it anywhere and set this as the game's Steam launch option:

```
"C:\path\to\SWBFELauncher.exe" %command%
```

Steam must be running. Logs go to `SWBFE\swbfe.log` next to the DLL.

## How the game was analysed (things to know when adding hooks)

* `Battlefront.exe` (SHA-256 `deca98fb…5b772`) is 32-bit, built with **ASLR**, so all addresses are RVAs (`Hook/src/Game.h`).
* It is wrapped in **SteamStub v3.1**: the `.text` section is AES-encrypted on disk and decrypted by the stub
  (`.bind` section) just before the real entry point (RVA `0x110E5`). The DLL therefore installs system-DLL hooks
  immediately but waits (`Game::WaitForUnpack`) until the game code matches known bytes before hooking game functions.
  To inspect the code in IDA/Ghidra, unpack a *copy* of the exe with [Steamless](https://github.com/atom0s/Steamless).
* Scripting is **Lua 4.0.1** with `float` numbers. The C API addresses used are in `Game.h`; every entry carries
  its first 8 bytes so a different game build is detected and game hooks are skipped instead of crashing.
* The game registers ~200 `ScriptCB_*` functions from a `{name, func}` table at RVA `0x4787B0`.

### Adding a hook

1. Find the function (in the Steamless-unpacked copy), note its RVA and first 8 bytes.
2. Add a `Game::Func` entry to `Game.h` (and to `kAllFuncs`).
3. Write a detour and call `CreateAndEnableHook(Game::Addr(...), &Detour, (void**)&original, "name")`
   from `Hooks::InstallLuaHooks` (or a new `Install...` function called after `WaitForUnpack`).

## Layout

```
SWBFEnhancement.sln
Launcher/        SWBFELauncher.exe  (CreateProcess suspended + LoadLibraryW injection)
LvlViewer/       LvlViewer.exe      (standalone .lvl browser; see LvlViewer/README.md)
LvlEditor/       LvlEditor.exe      (3D map viewer; see LvlEditor/README.md)
Hook/src/        SWBFE.dll          (MinHook detours, Lua bindings, D3D9 + window hooks)
external/minhook vendored MinHook sources
SWBFE.ini        settings for launcher and DLL
SWBFE/scripts/   example autorun Lua script
```

## Custom Lua Scripts
* Custom lua scripts can be loaded, either via lua console or putting the file in SWBFE/scripts folder.
* Please refer to the Lua 4.0 documentation!
* The folder also contains custom wrapper and helper functions.
* Check docs folder for more details!

## Debug Menu and Freecam

* Access Debug Menu ingame via F1 key (Arrow keys to navigate, enter key to toggle).
* Freecam can be toggled by either pause menu or Debug Menu or pressing F9 key.
* WASD to move around, space and ctrl to elevate up/down, pageUp and pageDown to increase/decrease speed.
* Check out docs folder for more information.

## Example
![Example of SWBFE](https://github.com/ffsPLASMA/SWBF-Enhancement/blob/6d22be51fdb47f1454630859c5966696b1bd0c3d/img/swbf-debug.png)