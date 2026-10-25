# Text definitions (AirStrike engine)

The object definitions (`objects\*.obj`), weapons (`weapons\*.wpn`), particle systems (`particles\*.ps`) and the level
list (`maps\levels.txt`) are text read by one tokenizer. In the archives they are the files stored encrypted
([apk.md](apk.md)). Code: `modules/airstrike/formats/ScriptReader.h` (tokenizer), `ObjectDefinitions.h`,
`LevelList.h`, `WeaponDefinitions.h`, `ParticleDefinitions.h`; tool: `hanatoka-airstrike objects <game folder> [name]`
and `hanatoka-airstrike defs <game folder>`.

Evidence: AirStrike 3D II's `SC_Open` (0x417570), `SC_GetToken` (0x4173a0), `SC_Error` (0x417370), `G_LoadObjects`
(0x413570), `G_ParseObject` (0x4125a0), `G_LoadLevelList` / `G_ParseLevel` (0x40d9f0 / 0x40d490), `G_LoadWeapons` /
`G_ParseWeapon` (0x415570 / 0x415410), `G_LoadParticles` / `G_ParseParticleSystem` (0x40e0d0 / 0x418c50),
`F_FindFirst` / `F_FindNext` (0x406780 / 0x4068e0), `G_FindObjectType` (0x411ba0)
([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)); AirStrike 3D's level parser (0x406340 in its January build).
Checked against all six installs: everything loads, Gulf Thunder's 956 objects as its own `game.log` reports, no
unknown keys (2026-10-19):

| Install | Levels | Objects | Weapons | Particle systems |
|---|---|---|---|---|
| AirStrike 3D (both installs) | 24 | 864 (1,734 in the second, patch archives) | 63 | 80 |
| AirStrike 3D II (both installs) | 20 | 1,533 | 71 | 109 |
| Gulf Thunder (both installs) | 26 | 956 | 88 | 126 |

The level counts include the two menu background maps (`intro1`, `intro2`; note `intro1` loads `maps\intro2.hsc` and
the other way round).

## Tokenizer

A file is read whole; the reader keeps a stack of up to 8 open files (path, text, line number from 1). Each token is
read with a flag saying whether it may come from a later line:

- **Whitespace** is any byte up to 0x20 **compared as signed**: bytes 0x80 and above count as whitespace too (outside
  quotes). Each `\n` counts a line.
- **Comments**: `//` or `;` to the end of the line.
- **Single-character tokens**: `,` `:` `*` `(` `)` `[` `]`.
- **Quoted strings**: `"…"`, no escapes; any byte but a line end; `""` is an empty token.
- **Words**: everything else up to whitespace or a single-character token. `{`, `}` and `"` are word characters, so a
  block brace needs whitespace around it.
- At most **63 characters** per token.
- With "may come from a later line": line ends and comments are skipped, and the end of the text returns "no token".
  Without it, a line end, a comment or the end of the text before the token is an error.

Errors (`'%s' Error (line %i): %s`, then the game quits; the message goes to the console, which a GUI program doesn't
show): `Line is incomplete`, `'"' expected`, `Token too large`, and the parsers' own.

Numbers are read with the C runtime's `atol` / `atof`: the leading number of the token, 0 if there is none.

## Object definitions

`G_LoadObjects` walks the folder `objects` (below) and parses every file in that order; each file holds blocks:

```
name {
	key value…
	…
}
```

- The name and `{` may be on different lines; a name at the very end of a file creates an object with the defaults.
- Up to **2,048** objects ("ParseObject: Too many objects in object files."); numbered from **1** in parse order.
- Errors: `'{' expected`, `Unexpected end of file` (inside a block).
- An unknown key is logged ("'name': Unknown object parameter 'key'.") and skipped; its values are then read as keys.
- Names are looked up exactly (case-sensitive); **the first object with a name wins**, later ones are never found
  (but still count toward 2,048).

Defaults: everything zero or empty, except the bounding-box scale (0.7 0.7 0.7) and the script (none).

