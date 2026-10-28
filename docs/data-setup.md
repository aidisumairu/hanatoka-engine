# Game data setup (built 2026-10-25)

The user's request (2026-10-25): the first start copies the game data Hanatoka needs into **its own user folder** (the
portable `user` folder or the per-user one) as a `data` folder; the data that lives only in the game's executable is
taken out into **`data/dataexe.bin`**; the first setup accepts the player's game **folder or a zip** of it; for testing,
a tool packs our own supported copies into zips with only the needed files, and the setup is run on those.

This **replaces "assets load from the player's game folder, in place"** (user, 2026-10-18): the game folder (or zip)
is read once, at setup; afterwards only Hanatoka's `data` folder. Nothing changes for the repos: the data is still
the player's own, copied on their machine, never shipped or committed.

## What a game's `data` folder holds

Per game, `<user data>/data/` (`<user data>`: `platform::getUserDataPath`, or the `user` folder next to the executable
when there is one: portable mode, user 2026-10-28, `platform::supportsPortableMode`; with no data in it the first start
asks for the game again, whatever the per-user folder holds):

- **The game's data files, as the engine reads them**: the `.apk` archives and the loose files under the game's `data`
  folder (the loose ones override the archives, as now). Their relative paths are kept (`data/pak0.apk`,
  `data/gfx/ui/comix/…`), so `FileSystem` mounts `<user data>/data` as it mounts the game folder now.
- **A game without a data folder** (Pizza Panic: `Maps/`, `Graphics/`, `TileSets/`, `Audio/`, `wordlist.txt` at its
  top; user, 2026-10-28): its version's file list (`mDataFiles`) says what is copied, each file at its listed path.
- **Not copied**: the executable, DLLs (`bass.dll`), `config.ini`, `game.bin` (the progress is `progress.json`), the
  manual, icons, URLs, uninstallers.
- **`dataexe.bin`**: what Hanatoka reads from the executable today (`Menus::readExecutableText`: AirStrike 3D II's and
  Gulf Thunder's radio talk, the information pages, the game's end; AirStrike 3D's pages and game's end), extracted at
  setup with the same addresses, so the executable isn't needed after it.
- **`manifest.json`**: the game, its version (`GameVersion::mName`), each copied file's path, size and SHA-1, the
  executable's SHA-1, `dataexe.bin`'s format version, Hanatoka's version that wrote it. A start checks it (the
  version still a supported one, `dataexe.bin` readable, each file there with its size; the hashes aren't checked
  again) and asks for the game again if it is missing or broken.

**Which files are "needed"**: a per-version list from the data, not hand-written. The supported versions are already
identified by the SHA-1 of their data files (`app::GameVersion`); the list becomes "every file under the game's `data`
folder" (all of it is game data: archives and loose overrides). The second installs' differing archives (AirStrike 3D's
`pak3` / `pak4`, II's other `pak1` / `pak2`) are copied as they are: whatever the player has is what plays.

## `dataexe.bin`

Our own small container, little-endian:

- header: `HNTKEXE1`, the format version (u32, 1), the entry count (u32) (the executable's SHA-1 is in the manifest);
- entries: a key (u16 length + UTF-8) and a value (u32 length + bytes, the text as the executable has it, Latin-1).

The app writes and reads the container (`app::writeExecutableData` / `readExecutableData`); the game fills it
(`Game::readExecutableData`, given the executable's bytes once its SHA-1 matched). AirStrike's keys
(`Menus::ExecutableText::toEntries` / `fromEntries`): `talk/count`, `talk/<list>/<line>/speaker` and `.../text`,
`pages/<page>/title`, `pages/<page>/line/<line>`, `gamedone/<line>`. The address tables stay in the engine (they are
what extracts). A game that names no executable gets an empty file.

## The setup flow (first start, or "Set up the game data again")

1. **Source**: the game folder **or a zip file**: a message box asks which (Game folder... / Zip file... / Quit), then
   the folder or file dialog (filtered to `.zip`); or either dropped on the window; or `-setup=<path>` (no dialogs:
   a failure exits with code 1). **Android**: a zip only (Zip file... / Quit; SDL has no folder dialog there): the
   picked `content://` file is copied to `<user data>/picked.zip` (`SDL_CopyFile`), set up from, then deleted.
2. **Find the game's root** in it: the folder (or the zip's directory) holding the game's `data` folder and executable,
   at any depth (zips often wrap everything in one top folder).
3. **Identify the version** by the data files' SHA-1 (`identifyGameVersion`, over a folder or the zip's entries);
   refuse with a clear message for an unknown version (naming what was found).
4. **Copy** each data file into `<user data>/data/` (from the zip: inflated), writing to `data.partial/` first and
   renaming it to `data/` at the end, so a cancelled or failed setup leaves no half copy; check the free space first.
5. **Extract** `dataexe.bin` from the executable (checked before anything is copied): **missing or not the known SHA-1,
   the setup refuses** (user, 2026-10-25), naming the file and its SHA-1.
