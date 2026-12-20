# LvlViewer

A standalone Windows viewer for the munged `.lvl` files of **Star Wars Battlefront (2004, PC)**.
It is a separate program from the launcher/hook (it never touches the game process) and lives in the
`SWBFEnhancement` solution as the `LvlViewer` project.

## What it shows

Open a file (Ctrl+O, drag & drop onto the window, or pass the path on the command line). The left side is
the chunk tree; the right side has four tabs for the selected chunk:

| Tab | Content |
|---|---|
| Properties | id, path, file offset, size, plus decoded fields for the chunk type |
| Details | long-form decode: reconstructed ODF, effect/sky/sound configs, Lua disassembly, tables |
| Hex | hex dump of the chunk (first 64 KB) |
| Preview | texture image, shaded/wireframe model, or a sound bank player |

Decoded chunk types:

| Chunk | Decoded as |
|---|---|
| `ucfb`, `lvl_` | file / sub-level summary: counts and sizes per type, names of everything inside; `lvl_` name hash resolved (`ReadDataFile("file.lvl;name")`) |
| `tex_` | formats (DXT1/3/5, A8R8G8B8, X8R8G8B8, R5G6B5, A1R5G5B5, A4R4G4B4, L8, A8L8, A4L4, A8, V8U8 ...), size, mips, cube maps; preview of any mip (select a `LVL_` chunk); export TGA / DDS |
| `modl` | segments, primitive type, vertex/index counts, vertex formats, materials, render types, textures, bones, bounds; 3D preview (skinned soldiers are posed with their skeleton); export OBJ |
| `skel` | bone table with parents and local positions |
| `entc` `ordc` `wpnc` `expc` | the class as ODF text: base class + every property, names resolved from hashes |
| `wrld` | terrain/sky names, every object instance with class and position, classes used, regions |
| `inst` `regn` `BARR` `Hint` | class, name, position, rotation, size, flags and instance properties |
| `scr_` | Lua 4.0 bytecode: functions defined, game functions called, full disassembly with constants; export `.luac` |
| `Locl` | every localized string with its key (keys resolved where the stock scripts reference them) |
| `fx__` `sky_` `snd_` `mcfg` `bnd_` `load` `prp_` `lght` | config files reconstructed as text (`Name(values...)` with `{ }` scopes) |
| sound banks (hashed chunk ids) | format (PCM16 / Xbox ADPCM), channels, every sample with rate, size and length; play and export `.wav` |
| `coll`, `prim` | collision mesh stats and bounds; collision primitives (sphere, cylinder, box) with sizes and positions |
| `gmod`, `PATH`/`path`, `plan`, `tern`, `font`, `SHDR`, `zaf_`/`zaa_` | LOD groups, paths with points, AI hub/connection graph, terrain settings and textures, font glyphs, shaders, animation banks |

Search: type in the box above the tree and press Enter / F3 to jump to the next chunk whose label contains
the text (names, types, property values ...).

## Hashed names

The engine stores most names as FNV-1a hashes (lower-cased bytes). LvlViewer resolves them from

1. a built-in list (`src/HashNames.inc`, about 1,700 names gathered from the stock game files),
2. every string found in the opened file (class names, model names, Lua string constants),
3. `LvlViewer_hashes.txt` next to `LvlViewer.exe`, or any text file loaded with *File > Load hash names*
   (one name per line, `#` starts a comment).

Unresolved hashes are shown as `0x1234abcd`. If you know a name, add it to `LvlViewer_hashes.txt`.

## Building

It is part of `SWBFEnhancement.sln`:

1. Open `SWBFEnhancement.sln` in Visual Studio 2022.
2. Pick **Release | x86**, right-click **LvlViewer** > *Build* (or build the whole solution).
3. The exe is written to `bin\Release\LvlViewer.exe`. It has no dependencies; copy it anywhere.

If your solution file on disk differs from the one shipped here, use *File > Add > Existing Project...* and pick
`LvlViewer\LvlViewer.vcxproj` instead of replacing the `.sln`.

Command-line companion (optional, same parser): `tools/lvldump.cpp`. From a *Developer Command Prompt*:

```
cl /std:c++17 /EHsc /O2 /utf-8 /DNOMINMAX tools\lvldump.cpp src\Lvl.cpp src\Hash.cpp src\Decode.cpp src\Texture.cpp src\Lua4.cpp src\Model.cpp src\Sound.cpp
lvldump file.lvl        (tree)      lvldump -d file.lvl   (tree + all metadata)
lvldump -x file.lvl     (self test: decode every texture/model/script/sound)
lvldump -u file.lvl ... (list hashes that are still unknown)
```

MinGW also works: `i686-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static src/*.cpp -lcomctl32 -lcomdlg32 -lwinmm -lshell32 -lole32 -luuid -o LvlViewer.exe`
(add `windres -DLVLVIEWER_EMBED_MANIFEST LvlViewer.rc` output for themed controls).

## Source layout

```
src/Lvl.*       chunk tree reader (ucfb, lvl_ sub-levels, hashed sound chunks)
src/Hash.*      FNV-1a hashing and the reverse dictionary (+ HashNames.inc)
src/Decode.*    labels, properties and text for every chunk type; texture helpers
src/Texture.*   D3D9 surface decoding (DXT1-5 and uncompressed formats), TGA/DDS writers
src/Model.cpp   mesh extraction (bone-space and skinned vertices), OBJ export
src/Sound.cpp   sound bank headers, Xbox ADPCM decoder, WAV writer
src/Lua4.*      Lua 4.0 bytecode parser and disassembler
src/main.cpp    Win32 user interface
tools/lvldump.cpp  command-line dump / self test
```

The format notes this is based on are in `docs/LvlFormat.md`.