| Key | Values | Value on a later line? | Effect |
|---|---|---|---|
| `type` | `TYPE_MODEL` 0, `TYPE_SPRITE` 1, `TYPE_MARK` 2, `TYPE_HSPRITE` 3, `TYPE_VSPRITE` 4 | no | any type but TYPE_MODEL also sets flag 0x1000 (point collision) |
| `model` | path | yes | the `MDL!` model |
| `skin` | path | yes | the texture |
| `envmap` | path | yes | environment map texture; sets render flag 0x20 |
| `blend` | `BLEND_ALPHA` 1, `BLEND_ADD` 2, `BLEND_FILTER` 3 | yes | |
| `envmode` | `ENV_GLITTER` 1, `ENV_CHROME` 2, `ENV_QUAD` 3 | yes | |
| `rflag` | `RF_NOLIGHTING` 0x1, `RF_NOCULLING` 0x2, `RF_NODEPTHTEST` 0x4, `RF_NODEPTHWRITE` 0x8, `RF_NODLIGHT` 0x200, `RF_BANNER` 0x10000 | yes | ORed into the render flags; one per line |
| `shadow` | `SHADOW_PROJECTED` 1, `_LOW` 2, `_HIGH` 3; `SHADOW_PLANAR_PROJECTED` 7, `_LOW` 8, `_HIGH` 9 | yes | `SHADOW_PLANAR`, `_LOW`, `_HIGH` are read as 7, 8, 9 |
| `light` | integer, 3 numbers | no | a dynamic point light while the object is drawn: radius, colour (R, G, B) ([../game/rendering.md](../game/rendering.md), Dynamic lights) |
| `light_dir` | integer, 3 numbers, 3 numbers, integer | no | as `light`, a spot: plus its direction in the object's axes (normalised on load) and its cone angle in degrees (none past half of it, full within 0.4 of it) |
| `sort` | `SORT_OPAQUE` 0, `SORT_TRANS` 2, `SORT_EFFECT` 3 | yes | |
| `player` / `enemy` / `item` / `civilian` | (none) | | the side: 1 / 2 / 3 / 5 |
| `health`, `damage`, `score` | integer | no | |
| `speed` | number | no | |
| `flag` | `FL_ONGROUND` 0x1, `FL_ONGROUND_NORMAL` 0x3, `FL_ONWATER` 0x4, `FL_ONWATER_NORMAL` 0xC, `FL_ONWATER_FLAT` 0x204, `FL_NODRAW` 0x10, `FL_TEMPORARY` 0x20, `FL_NONTARGET` 0x100, `FL_POINT_COLLISION` 0x1000 | yes | ORed into the flags; one per line |
| `touch` | `TOUCH_ENEMIES` 0x1, `TOUCH_PLAYER` 0x2, `TOUCH_CIVILIAN` 0x4, `TOUCH_ALL` 0xF | no | ORed; `TOUCH_ALL` replaces |
| `attach` | `[abs] [night] [id <name>]` (any order), object, tag | no | another object carried at a tag of the model; up to 64 (a 65th `attach` keyword is skipped alone, so its words become unknown keys) |
| `skid_mark` | 3 numbers, texture | no | tracks left on the ground: across (along the x axis), along (the y axis), width (also the texture's repeat along the track) ([../game/entities.md](../game/entities.md), Skid marks); no limit in the original (more than 8 would overrun its record) |
| `scale` | number | no | |
| `bbox_scale` | 3 numbers | no | |
| `frames` | 2 integers | no | a sprite's frame grid: columns, rows (frame 0 the top-left cell) |
| `min`, `max` | 4 numbers each | no | a sprite's rectangle and its texture's: x, y, u, v (v up); the box's x, y for the radius (docs/game/rendering.md, Sprites) |
| `script` | path | no | the compiled script (`RCSL`), loaded on parse |

Unknown constants after a known key (e.g. a misspelt `BLEND_` name) change nothing, silently.

## Level list

`maps\levels.txt`, one file (missing: "G_LoadLevelList: Couldn't open '\maps\levels.txt'", fatal). Blocks without a
name, in play order:

```
{
	name	"Mission 1: Tutorial"
	id	"mission1"
	map	"maps\level1_tutor.hsc"
	…
}
```

- Every value must be on its key's line; unknown keys are skipped **silently** (their values are then read as keys).
- At most 31 levels: the original takes a record before it knows whether a level follows, so its count always ends
  with one empty record, and 32 records is "Too many levels in level-list file.".
- The `id` field holds 16 bytes and sits right before `name`: an id of 16 characters or more would run into the name
  (none does).

| Key | Values | Default |
|---|---|---|
| `id`, `name`, `map`, `music`, `textures` | text | empty |
| `enableHelic` | integer | −1 |
| `hmin`, `hmax` | number | 0 |
| `sun` | 9 numbers: the sun's colour, its direction (normalised at load), the ambient colour ([terrain.md](terrain.md)) | 0 |
| `water` | texture, **shine texture (the sequels only)**, 2 numbers: the water height, then a value (to name) | none |
| `fog` | 5 numbers: colour, near, far; marks the level as fogged | none |
| `intermission` | 6 numbers; marks the level as an intermission (the menu backgrounds) | none |
| `night` | (none) | off |

**AirStrike 3D's `water` has one texture** (`water <texture> <height> <value>`); its parser is otherwise the same.
That is the one difference between the branches' parsers found so far (`EngineVersion` in the code); the terrain build
differs more ([terrain.md](terrain.md)).

## Weapons

Every file under `weapons` (the folder walk; none is fine), named blocks:

```
p_wpn_machinegun {
	missile	"mgun_proj"
	flash	"mgun_flash"
	speed	1600
}
```

- `missile` and `flash` name objects and are **resolved to object numbers at load** (`G_FindObjectType`: an unknown
  name logs "ERROR: Unknown object '%s'." and gives 0), so the objects load first. `speed` is a number.
- Every value on its key's line; unknown keys skipped silently; at most 256 weapons ("Too many weapons.").
- The name field holds 32 bytes (a longer name would run into `flash`; none is that long).

## Particle systems

Every file under `particles`, named blocks; the loader first counts the files to advance the loading bar by 20 % over
them. At most 256 ("Too many particle system descriptors."); unknown keys skipped silently. Unlike the other files,
**most values may continue on later lines**; only `texture`'s three values, `texture_set`'s first three and `damage`'s
four must be on the key's line.

| Key | Values | Notes |
|---|---|---|
| `texture` | path, columns, rows | the texture is loaded on parse; its frames in a grid |
| `texture_set` | count, columns, rows, then up to 8 paths | the paths may be on later lines; the count is kept as written |
| `blend_mode` | `BLEND_ALPHA` 1, `BLEND_ADD` 2, `BLEND_FILTER` 3 | |
| `coords` | `COORD_DECART` 0, `COORD_CILINDER` 1, `COORD_SPHERE` 2 | |
| `axis` | 3 numbers | normalised; default 0 0 1 |
| `rflag` | `RF_NOLIGHTING` 0x1, `RF_NOCULLING` 0x2, `RF_NODEPTHTEST` 0x4, `RF_NODEPTHWRITE` 0x8 | ORed |
| `damage` | `TOUCH_ENEMIES` 0x1 / `TOUCH_PLAYER` 0x2 / `TOUCH_CIVILIAN` 0x4, amount, 2 numbers | the amount truncated to an integer |
| `draw_mode` | `DRAW_VERT` 1, `DRAW_HORIZ` 2 | |
| `emit_mode` | `EMIT_ONCE` 1, `EMIT_DURATION` 2 | |
| `emit_time` | **integer** | read with atol: `0.5` is 0 |
| `emit_rate` | integer | |
| `life_time` | number | |
| `init_offset`, `init_velocity` | 6 numbers | |
| `init_size`, `init_angle` | 2 numbers | |
| `init_frame` | 2 integers | |
| `init_color` | 4 numbers | **each clamped to 0 … 1**; default alpha 1 |
| `anim_mode` | `ANIM_LINEAR` 1, `ANIM_NORMAL` 2, `ANIM_LOOP` 3 | |
| `anim_speed` | integer | |
| `accel` | 3 numbers | |
| `fade_mode` | `FADE_LINEAR` 1, `FADE_EXP` 2 | |
| `fade_factor` | number | default 1 |
| `size`, `spin` | number | |
| `color` | 4 numbers | not clamped |

## Folder walk

`F_FindFirst(folder, extension)` / `F_FindNext`, as `FileSystem::list` does it:

1. Every archive entry whose path **starts with** the folder name (a plain prefix: `objects` would also match
   `objectsx\…`), archives in search order, entries in directory order. There is **no extension check** here, and an
   entry present in several archives is returned **once per archive**.
2. Only when no archive has any match: the loose files `data\<folder>\*.<extension>` (not in subfolders), in the file
   system's order (name order on NTFS).

Each path is then opened with `F_FOpen`, which prefers a loose copy. In practice:

- AirStrike 3D II and Gulf Thunder: each object file is in one archive (`pak1`), read from it.
- The second AirStrike 3D install: `objects\futuristic.obj` is in `pak4`, `pak3` and `pak0`, every other object file in
  `pak3` and `pak0`; all are parsed (1,734 objects, 863 names twice or more) and the patch archives' definitions win,
  being parsed first.

**AirStrike 3D's parsers** (its January build, read 2026-10-26; the October build's vocabulary is the same): the
weapons' are the sequels'; the objects' (`ParseObject` 0x40a240) has **no `speed`, `civilian`, `skid_mark`,
`FL_ONWATER_NORMAL`, `FL_ONWATER_FLAT` or `TOUCH_CIVILIAN`** (unknown keys and constants there) and its **`touch` sets
the value** (TOUCH_ENEMIES 1, TOUCH_PLAYER 2, TOUCH_ALL 3) instead of ORing; the particle systems' differ only in
`damage`'s touch (1 / 2, set; no civilian). Its own data uses none of the missing keys (no warnings with its parser).
Hanatoka: `ObjectTable::setVersion` / `ParticleTable::setVersion`.