6. **Write** `manifest.json`; remember nothing else (`GameFolder` is dropped from settings.json).
7. Progress shown in the window's title (files copied / total).

Later starts: `<user data>/data/manifest.json` valid → mount `data/` and start. `-setup=<path>` runs the setup again
(the old copy stays until the new one is complete). Code: `app/GameFolder.h` (`setUpGameData`, `checkGameData`),
`Application::prepareGame`.

## Zip support

- **Reading**: **our own reader on zlib** (user, 2026-10-25, over miniz): `hanatoka::zip` (`source/hanatoka/zip/`:
  `ZipReader`, `ZipWriter`), the central directory, stored and deflated entries, each checked by its CRC-32; no ZIP64
  (the three games are well under 4 GB and 65,535 files), no encryption. zlib 1.3.1 through cmake/HanatokaZlib.cmake.
  In Hanatoka for now; libhanahanu if Hanuka wants it.
- File names: UTF-8 (CP437 names taken as they are: the games' are ASCII); paths matched case-insensitively, `\` and
  `/` alike.
- The web build gains from it too: one file to pick instead of a folder.

## Testing with our own copies

- A tool command, `hanatoka-airstrike pack <game folder> <out.zip>`: the game's needed files (the data folder and the
  top folder's executables, nothing else) into a zip under one top folder, deflated. Run on each of our copies in `games/` (and the
  second installs in `games/OtherBuilds/`), writing the zips into `games/` (ignored by git; `*.zip` added to
  `.gitignore` as well).
- Then each game started with an empty user folder (portable mode, so the real one is untouched) and its zip picked:
  the version identified, `data/` and `dataexe.bin` written, the game playing from them. Unit tests: the zip reader on
  a zip built in the test (stored and deflated entries, a nested root), `dataexe.bin` written and read back, the
  manifest's check finding a missing file.

## Zips in any layout (user 2026-10-27, built the same day)

The user's request: a zip whose files aren't in the game's own folders (all in one folder, renamed or extra folders)
still sets up, each file matched by its hash, and copied into `data/` **with the right structure** (as now).

- **First the structure, as now**: the root found (step 2 above) → set up as today, every file under its `data`
  folder copied, loose extras included.
- **Else by hash**: each version in the game repo gains its **file list** (each needed file's path under `data/`, its
  size and SHA-1), beside the SHA-1s that already identify it, generated by a tool command from our own copies
  (`hanatoka-airstrike files <game folder>`, printing the table for the game repo). Every zip entry whose size is on a
  list is inflated and hashed; the version is the one whose list is complete; each match written to its listed path
  (an entry's own name and folder ignored), the executable found by its SHA-1 the same way. Files not on the list are
  left out (no path to put them at); a list missing files: refused, naming them.
- Unit test: a zip built in the test with the files flat and renamed, set up to the right paths.

**Built** (2026-10-27): `GameVersion::mDataFiles` and `GameFile::mSize` (GameFolder.h); the structure is used when it
finds the version and the executable at the game's top, else the hash match (`setUpGameData`; only entries whose size
is on a list are read, a content listed at two paths written to both). The lists are each game repo's
`source/files-<version>.inc` (`hanatoka-airstrike files <game folder>`, the executables' lines left out), included in
its Main.cpp's `mVersions`; `title.mExecutable` gained its size. AirStrike 3D: `files-1.70.inc` and
`files-1.70-patch.inc` (from the second install); II: `files-2.51.inc`, `files-2.51-other.inc`; Gulf Thunder:
`files-2.71.inc` (both installs the same). **A limit**: the list is the whole data folder, so a distributor's other
`data/Settings.xml` (AirStrike 3D's two installs differ in it) makes the hash match refuse; the structure path still
takes such a copy. Fixed on the way: a deflated empty entry (II has empty `.mdl` files) failed in `ZipReader::read`
(zlib refuses a null output). Checked: a zip of II with every file renamed into seven folders set up byte-identical
(1613 files) and played 300 frames; the test `game_data_setup_matches_files_in_any_layout_by_sha1`.

## Checked (2026-10-25)

The six copies packed (`games/*.zip`, `games/Other-*.zip` for the second installs) and set up with
`-portable -setup=<zip>` in each game repo's Debug build: AirStrike 3D (1.70), AirStrike 3D II (2.51 and "another data
release"), Gulf Thunder (2.71) from both installs set up and played from the copy; a start without `-setup` plays from
the manifest; II from its folder too. **The second AirStrike 3D install is refused**: its `AirStrike3D.exe` is the
January 2007 build (`14b627c…`), and the text addresses are the October build's (`2c9da0a…`). To accept it, the
January build's page and game's-end addresses (its game's-end ones are in Menus.cpp's comment) and a title that lists
both executables.

## Not built (yet)

- A dev-mode button "Set up the game data again" (`-setup` does it).
- The hashes checked again on request; a cancel during the copy (it runs in the main thread, the window's events
  pumped between files).
- The web build's setup (H7).
