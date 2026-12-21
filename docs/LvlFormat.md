# .lvl file format notes (SWBF 2004, PC)

Worked out from the Steam release's `GameData\Data\_LVL_PC` files while writing LvlViewer.
Fields marked `?` are guesses. All values little-endian.

## Container

```
chunk  = id[4] size:u32 body[size] pad-to-4
ucfb   = root chunk; children are chunks
lvl_   = name_hash:u32 inner_size:u32 children...      (sub level, ReadDataFile("x.lvl;name"))
```

Names are hashed with FNV-1a 32 over lower-cased bytes (`h ^= byte | 0x20; h *= 0x01000193`, start `0x811c9dc5`).

Empty placeholder files are 8 bytes (`ucfb` with size 0). Some files end with less padding than the last
chunk needs (e.g. `SIDE\gun.lvl`).

## Textures `tex_`

```
NAME  string
INFO  count:u32 formats:u32[count]          (D3DFORMAT or FourCC)
FMT_  (one per format, best first)
  INFO  format:u32 width:u16 height:u16 depth:u16 mips:u16 type:u8 ?:u8 ?:u16   type 1=2D 2=cube 3=volume
  FACE  (6 for cube maps)
    LVL_  INFO mip:u32 size:u32 ; BODY raw surface data
```

Formats seen: DXT1, DXT3, 21 A8R8G8B8, 23 R5G6B5, 25 A1R5G5B5, 26 A4R4G4B4, 50 L8, 51 A8L8.

## Models `modl`

```
NAME, NODE (root node name), INFO (?:u32 segments:u32 ?:u32 vertex_aabb[6] visibility_aabb[6] ?:u32 vertices?:u32), SPHR (x y z r)
segm
  INFO   primitive:u32 (5 = triangle strip, 4 = list) vertices:u32 primitives:u32
  MTRL   flags:u32      RTYP render type string     TNAM slot:u32 texture string
  BNAM   bone the segment is attached to
  IBUF   count:u32 u16[count]
  VBUF   count:u32 stride:u32 flags:u32 data     (usually one compressed + one uncompressed copy)
  BMAP   count:u32 u8[count]    palette -> skeleton bone index
  SKIN   count:u32 type:u32 u8[count]   per-vertex palette index (segments with VDAT)
shdw     shadow volume (CSHD/GSHD)
```

Vertex flags: 0x2 position, 0x4 blend index, 0x20 normal, 0x40 tangents (24 bytes), 0x80 color, 0x200 uv,
0x1000/0x2000/0x4000/0x8000 compressed position/blend/normal/uv. Uncompressed order: position (12),
blend (4, palette index in byte 2), normal (12), tangents (24), color (4), uv (8).
Compressed positions are int16 lerped between the model's vertex AABB.

Vertices of skinned segments are in the space of their bone; bone world transform = chain of `skel` XFRMs.

## Skeleton `skel`

`INFO name + count:u32`, `NAME` / `PRNT` packed zero-terminated strings, `XFRM` 12 floats per bone
(3x3 rotation rows + translation, row-vector convention).

## ODF classes `entc` `ordc` `wpnc` `expc`

`BASE` (ClassLabel or ClassParent), `TYPE` (class name), `PROP` = `hash:u32 value-string`.

## World `wrld`

`NAME`, `TNAM` terrain, `SNAM` sky, `INFO regions:u32 instances:u32`.
`inst` / `regn` / `BARR` / `Hint`: `INFO` contains sub-chunks `TYPE`, `NAME`, `XFRM`, `SIZE`, `FLAG`; then `PROP` (hash + string).

## Config chunks `fx__` `sky_` `snd_` `mcfg` `bnd_` `load` `prp_` `lght`

`NAME` (hash or string), then `DATA` and `SCOP` (a `{ }` block belonging to the previous DATA):

```
DATA  hash:u32 count:u8 values:u32[count] tail
```

A value is a float, or (for strings) an offset from the start of `values` to `len:u32 chars\0`.

## Scripts `scr_`

`NAME`, `INFO` (u8), `BODY` = precompiled Lua 4.0 chunk (`\x1bLua` 0x40, little-endian, 4-byte float numbers).

