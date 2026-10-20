# Hanatoka Engine

A native engine for Windows XP-era PC games, starting with three helicopter shoot 'em ups that share an engine
(DivoGames' AirStrike 3D, AirStrike 3D II and AirStrike 3D II: Gulf Thunder). Their
executables are reverse engineered and their engine is rebuilt as our own code, which runs natively on Windows, Linux
and Android and adds game-specific enhancements (widescreen, higher resolutions, higher frame rates, gamepads). The
player points the engine at their own installed copy of the game: every asset is loaded from that folder, and nothing
of the original game is in this repo or in a release.

This repo is the engine core (game-agnostic) plus one engine module per original engine (first: the AirStrike
engine); each game has its own repo (`hanatoka-airstrike3d`, `hanatoka-airstrike3d-ii`,
`hanatoka-airstrike3d-gulf-thunder`). Graphics run on OpenGL and Vulkan; a Direct3D 11 backend is planned for the
Windows build.

Hanatoka is a sibling of [Hanuka Engine](https://github.com/aidisumairu/hanuka-engine) (Sega console games): a separate engine that shares its core,
platform layer (window, input, audio, the OpenGL and Vulkan backends) and dev mode's shell with Hanuka through
[libhanahanu](https://github.com/aidisumairu/libhanahanu) (a git submodule of both); the application framework is its own (no engine menus: options live in each game's own menus; decisions in
[docs/design.md](docs/design.md)).

Status (2026-10-19): the inventory of the three executables ([docs/engine.md](docs/engine.md)); the AirStrike archive
reader, file lookup, text definitions (objects, weapons, particle systems, the level list), level maps, models and
textures, the terrain built from them, the compiled scripts (a disassembler and the interpreter), with the
`hanatoka-airstrike` tool; the engine skeleton (H2): window, input, audio, settings, dev mode, the first start (the game
folder identified by its archives' SHA-1), an empty test game; the three game repos run on it.

Building (CMake 3.28+, a C++20 compiler; libhanahanu as the `libhanahanu` submodule, `git submodule update --init`, or
the sibling checkout `../libhanahanu`):

```
cmake --preset msvc                    # or: linux
cmake --build --preset msvc-debug
ctest --preset msvc-debug
build/msvc/bin/Debug/hanatoka-airstrike mount <game folder>
build/msvc/bin/Debug/hanatoka-test-game -dev    # the empty test game (F1 dev windows)
```

- Session state, standing rules, next steps: [CHECKPOINT.md](CHECKPOINT.md)
- Milestones: [TASKS.md](TASKS.md)
- Design and decisions: [docs/design.md](docs/design.md)
- Reverse engineering workflow: [docs/reverse-engineering.md](docs/reverse-engineering.md)
- License: MIT ([LICENSE](LICENSE)), by aidisumairu
