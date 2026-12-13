# Free camera

The game ships with a developer free camera (class `FreeCamera`). On PC it was only half usable: it could not move up or down, and toggling it could leave the game frozen or stuck. SWBF Enhancement fixes both problems.

> Status: the F1 menu entries work in game. The up/down and speed keys and the fixed F9 toggle still need confirming in game.

## Quick start

1. Start a match.
2. Press **F9** (or open the **F1** menu and choose *Toggle free camera*).
3. Fly around: mouse to look, the normal movement keys to move, **Space / Ctrl** to go up and down.
4. Press **F9** again to return to your soldier.

Toggle the free camera only during normal play. Don't use the pause menu's *Free Cam* button or `ScriptCB_Freecamera()` (see [Known problems](#known-problems)).

## Controls

| Action | Default key | `SWBFE.ini` setting |
|---|---|---|
| Toggle free camera | F9 | `FreeCamToggleKey` |
| Move up | Space | `FreeCamUpKey` |
| Move down | Ctrl | `FreeCamDownKey` |
| Faster movement (×1.25 per tap) | Page Up | `FreeCamFasterKey` |
| Slower movement (×0.8 per tap) | Page Down | `FreeCamSlowerKey` |
| Faster turning (×1.25 per tap) | Home | `FreeCamTurnFasterKey` |
| Slower turning (×0.8 per tap) | End | `FreeCamTurnSlowerKey` |
| Look / move forward, back, sideways | Mouse / movement keys | game's own controls |

The speed keys take effect when you **release** them, so each tap counts once.

The settings go in the `[Hook]` section of `SWBFE.ini`. A key can be written by name, such as `F9`, `Space`, `Ctrl`, `Shift`, `Alt`, `PageUp`, `PageDown`, `Home`, `End`, `Insert`, `Delete`, `Tab`, `A`–`Z` or `0`–`9`. It can also be a virtual-key code (`0x78`). Write `0` or `None` to turn a key off. `FreeCamKeys=0` turns off all the extra free camera keys.

```ini
[Hook]
FreeCamKeys=1
FreeCamToggleKey=F9
FreeCamUpKey=Space
FreeCamDownKey=Ctrl
FreeCamFasterKey=PageUp
FreeCamSlowerKey=PageDown
FreeCamTurnFasterKey=Home
FreeCamTurnSlowerKey=End
```

## Engine commands

These leftover developer commands still work. Type them in the SWBFE console with a leading `/`, or run them from Lua with `SWBFE_Exec("...")`. The first three are toggles, and the F1 menu has entries for them.

| Command | Effect |
|---|---|
| `/FreeCameraQuakeMode` | "Fly where you look": forward follows the camera's pitch, so you can climb by looking up. |
| `/FreeCameraInvertAxis` | Invert mouse Y for the free camera. |
| `/FreeCameraStop` | Freeze the free camera in place (run it again to unfreeze). |
| `/fov <degrees>` | Set the field of view, e.g. `/fov 90`. |
| `/freecamlight` | Toggle a light attached to the free camera. |
| `/nearplane`, `/aspectratio`, `/setviewrange` | Other camera settings (run without arguments to print the current value). |

## Lua

| Function | Description |
|---|---|
| `SWBFE_ToggleFreeCam()` | Switches the free camera on or off for player 1, changing the view and the controls together. Returns `1`, or `nil` when no match is running. Use this instead of `ScriptCB_Freecamera()`. |
| `ScriptCB_Freecamera()` | The game's own toggle. Only safe to call while the pause menu is open (see below). |

Example menu entry:

```lua
tinsert(SWBFE_Menu, { "Free cam + quake mode", function()
    SWBFE_ToggleFreeCam()
    SWBFE_Exec("FreeCameraQuakeMode")
end })
```

## Known problems

* **Pause menu "Free Cam" button.** This turns the camera on while the game is paused. It removes the pause menu's controls but never resumes the game, so the world stays frozen and Esc stops working. Press F9 twice to get back to a normal state, or use `ScriptCB_Unpause()` (untested).
* **`ScriptCB_Freecamera()` during play.** This switches the controls but not the view, which leaves them out of step. For example, you can stay in the free camera while the mouse turns the soldier's minimap. Press F9 once to line them up again.
* **Leftover toggles.** `FreeCameraStop` and `FreeCameraQuakeMode` stay on until you run them again, even after leaving the free camera.
* **Split screen and multiplayer.** Only player 1 is handled. The game itself refuses the toggle in some modes; when it does, F9 does nothing.

## How it works (for modders)

All addresses are RVAs in the Steam `Battlefront.exe` (see `Hook/src/Game.h`, code in `Hook/src/FreeCam.cpp`).

* **Free camera input.** `FreeCamera` reads six extra "button held" values from the controller input block: up `+0xB0`, down `+0xB4`, move faster/slower `+0xC0/+0xC8`, turn faster/slower `+0xC4/+0xCC`. The PC keyboard mapping never fills them. SWBFE hooks the six getters, which only `FreeCamera` uses, and adds the keys above. The getters are at 0x13E550, 0x13E4B0, 0x13E4D0, 0x13E4F0, 0x13E510 and 0x13E530.
* **Two halves of the toggle.** The free camera has two parts:
  - *Controls:* `PlayerController[0] + 0x19`. The controller array is at [0x47A6FC]. Switching this disables or re-enables the soldier, HUD and minimap input.
  - *View:* `SetFreeCameraView(bool)` at 0x142D90. It switches viewport 0 of the camera manager (at [0x4A1F80]) between the follow camera and the free camera, and stores its state in byte 0x4E6D5B.

  The stock toggle behind `ScriptCB_Freecamera` (0x1708C0) always flips the controls but only calls `SetFreeCameraView` while the pause menu is open. `FreeCam::Toggle()` first sets the controls with `ScriptCB_Freecamera()` if needed, then calls `SetFreeCameraView` with the same state.
* **Engine command flags.** QuakeMode is the byte at 0x4E6C60, InvertAxis 0x4E6C61 and Stop 0x4E6C62.
