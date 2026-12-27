# The files the viewer makes

At the first start the viewer reads your copy of the game and writes two kinds of files of its own to `%LOCALAPPDATA%\DW2 Asset Viewer`.
Everything is little endian. `str` is a `u16` length and that many bytes of UTF-8. Colours of corners: 128 = 1.0.

The game measures in units of its own, with y pointing down. The viewer's space has y up, and 1 unit is 100 of the game's:
`(x, -y, -z) / 100`.

## `stages/1.stage` to `8.stage`

Written by `stagefile.h`, read by `stage.h`.

| | |
| --- | --- |
| Head | `"DW2STAGE"`, `u32` version (1), number of textures, batches, vertices, sky textures |
| Light and air | `f32` fog near, fog far, fog colour [3], sky colour [3], sky brightness [3] |
| Name | `char[64]` |
| Textures | `u32` width, height, wrap u, wrap v (0 repeat, 1 clamp), then RGBA |
| Batches | `i32` texture, layer; `u32` first vertex, count; `f32` min [3], max [3], scroll u, scroll v (a frame, 60 a second), alpha |
| Vertices | `f32` x, y, z, u, v; `u8` colour [4] |
| Sky textures | Like the textures |

Layers: 0 solid, 1 see-through things, 2 to 4 water from below.

## `library.dat`

Written by `libraryfile.h`, read by `library.h`: every other model and picture, and the moves.

`"DW2ASSET"`, `u32` version (2), `u32` bytes of the index, the index, then the data. All offsets count from the start of the data. The index is
six lists, each with a `u32` count in front (the last line has none):

| | |
| --- | --- |
| Categories | `str` key, `str` name, `u32` the thing on its cover |
| Pictures | `u32` offset, width, height; `u8` wrap u, wrap v (1 clamp), colours (0 RGBA, 1 = 8 bit with palettes), see-through; `u32` palettes |
| Models | `u32` offset, bytes |
| Motion sets | `str` name, `u32` count, moves { `str` name, `u16` number, `u8` group, `u8` the horse's move + 1 (0: on foot), `u32` offset, bytes } |
| Things | `u8` category, `str` name, `str` about, `i32` model (-1: a picture), `i32` picture, `f32` hip, `i32` face set, `i32` colour sets, `i32` first colour, `u8` stand (1: a weapon, stood on its end; 2: a banner, looked at from behind), `u8` count, styles { `str` name, `u8` count, `i32` sets, `i32` weapon right, left } |
| At the end | `i32` model of the bow, `i32` of the horse, `i32` the horse's motion set, `i32` model of the arrow |

A model:

| | |
| --- | --- |
| Head | `u32` kind (0 fixed, 1 with bones), bones, batches, corners, indices, shapes; `f32` min [3], max [3] |
| Bones | `i32` parent, `f32` turn [3], move [3] |
| Batches | `i32` picture, palette row, layer (1: see-through parts); `u32` first, count; `f32` scroll u, scroll v, alpha |
| Corners, fixed | For every shape: `f32` place [3], uv [2], normal [3]; `u8` colour [4] |
| Corners, with bones | `f32` uv [2]; `u16` bone a, b; `f32` place a [4], place b [4] (multiplied by the weight, then the weight), normal a [3], b [3]; in the game's own space |
| Indices | `u32` |

A move is stored as the game has it: channels `{bone | axis << 8 | floats a key << 13 | keys << 18}`, and for each its keys
`{end frame, a, b, c, d}`, a curve `a s³ + b s² + c s + d`.

## Where the game keeps its files

`disc_files.txt` has the list. Almost everything is packed in `LINKDATA.BNS`, which has no table of contents: the places are in the game's
program, `SLUS_200.79`. The opening film's models are in `DATA/SCENE.SDF`. The names in the list are labels of the viewer, not the game's own.
