# AirStrike 3D — address list

Our names for functions and globals, per executable build. Behaviour in our words; see
[../reverse-engineering.md](../reverse-engineering.md) for the rules.

## January 2007 build (`AirStrike3D.orig.exe`, SHA-1 `14b627c66ddc616a963061bd77e1a28bc50fc6f9`)

| Address | Our name | What it does |
|---|---|---|
| 0x42a160 | `WinMain` | Sets the working directory to the executable's folder, splits the command line into an argument table (at most 50), loads the settings (on failure: "Can not load game settings." and exit), runs the start-up, then the frame loop |
| 0x41eea0 | `Settings_Load` | Reads `Settings.xml` into memory through the engine's file functions and hands it to the XML parser (0x41efd0); false on any failure |
| 0x429fc0 | `Sys_Init` | The start-up (opens the log `astrike.log`, then the subsystems; to name in detail) |
| 0x408ce0 | (to name) | Called once after `Sys_Init` with 0, before the loop: likely the first game state (intro / menu) |
| 0x406340 | `G_ParseLevel` | One level-list block (0x1c0 bytes at 0x4d0b58, at most 32 records); as AirStrike 3D II's but `water` reads one texture and two numbers ([../formats/text-definitions.md](../formats/text-definitions.md)) |
| 0x41e880 | `SC_GetToken` | The tokenizer (token buffer 0x1fa8a50) |
| 0x41e850 | `SC_Error` | The parse error exit |
| 0x41e0b0 | `Com_Printf` | The log: formats the message into a 4,096-byte stack buffer (`vsprintf`, no length limit), then opens `astrike.log` for appending, writes and closes it (every message) |
| 0x412220 | `GL_Init` | Logs the OpenGL renderer, vendor, version and extension strings; classifies the vendor (lower-cased vendor string containing `3dfx` = 1, `ati` = 2, `nvidia` = 3, `matrox` = 4, `s3` = 5, else 0; kept in a global); checks hardware acceleration (0x411fc0; without it: a message, the manual's FAQ opened, software mode); reads the maximum texture size; sets the fixed-function defaults (depth test, alpha test at 0.7, culling, smooth shading, texture parameters, clear colour black) |

### Frame loop (in `WinMain`)

Variable time step: each frame measures the time since the previous one with `timeGetTime`, **caps it at 100 ms**,
converts it to seconds (float) and adds it to two running clocks, then calls four functions in order (0x42b700,
0x408e10, 0x42c070, 0x41fbd0: to name; likely input / messages, game update, sound, render). The loop never exits
by itself (exit happens elsewhere).

### Crash at start (found, 2026-10-18)

This build crashes immediately on a modern driver (Windows Sandbox with an NVIDIA RTX 4060, driver 596.49). Evidence:
`astrike.log` ends after `version : 4.6.0 NVIDIA 596.49`, and Windows records exception 0xC0000409 (stack buffer
overrun) at offset 0x32F23, inside the C runtime's `printf` formatting, followed by an access violation at a garbage
address.

Cause: `GL_Init` logs the extension string through `Com_Printf`, which formats into a 4,096-byte stack buffer. A
current driver's compatibility-profile extension list is far longer, so the formatting overruns the buffer and the
stack. The classic failure of 2000s OpenGL games.

**The third-party "startup fix" is exactly this, nothing else** (checked 2026-10-18 against the unpatched October
build, `game.exe` in the second install, SHA-1 `6f39228dbb1f1f5a2b3c332fd52db11acf254d84`): one change, the 5-byte call
at 0x41237b in the October build's `GL_Init` (the `Com_Printf("  extensions : %s\n", …)` call) replaced by NOPs. The
October build is therefore otherwise original, and both unpatched builds crash the same way on a modern driver.

For Hanatoka: no effect (our renderer doesn't log or parse the extension string into fixed buffers). For running
this build in the sandbox: it would need a driver that reports a short extension list (e.g. the sandbox without its
GPU, `<vGPU>Disable</vGPU>`, gives Microsoft's software OpenGL 1.1, but the game then takes its "no hardware
acceleration" path). Not needed: the October build is the one run.
