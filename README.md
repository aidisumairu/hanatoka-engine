# Hanatoka Engine

A native engine for Windows XP-era PC games, starting with three helicopter shoot 'em ups that share an engine
(DivoGames' AirStrike 3D, AirStrike 3D II and AirStrike 3D II: Gulf Thunder). Their
executables are reverse engineered and their engine is rebuilt as our own code, which runs natively on Windows, Linux
and Android and adds game-specific enhancements (widescreen, higher resolutions, higher frame rates, gamepads). The
player points the engine at their own installed copy of the game: every asset is loaded from that folder, and nothing
of the original game is in this repo or in a release.

This repo is the engine core (game-agnostic) plus one engine module per original engine (first: the AirStrike
engine); each game has its own repo (`hanatoka-airstrike3d`, `hanatoka-airstrike3d-ii`,
`hanatoka-airstrike3d-gulf-thunder`). Graphics run on OpenGL and Vulkan.

Hanatoka is a sibling of [Hanuka Engine](../hanuka-engine) (Sega console games): a separate engine that reuses Hanuka's
platform layer, application framework, dev mode and graphics backends where they fit (decision in
[docs/design.md](docs/design.md)).

Status (2026-10-19): the inventory of the three executables ([docs/engine.md](docs/engine.md)); the AirStrike archive
reader, file lookup, text definitions (objects, weapons, particle systems, the level list), level maps, models and
textures, the terrain built from them, and the compiled scripts (a disassembler), with the `hanatoka-airstrike` tool.

Building (CMake 3.28+, a C++20 compiler):

```
cmake --preset msvc                    # or: linux
cmake --build --preset msvc-debug
ctest --preset msvc-debug
build/msvc/bin/Debug/hanatoka-airstrike mount <game folder>
```

- Session state, standing rules, next steps: [CHECKPOINT.md](CHECKPOINT.md)
- Milestones: [TASKS.md](TASKS.md)
- Design and decisions: [docs/design.md](docs/design.md)
- Reverse engineering workflow: [docs/reverse-engineering.md](docs/reverse-engineering.md)
- License: MIT ([LICENSE](LICENSE)), by aidisumairu
