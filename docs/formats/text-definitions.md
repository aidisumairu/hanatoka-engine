# Text definitions (AirStrike engine)

The object definitions (`objects\*.obj`), weapons (`weapons\*.wpn`), particle systems (`particles\*.ps`) and the level
list (`maps\levels.txt`) are text read by one tokenizer. In the archives they are the files stored encrypted
([apk.md](apk.md)). Code: `modules/airstrike/formats/ScriptReader.h` (tokenizer), `ObjectDefinitions.h` (objects);
tool: `hanatoka-airstrike objects <game folder> [name]`.

Evidence: AirStrike 3D II's `SC_Open` (0x417570), `SC_GetToken` (0x4173a0), `SC_Error` (0x417370), `G_LoadObjects`
(0x413570), `G_ParseObject` (0x4125a0), `F_FindFirst` / `F_FindNext` (0x406780 / 0x4068e0), `G_FindObjectType`
(0x411ba0) ([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)). Checked against all six installs: the counts match,
Gulf Thunder's 956 objects as its own `game.log` reports, no unknown keys. The weapon, particle and level-list parsers
are other functions, still to read.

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
| `light` | integer, 3 numbers | no | meaning to find in the renderer |
| `light_dir` | integer, 3 numbers, 3 numbers, integer | no | as `light`, plus a direction (normalised on load) and a last value; marks the light as directional |
| `sort` | `SORT_OPAQUE` 0, `SORT_TRANS` 2, `SORT_EFFECT` 3 | yes | |
| `player` / `enemy` / `item` / `civilian` | (none) | | the side: 1 / 2 / 3 / 5 |
| `health`, `damage`, `score` | integer | no | |
| `speed` | number | no | |
| `flag` | `FL_ONGROUND` 0x1, `FL_ONGROUND_NORMAL` 0x3, `FL_ONWATER` 0x4, `FL_ONWATER_NORMAL` 0xC, `FL_ONWATER_FLAT` 0x204, `FL_NODRAW` 0x10, `FL_TEMPORARY` 0x20, `FL_NONTARGET` 0x100, `FL_POINT_COLLISION` 0x1000 | yes | ORed into the flags; one per line |
| `touch` | `TOUCH_ENEMIES` 0x1, `TOUCH_PLAYER` 0x2, `TOUCH_CIVILIAN` 0x4, `TOUCH_ALL` 0xF | no | ORed; `TOUCH_ALL` replaces |
| `attach` | `[abs] [night] [id <name>]` (any order), object, tag | no | another object carried at a tag of the model; up to 64 (a 65th `attach` keyword is skipped alone, so its words become unknown keys) |
| `skid_mark` | 3 numbers, texture | no | tracks left on the ground; no limit in the original (more than 8 would overrun its record) |
| `scale` | number | no | |
| `bbox_scale` | 3 numbers | no | |
| `frames` | 2 integers | no | |
| `min`, `max` | 4 numbers each | no | meaning to find in the game code |
| `script` | path | no | the compiled script (`RCSL`), loaded on parse |

Unknown constants after a known key (e.g. a misspelt `BLEND_` name) change nothing, silently.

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

AirStrike 3D's own executable has not been checked yet; its parser may lack keys the sequels added (`civilian`,
`TOUCH_CIVILIAN`, `FL_ONWATER_FLAT`, …), although its object files load without unknown keys in this parser.
