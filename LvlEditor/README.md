# LvlEditor

A standalone 3D map viewer for **Star Wars Battlefront (2004, PC)** maps. Open a map `.lvl` and fly through
the world the way it is stored in the munged data: terrain, water, sky domes and every placed object with
its model, plus the parts of a map you never see in game. No gameplay, physics or AI runs; nothing is
written back to the files.

It lives in `SWBFEnhancement.sln` as the `LvlEditor` project and reuses the `.lvl` parser of LvlViewer
(`..\LvlViewer\src`). Rendering is plain Direct3D 9 (fixed function, no D3DX), so it runs on anything that
runs the game.

## Opening a map

*File > Open map .lvl* (Ctrl+O), drag & drop, or `LvlEditor.exe path\to\map.lvl`. Map files are in
`GameData\Data\_LVL_PC\<planet>\`, for example `GEO\geo1.lvl`, `NAB\nab2.lvl`, `HOT\hot1.lvl`, `END\end1.lvl`.

Objects that a map places but does not define come from other files. LvlEditor loads them automatically
when it finds them next to the map (Options menu):

| File | Provides |
|---|---|
| `Common\ENG\common.lvl` | `com_*` classes: command posts, health/ammo droids, vehicle spawns ... |
| `SIDE\rep.lvl`, `cis.lvl`, `imp.lvl`, `all.lvl` ... | `rep_*` / `cis_*` / ... classes (e.g. `rep_bldg_forwardcenter` on Geonosis) |

Anything else: *File > Add resource .lvl* (Ctrl+Shift+O) or drop the file onto a loaded map.
*Help > Load report* lists what was loaded and every class or model that could not be found.

## What is drawn

| Layer | Toggle | Notes |
|---|---|---|
| Terrain | Ctrl+1 | patch geometry from `tern/PCHS`, up to 3 blended texture layers per patch, baked lighting (View > Terrain lighting), cut-outs (Hoth trenches) |
| Objects | Ctrl+2 | every `wrld/inst` with the model of its class (`GeometryName`, ClassParent chain followed); alpha-tested and transparent materials |
| Dummies | Ctrl+3 | instances whose class has no geometry (vehicle spawns, sound emitters, effect spots ...): coloured box + facing arrow |
| Water | Ctrl+4 | `tern/WATR` water cells at the water height |
| Sky | Ctrl+5 | sky dome models from the `sky_` config; clear colour = fog colour |
| Fog | F4 | linear fog from the sky config |
| Regions | Ctrl+6 | boxes / spheres / cylinders; capture regions yellow, control regions orange, death regions red |
| Barriers | Ctrl+7 | AI barriers (red fences) |
| AI hint nodes | Ctrl+8 | with type and facing |
| Paths | Ctrl+9 | spawn paths (points with facing) and other paths (polylines) |
| AI planning graph | Ctrl+0 | hubs (circles with radius) and their connections |
| Hardpoints | View menu | `hp_*` bones of models (weapon/attachment points); always shown for the selection |
| Labels, bounds, grid, wireframe, HUD | F2, View, View, F3, F6 | |

## Controls

| Input | Action |
|---|---|
| Right mouse (hold) + move | look around |
| W A S D | fly forward / left / back / right |
| Q / E (or Ctrl / Space) | down / up |
| Shift / Alt | 4x faster / slower |
| Mouse wheel, Page Up / Down | flying speed |
| Middle mouse (hold) | pan |
| Arrow keys | turn |
| Home / End | reset view / top-down overview |
| Left click | select the object under the cursor (properties in the list on the left) |
| Double click, F | fly to the selection |
| Esc | clear the selection |
| H | hide the help lines in the HUD |

The tree on the left lists every object grouped by class (`[dummy]` = no geometry, `[class not loaded]` = the
class lives in a file that is not loaded), plus regions, barriers, hint nodes, paths and planning hubs. Type in
the box above it to filter. The *Map* node shows terrain, water and sky settings, the loaded files and the load
report.

Settings (toggles, distances, panel width, last map) are kept in `LvlEditor.ini` next to the exe.

## Format notes

Terrain, water and world details that LvlEditor relies on are in `docs\LvlFormat.md`. In short: the world is
right-handed (y up); patches are 9 x 9 vertices in a 32 x 32 grid, row-major from (-size/2, -size/2 + one cell); the
vertex colour of a patch is baked light (rgb, drawn 2x) plus the weight of its second texture layer (alpha);
further layers have their own vertex/index buffers.

## Development tools (not part of the VS build)

* `tools\scenetest.cpp` - loads a map without a window and prints counts, terrain layers, placement checks
  and the load report.
* `tools\softrender.cpp` - CPU rasteriser that renders a map to a `.tga` (top-down or from a camera), used to
  check the scene without a GPU.

Both build with any C++17 compiler from the `SWBFEnhancement` folder, for example
`g++ -std=c++17 -O2 LvlEditor/tools/scenetest.cpp LvlEditor/src/World.cpp LvlViewer/src/{Lvl,Hash,Decode,Texture,Model,Sound,Lua4}.cpp`.

## Limits

* Viewer only: objects cannot be moved or saved yet.
* Terrain detail textures, bump maps, foliage (`FOLG`), decals and animated / scrolling materials are not drawn.
* Soldiers and vehicles only appear where a map places them as objects; spawns are shown as dummies.
