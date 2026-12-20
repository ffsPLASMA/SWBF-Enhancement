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
* `tern`: `INFO grid_unit height_scale floor ceiling size:u16 ...`, `LTEX` layer textures, `DTEX` detail textures, `PCHS` patches.
