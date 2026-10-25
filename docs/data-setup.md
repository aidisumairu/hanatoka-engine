# Game data setup (plan, 2026-10-25)

The user's request (2026-10-25): the first start copies the game data Hanatoka needs into **its own user folder** (the
portable `user` folder or the per-user one) as a `data` folder; the data that lives only in the game's executable is
taken out into **`data/dataexe.bin`**; the first setup accepts the player's game **folder or a zip** of it; for testing,
a tool packs our own supported copies into zips with only the needed files, and the setup is run on those.

This **replaces "assets load from the player's game folder, in place"** (user, 2026-10-18) once built: the game folder
is read once, at setup; afterwards only Hanatoka's `data` folder. Nothing changes for the repos: the data is still
the player's own, copied on their machine, never shipped or committed.

## What a game's `data` folder holds

Per game, `<user data>/data/` (`<user data>`: `platform::getUserDataPath`, or the `user` folder next to the executable
in portable mode, `platform::supportsPortableMode`):

- **The game's data files, as the engine reads them**: the `.apk` archives and the loose files under the game's `data`
  folder (the loose ones override the archives, as now). Their relative paths are kept (`data/pak0.apk`,
  `data/gfx/ui/comix/…`), so `FileSystem` mounts `<user data>/data` as it mounts the game folder now.
- **Not copied**: the executable, DLLs (`bass.dll`), `config.ini`, `game.bin` (the progress is `progress.json`), the
  manual, icons, URLs, uninstallers.
- **`dataexe.bin`**: what Hanatoka reads from the executable today (`Menus::readExecutableText`: AirStrike 3D II's and
  Gulf Thunder's radio talk, the information pages, the game's end; AirStrike 3D's pages and game's end), extracted at
  setup with the same addresses, so the executable isn't needed after it.
- **`manifest.json`**: the game, its version (`GameVersion::mName`), each copied file's path, size and SHA-1, the
  executable's SHA-1 (empty when it wasn't there), `dataexe.bin`'s format version, Hanatoka's version that wrote it.
  A start checks it (the files' presence and sizes; hashes only on request) and runs the setup again if it is missing
  or broken.

**Which files are "needed"**: a per-version list from the data, not hand-written. The supported versions are already
identified by the SHA-1 of their data files (`app::GameVersion`); the list becomes "every file under the game's `data`
folder" (all of it is game data: archives and loose overrides). The second installs' differing archives (AirStrike 3D's
`pak3` / `pak4`, II's other `pak1` / `pak2`) are copied as they are: whatever the player has is what plays.

## `dataexe.bin`

Our own small container, little-endian:

- header: `HNTKEXE1`, the format version (u32), the executable's SHA-1 (20 bytes), the entry count (u32);
- entries: a key (u16 length + UTF-8, e.g. `talk/03/end`, `pages/2/title`, `pages/2/line/5`, `gamedone/4`) and a value
  (u32 length + bytes, the text as the executable has it, Latin-1).

`Menus::ExecutableText` is filled from it instead of from `Executable`: the address tables stay in the engine (they
are what extracts), the run-time reader becomes a key lookup. Without the executable at setup the file is written
empty (the menus then leave those texts out, as now).

## The setup flow (first start, or "Set up the game data again")

1. **Source**: the game folder (the folder picker, as now) **or a zip file** (a file picker filtered to `.zip`).
2. **Find the game's root** in it: the folder (or the zip's directory) holding the game's `data` folder and executable,
   at any depth (zips often wrap everything in one top folder).
3. **Identify the version** by the data files' SHA-1 (`identifyGameVersion`, over a folder or the zip's entries);
   refuse with a clear message for an unknown version (naming what was found).
4. **Copy** each data file into `<user data>/data/` (from the zip: inflated), writing to `data.partial/` first and
   renaming it to `data/` at the end, so a cancelled or failed setup leaves no half copy; check the free space first.
5. **Extract** `dataexe.bin` from the executable if its SHA-1 is the known one.
6. **Write** `manifest.json`; remember nothing else (`GameFolder` in settings.json is no longer needed after a setup).
7. Progress shown in the window (files copied / total).

Later starts: `<user data>/data/manifest.json` valid → mount `data/` and start. The dev mode (and a command-line
`-setup`) can run the setup again.

## Zip support

- **Reading**: zip's central directory (stored and deflate entries; ZIP64 for archives over 4 GB isn't needed: the
  three games are well under that) with **zlib's inflate** (zlib is among the allowed libraries, 2026-10-19). A small
  reader of our own (`hanatoka::core` or libhanahanu if Hanuka wants it too) is about 200 lines; the alternative,
  **miniz** (one MIT file with zip reading built in), saves writing it: to decide (a new dependency needs the user's
  yes).
- File names: CP437 or UTF-8 (the flag bit 11); paths matched case-insensitively, `\` and `/` alike.
- The web build gains from it too: one file to pick instead of a folder.

## Testing with our own copies

- A tool command, `hanatoka-airstrike pack <game folder> <out.zip>`: the game's needed files (the data folder and the
  executable, nothing else) into a zip under one top folder, deflated. Run on each of our copies in `games/` (and the
  second installs in `games/OtherBuilds/`), writing the zips into `games/` (ignored by git; `*.zip` added to
  `.gitignore` as well).
- Then each game started with an empty user folder (portable mode, so the real one is untouched) and its zip picked:
  the version identified, `data/` and `dataexe.bin` written, the game playing from them. Unit tests: the zip reader on
  a zip built in the test (stored and deflated entries, a nested root), `dataexe.bin` written and read back, the
  manifest's check finding a missing file.

## Where the code goes

- `source/hanatoka/app/`: the setup (source picking, root finding, copying, the manifest), the zip reader (or
  libhanahanu), `identifyGameVersion` over a zip's entries.
- `modules/airstrike/`: `dataexe.bin`'s writer (from the address tables now in `Menus.cpp`) and reader; `AirStrikeGame`
  mounting `<user data>/data` and reading `dataexe.bin` instead of the executable.
- `tools/hanatoka_airstrike`: `pack`.
- Docs: design.md's "First start" and the decisions table (this replaces "in place"), CHECKPOINT.

## Open points (for the user)

- Zip reading: our own reader over zlib, or miniz.
- Keep the old "play from the game folder in place" as a fallback (no copy), or always copy?
- The executable missing from the source: set up without its texts (as now), or refuse?
