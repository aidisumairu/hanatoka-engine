# Hanatoka Engine

![Hanatoka Engine](assets/promotional_screen.jpg)

A native engine for Windows XP-era PC games, starting with three helicopter shoot 'em ups that share an engine:
DivoGames' **AirStrike 3D**, **AirStrike 3D II** and **AirStrike 3D II: Gulf Thunder**. Their executables are reverse
engineered and their engine is rebuilt as our own code, which runs natively on modern Windows (Linux and Android to
follow) and adds game-specific enhancements (widescreen, higher frame rates, gamepads, modern graphics backends).

**Nothing of the original games is in this repo or in a release.** You bring your own installed copy (a full
version): at the first start, Hanatoka copies the game's data from your installed folder, or from a zip of it, into
its own user folder on your machine, and plays from that copy.

This repo is the engine core (game-agnostic) plus one engine module per original engine (first: the AirStrike
engine, `modules/airstrike/`). Each game has its own repo:
[hanatoka-airstrike3d](https://github.com/aidisumairu/hanatoka-airstrike3d),
[hanatoka-airstrike3d-ii](https://github.com/aidisumairu/hanatoka-airstrike3d-ii),
[hanatoka-airstrike3d-gulf-thunder](https://github.com/aidisumairu/hanatoka-airstrike3d-gulf-thunder).

Hanatoka is a sibling of [Hanuka Engine](https://github.com/aidisumairu/hanuka-engine) (Sega console games). The two
share [libhanahanu](https://github.com/aidisumairu/libhanahanu) (core, platform layer, graphics backends, the dev mode's
shell), a git submodule of both. The application framework is Hanatoka's own: there are no engine menus, and the
options live in each game's own menus. Decisions are in [docs/design.md](docs/design.md).

## Where it stands (2026-10-25)

- **Formats** (H3): the `.apk` archives, the text definitions (objects, weapons, particle systems, the level list),
  the level maps, models, textures and terrain, and the compiled scripts with their interpreter. All six installs of
  the three games load completely.
- **The game** (H4, H5): levels play through the rebuilt entity system and scripts. The 3D pass, HUD, sound effects
  and music are drawn and heard as the original's. The menus of all three games are rebuilt in each game's own look:
  start game, helicopters, Options with Configure Controls, pause, Mission Complete, Game Over, top scores,
  information, the radio talk, the game's end and the loading screens. Progress is kept in `progress.json`.
- **Input**: keyboard, mouse and SDL gamepads, each player on their own device, rebindable.
- **Graphics**: Direct3D 12 (Windows' default), Direct3D 11, OpenGL and Vulkan, through libhanahanu's backends.
- **Enhancements** (options in the games' own menus): the frame rate cap (60 by default, up to 240 or unlocked),
  Trigger Fire Rate, Mirrored Panels, AirStrike 3D's Analog Movement.
- **The game data setup**: the first start takes the installed game's folder or a zip of it and identifies the
  version by its data files' SHA-1. It needs the game's executable (the text that lives only there is read once, into
  `dataexe.bin`) and copies the data folder into the user folder ([docs/data-setup.md](docs/data-setup.md)).
- **The dev mode** (`-dev`, F1): frame times, the renderer, world and entity panels, time control.
- **Still to come**: checks against the original running in Windows Sandbox, the remaining script built-ins,
  widescreen, the Linux and Android builds, packages.

Milestones: [TASKS.md](TASKS.md). Session state and next steps: [CHECKPOINT.md](CHECKPOINT.md).

## Building

CMake 3.28+ and a C++20 compiler (Visual Studio 2022 on Windows). libhanahanu comes as the `libhanahanu` submodule
(`git submodule update --init`) or the sibling checkout `../libhanahanu`. Its `deps/` folder needs the libraries listed
in libhanahanu's README. **Rust** (rustup, cargo on the PATH) for resvg, the SVG renderer; for Android also
`rustup target add aarch64-linux-android`. The rest is fetched at configure time (resvg's crates by cargo).

```
cmake --preset msvc                    # or: linux
cmake --build --preset msvc-debug
ctest --preset msvc-debug
build/msvc/bin/Debug/hanatoka-airstrike mount <game folder>
build/msvc/bin/Debug/hanatoka-airstrike pack <game folder> <game.zip>   # a zip for the data setup
build/msvc/bin/Debug/hanatoka-test-game -dev                             # the empty test game (F1 dev windows)
```

The games are built in their own repos. A game takes `-setup=<folder or zip>` (set the data up again), `-dev` and
`-renderer=<name>`; a `user` folder made next to the executable makes it portable (the user folder there).

## Documentation

- Design and decisions: [docs/design.md](docs/design.md)
- The shared engine and the three executables: [docs/engine.md](docs/engine.md), [docs/games/](docs/games/)
- File formats: [docs/formats/](docs/formats/). Game systems (entities, HUD, menus, rendering, sound):
  [docs/game/](docs/game/)
- Reverse engineering workflow and address lists: [docs/reverse-engineering.md](docs/reverse-engineering.md),
  [docs/re/](docs/re/)

## Credits

Hanatoka Engine is by **aidisumairu**.

**The games**: AirStrike 3D (2002–2004; the v1.70 re-release by GameTonic, 2010), AirStrike 3D II (2003–2007) and
AirStrike 3D II: Gulf Thunder (2005–2007) are by **DivoGames**. Their manuals credit Anton Petrov (programming) and
Dmitry Zakharov (project lead, art and level design), among others. The names, games and their data belong to their
owners. This project is not affiliated with or endorsed by them, and contains none of their files.

**Third-party code** (fetched or added at build time, none of it in this repo; the licenses' notices ship with
packages):

| Library | Version | Used for | License |
|---|---|---|---|
| [libhanahanu](https://github.com/aidisumairu/libhanahanu) | submodule | core, platform, graphics backends, dev mode shell | MIT (aidisumairu) |
| [SDL3](https://libsdl.org) | 3.4.18 | window, input, gamepads, audio, dialogs (through libhanahanu) | zlib (Sam Lantinga and contributors) |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.92.9b (docking) | the dev mode's windows (through libhanahanu) | MIT (Omar Cornut) |
| [libopenmpt](https://lib.openmpt.org) | 0.7.13 | the sequels' MO3 tracker music | BSD-3-Clause (OpenMPT Devs) |
| [minimp3](https://github.com/lieff/minimp3), [stb_vorbis](https://github.com/nothings/stb) | bundled with libopenmpt | MO3's compressed samples | CC0 (lieff); public domain or MIT (Sean Barrett) |
| [zlib](https://zlib.net) | 1.3.1 | the data setup's zips | zlib (Jean-loup Gailly and Mark Adler) |
| [resvg](https://github.com/linebender/resvg) | 0.48.1 | SVG rendering: the splash's logo, the touch controls' art (its crates' notices in the packages) | Apache-2.0 or MIT (the resvg authors) |
| [Corrosion](https://github.com/corrosion-rs/corrosion) | 0.6.1 | builds resvg's Rust crate from CMake (build only) | MIT (the Corrosion developers) |
| [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers) | Vulkan SDK 1.4 | the Vulkan backend (through libhanahanu) | Apache-2.0 or MIT (The Khronos Group) |
| [VulkanMemoryAllocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | 3.4.0 | Vulkan memory (through libhanahanu) | MIT (Advanced Micro Devices) |
| [D3D12MemoryAllocator](https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator) | 3.2.0 | Direct3D 12 memory (through libhanahanu) | MIT (Advanced Micro Devices) |
| [DirectX 12 Agility SDK](https://devblogs.microsoft.com/directx/directx12agility/) | 1.619.6 | the Direct3D 12 runtime shipped beside the game (through libhanahanu) | Microsoft's DirectX SDK license |

Build tools: the Windows SDK's FXC and DXC (Direct3D shaders), the Vulkan SDK's glslangValidator (optional, SPIR-V), Rust
(cargo, for resvg).

## License

MIT, by aidisumairu ([LICENSE](LICENSE)). The logo, icon, splash and jingle in `assets/` are aidisumairu's own work,
under the same license.
