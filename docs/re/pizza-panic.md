# Pizza Panic — address list

Our names for functions and globals. Behaviour in our words; see
[../reverse-engineering.md](../reverse-engineering.md) for the rules. The inventory: [../games/pizza-panic.md](../games/pizza-panic.md).

## v1.02 (`PizzaPanic.exe`, SHA-1 `fe89745991e9bc80447bc917bdb23a74cae4b9c9`)

### Start-up and the frame loop

| Address | Our name | What it does |
|---|---|---|
| 0x427856 | `entry` | The MSVC 6 CRT start-up; calls `WinMain` |
| 0x41e7c0 | `WinMain` | Picks the user folder (Windows major version ≥ 6: `%PROGRAMDATA%\Arcade Lab\` made if missing, else the working folder) and the log path in it, empties the log; `Sys_SetDefaults` (via 0x426500); `Sys_CreateWindow`; DirectDraw set up (full screen 0x41c080 or windowed 0x41c430 by `g_fullscreen`); `Game_Init`; then the loop: messages (waits for one while `g_active` is 0), one `Game_Frame`, the present (0x41d6c0 full screen / 0x41d6f0 windowed, to check), three more per-frame calls (0x41ddd0, 0x41d940, 0x41db60: to name), until `g_quit`; a frame shorter than 4 ms sleeps the rest. At exit: shut-down, the window closed, "File missing or corrupt" when `g_fileError` |
| 0x418ef0 | `Sys_SetDefaults` | The first map `Loading`; the display 640 × 480 × 16 bits; the window class name "Pizza Panic"; the default key codes (cursor keys 0x25-0x28, shift 0x10, control 0x11, space 0x20) |
| 0x41e690 | `Sys_CreateWindow` | Registers the class, a caption + system-menu + minimise window sized to 640 × 480 client; full screen hides the cursor |
| 0x41e190 | `Sys_Milliseconds` | The clock: `QueryPerformanceCounter` since the first call, in milliseconds; `timeGetTime` when there is no performance counter |
| 0x426540 | `Game_Init` | (0x425590 first: to name) 16 fixed colours in the screen's pixel format (0x41f230), lists the files under `TileSets/`, `Graphics/`, `Maps/` (0x41bbf0), the clip rectangle to the screen (0x419990), then 0x426420 (the first map: to name) |
| 0x4267e0 | `Game_Frame` | Times itself (`Sys_Milliseconds`); 0x425b40 (input: to check), while 0x913540 is set 0x41cad0 and 0x41b4f0 (the game's update and draw: to name), 0x425640, 0x419d70; keeps the frame's and the last frame's duration (0x93faf8, 0x9141c4) |
| 0x4178f0 | `Game_RegisterTypes` | Registers every object type (`Obj_RegisterType`: the skater, the map's objects, lifts, swings, the enemies with their `.gfx`, particles, coins, drop-off points, 50 decors `Decor%d`), the settings path (`settings.bin` in the user folder), loads `wordlist.txt` (0x4020a0), then 0x416240 |
| 0x420e30 | `Obj_RegisterType` | A named object type (name, update function, `.gfx` path, first frame, origin x and y as floats, draw order, a kind 0 / 1 / 2): a 0x28-byte record hung on the name's entry (0x41b900); the `.gfx` loaded through 0x41f160 |
| 0x420580 | `Sys_Log` | Appends one line to `log.txt` (opened and closed per call) |
| 0x41ea20 | `Sys_FOpen` | `fopen` (0x427127) keeping a flag (0x913578) |

### Globals

| Address | Our name | What it holds |
|---|---|---|
| 0x91289c | `g_screenWidth` | 640 |
| 0x912c74 | `g_screenHeight` | 480 |
| 0x9129a4 | `g_screenBits` | 16 (the DirectDraw set-up turns 15 / 16 / 24 / 32 from the mode into the one in use) |
| 0x912898 | `g_window` | The window |
| 0x91354c | `g_fullscreen` | Non-zero: full screen (`SetDisplayMode`, no cursor) |
| 0x913548 | `g_active` | Zero: the loop waits for messages (minimised, not focused: to check) |
| 0x913568 | `g_quit` | Non-zero ends the loop |
| 0x913560 | `g_fileError` | A data file was missing or corrupt: the message at exit |
| 0x912c84 | `g_userFolder` | `%PROGRAMDATA%\Arcade Lab\` (Vista and later) or empty |
| 0x912b68 | `g_logPath` | `log.txt` in the user folder |
| 0x90b204 | `g_settingsPath` | `…\Pizza Panic\settings.bin` (or `settings.bin` in the working folder) |