## Localization `Locl`

`NAME` language, `BODY` = entries `key_hash:u32 size:u16 utf16 text\0 pad`, size includes the 6-byte header;
keys are the hashes of dotted paths such as `ifs.main.title`.

## Sound banks

Hashed ids instead of 4CCs: `SoundBankList` (0x5e262256) / `StreamList` (0x5bb97f21) -> `SampleBank` (0x9a644d15) or
`Stream` (0x5f6f6d65, which happens to read as "emo_") -> `Info` (0x0fb40705) + `Data` (0xd872e2a5).

`Info` is a list of `key:u32 value:u32` pairs keyed by hashes: `Name Format NumChannels NumSegments Size ...`,
then per sample `Sample` (no value) `ID Frequency Size SizeSamples Padding` `SampleEnd` (no value).
Sample data is stored back to back in `Data`, each followed by `Padding` bytes.
Format 2 = PCM 16-bit, 5 = Xbox ADPCM (36-byte blocks of 64 samples per channel).

## Other

* `gmod`: `INFO`, `LOD0`/`LOWD` = model name + u32.
* `coll`: `INFO` (vertices:u32, 3 counts, AABB), `POSI` vertices, `TREE` of `NODE`/`LEAF`.
* `prim`: `INFO model + count`, then per primitive `NAME`, `PRNT`, `XFRM`, `DATA type:u32 + 3 floats` (0 sphere r, 2 cylinder r h, 4 box half-extents).
* `PATH/path`: `INFO points:u32 ?:u16`, `PNTS` 7 floats per point (position + quaternion).
* `plan`: `INFO hubs:u16 arcs:u16`, `NODE` fixed-size hub records starting with name[16] + position + radius, `ARCS` 22-byte records name[16] from:u8 to:u8 flags:u32.
* `tern`: see below.

## Terrain `tern` (worked out for LvlEditor)

The world is right-handed, y up (checked against the `*_map` minimap textures: +x right, -z up).

```
INFO  grid_unit:f32 height_scale:f32 floor:f32 ceiling:f32 grid_size:u16 patch_cells:u16 ?:u16 layers:u16
LTEX  layer texture names, zero separated, index = layer number
SCAL  f32[16]  world units per texture repeat, per layer
AXIS  u8[16]   projection per layer: 0 XZ, 1 XY, 2 YZ, 3 ZX, 4 YX, 5 ZY (cliff layers use 1 / 5)
ROTN  f32[16]  texture rotation per layer (0 in all stock maps)
DTEX / DTLX    detail textures
HEXP HGT8 CUTS FOLG LUMI   (heights RLE / cut volumes / foliage map / light map - not needed to draw)
WATR  water, see below
PCHS
  COMN  IBUF   shared triangle strip for a full 9 x 9 patch
  PTCH  (grid_size / patch_cells)^2 patches, row-major: x fastest, first patch at x = -size/2, z = -size/2 + grid_unit (one cell offset in z, verified against object heights)
    INFO   n:u8 layer:u8[n] min_h:i16 max_h:i16 ?:u16      (heights * height_scale = world y)
    VBUF   compressed copy (flags 0x5122)
    VBUF   flags 0x122, 28 bytes: position (patch-local x/z 0..patch_cells*grid_unit, world y), normal,
           colour (rgb = baked light, drawn as 2x modulate; alpha = weight of layer[1] over layer[0])
    IBUF   only on patches cut by CUTS (Hoth trenches): own strip instead of COMN
    { VBUF flags 0x82, 16 bytes: position + colour (alpha = weight of layer[2+k]) ; IBUF strip }*
LOWR/PCHS  low-detail copy for distant terrain
```

### Water `WATR`

```
INFO  cells:u32 ?:u32 cell_size:f32 half_x:f32 half_z:f32 layers:u32     (64, 2, 32.0, 1024, 1024, 1)
LAYR  texture name\0, u32, height:f32, ... colour:u32, u8
WMAP  cells*cells/2 bytes, 4 bits per cell, high nibble = even x; bit 0 = water, bit 3 = cell has own geometry
CPAT/LPTC   INFO (bounds) IBUF (strip) VBUF (0x222: position, normal, uv = pos / cell_size)   clipped cells
```

