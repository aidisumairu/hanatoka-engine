# Hanatoka Engine — tasks

Milestones in order. Decisions and architecture: [docs/design.md](docs/design.md); method:
[docs/reverse-engineering.md](docs/reverse-engineering.md).

## H0 — Repo and plans (2026-10-18)
- [x] Repo initiated: README, CLAUDE.md, CHECKPOINT.md, TASKS.md, docs/design.md, docs/reverse-engineering.md, MIT
      license (aidisumairu), `.gitignore` keeping game files and reverse engineering outputs out
- [ ] The user names the three games (titles, versions / editions, where they are installed)
- [ ] Open questions in design.md answered as their tasks start (platforms, sharing Hanuka's base, dev mode,
      libraries)

## H1 — Inventory (per game, then compared)
- [ ] Executable facts: size, sections, compiler / runtime, C or C++, packer / copy protection, imports (DirectX
      parts and versions, sound and video libraries, CD audio), data files and their extensions; `docs/games/<title>.md`
- [ ] The three inventories side by side: the shared engine, the differences; `docs/engine.md`
- [ ] **Decision**: reimplementation or static recompilation (design.md "Two ways")
- [ ] Ghidra projects per executable version (outside the repo), the first names

## H2 — Engine skeleton
- [ ] CMake project, Hanuka's base shared (as decided): window, input, audio output, pacing, settings, dev mode
- [ ] First start: pick the game folder, identify the version by SHA-1, remember it
- [ ] `tools/`: the archive reader, listing the player's files

## H3 — Formats
- [ ] Archives, images / palettes / sprites, models (if 3D), levels and waves, sounds, music, text; each with a
      `docs/formats/` page and a viewer in the dev mode

## H4 — First playable level (the first game)
- [ ] Main loop and timing as the original; the player's helicopter, weapons, enemies, bullets, collision, scoring
- [ ] Rendering of the level as the original; sound effects and music
- [ ] Checking against the original (input recordings, state captures)

## H5 — The whole first game, then the other two
- [ ] All levels, bosses, menus, saves; the second and third game on the shared engine

## H6 — Enhancements (each an option, off by default)
- [ ] Widescreen, the display's resolution, higher frame rates, gamepads and rebinding, modern display handling

## H7 — Platforms and releases
- [ ] Windows package, then Linux and Android; the player points the engine at their installed copy