Plain water cells are flat quads at the LAYR height.

## World objects

* `inst` -> class (`TYPE`) -> `GeometryName` (follow `BASE`/ClassParent); classes may live in `common.lvl`
  (`com_*`) or `SIDE\<side>.lvl`. `gmod` names resolve through `LOD0`.
* `regn` `SIZE` = half extents for boxes; sphere radius = x; cylinder radius = x, half height = y (?).
* `BARR` positions have y = 0 (2D); `SIZE` x/z are half extents. `FLAG` bits: soldier, small, medium, huge, flyer (?).
* `BARR` `XFRM` is stored mirrored in z: negate the position's z to get world space (verified on bes1, bes2, end1, geo1, nab2, tat2: only then do barriers line up with the props they surround). The matrix has determinant -1; its x axis already gives the heading, the z axis is flipped.
* AI data is 2D. On maps where the walkable surface is a model above the terrain (Bespin Platforms, bes1: terrain is the cloud layer at y 0), barriers, planning hubs and most hint nodes are stored at the terrain height (y 0 / -1 / 2.5) while paths and props are at about 100. LvlEditor shows them on the highest model surface above their x/z when a map's paths float more than 20 units above the terrain.
* `Hint` `TYPE` is a number as a string.
* `MTRL` flags (?): 2 hard-edged (alpha test), 4 transparent, 0x400 scrolling (holograms). Unlike SWBF2, 0x40 is not additive (opaque Bespin interiors use it) and 0x10 is not glow; 0x20000 marks reflection geometry (Naboo rotunda).

## Xbox .lvl files (_LVL_XBOX)

Same chunk tree as PC; these parts differ (checked on common, geo1, nab2, tat2, end1, REPGEO1r, Rep_snd):

* Folder layout: `common.lvl` sits directly in `_LVL_XBOX`; there is no `SIDE` folder. Each map folder has per-map side files `<side><map><variant>.lvl` (e.g. `GEO\REPGEO1r.lvl`). Map files also carry their own sound banks.
* `tex_`: no `FMT_`/`FACE`/`LVL_`. `INFO` (20 bytes) = width u16, height u16, depth u16, mips u16, type u32 (1 2D, 2 cube, 3 volume), Xbox D3DFORMAT u32, data size u32; one `BODY` holds every face's mip chain. Formats seen: 0x0C DXT1, 0x0E DXT2/3, 0x04 A4R4G4B4, 0x05 R5G6B5, 0x06 A8R8G8B8. Uncompressed formats below 0x10 are swizzled (Morton order, x bit first while both dimensions have bits left).
* `modl/INFO` is 64 bytes (PC 68): 2 u32 (PC 3) before the bounding box.
* Model `VBUF`: only the compressed buffer (flag 0x1000). Vertex = position 3 x i16 (no pad; scaled to the bounding box), [0x8: 2 weight bytes], [0x4: 3 bone index bytes], normal NORMPACKED3 (11:11:10 signed), [0x80: colour], UV 2 x i16 / 2048. Skinned vertices are in bind-pose model space (PC: in the space of one bone). PC compressed buffers use pos 4 x i16, normal as D3DCOLOR (x = R, y = G, z = B).
* Terrain `PTCH`: one VBUF flags 0x58a2, 16 bytes per vertex, 9x9 vertices drawn with the `COMN` strip; no extra-layer buffers. Vertex = x, y, z i16, normal NORMPACKED3, colour (rgb = light, a = weight of layer 0), weights of layers 1 and 2 (layer 3 = 255 - the others). x/z span the patch; y = (base + ((y + 32768) >> shift)) * heightScale where `PTCH/INFO` = layer count, layer ids, i16 base, i16 ?, u8 shift, u8 (same as PC).
* Sound banks: format 4 = Xbox ADPCM; the header has a `SampleInfo` marker (0x8ebf7143) without a value before the first sample and is zero-padded at the end. Top-level `SoundBankList` id 0x5e262256 looks like the text id `V"&^`.
