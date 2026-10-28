# Pizza Panic — address list

Our names for functions and globals. Behaviour in our words; see
[../reverse-engineering.md](../reverse-engineering.md) for the rules. The inventory: [../games/pizza-panic.md](../games/pizza-panic.md).

## v1.02 (`PizzaPanic.exe`, SHA-1 `fe89745991e9bc80447bc917bdb23a74cae4b9c9`)

### Start-up and the frame loop

| Address | Our name | What it does |
|---|---|---|
| 0x427856 | `entry` | The MSVC 6 CRT start-up; calls `WinMain` |
| 0x41e7c0 | `WinMain` | Picks the user folder (Windows major version ≥ 6: `%PROGRAMDATA%\Arcade Lab\` made if missing, else the working folder) and the log path in it, empties the log; `Sys_SetDefaults` (via 0x426500); `Sys_CreateWindow`; DirectDraw set up (`Dd_InitFullscreen` or `Dd_InitWindowed` by `g_fullscreen`); `Game_Init`; then the loop: messages (waits for one while `g_active` is 0), one `Game_Frame`, the present (`Dd_Flip` full screen / `Dd_BlitToWindow` windowed), then `Input_EndFrame`, `Input_MouseLook`, `Input_MouseDelta`, until `g_quit`; a frame shorter than 4 ms sleeps the rest. At exit: shut-down, the window closed, "File missing or corrupt" when `g_fileError` |
| 0x418ef0 | `Sys_SetDefaults` | The first map `Loading`; the display 640 × 480 × 16 bits; the window class name "Pizza Panic"; the default key codes (cursor keys 0x25-0x28, shift 0x10, control 0x11, space 0x20) |
| 0x41e690 | `Sys_CreateWindow` | Registers the class, a caption + system-menu + minimise window sized to 640 × 480 client; full screen hides the cursor |
| 0x41e190 | `Sys_Milliseconds` | The clock: `QueryPerformanceCounter` since the first call, in milliseconds; `timeGetTime` when there is no performance counter |
| 0x426540 | `Game_Init` | (0x425590 first: clears the object pool, to name) 16 fixed colours in the screen's pixel format (0x41f230), lists the files under `TileSets/`, `Graphics/`, `Maps/` (0x41bbf0), the clip rectangle to the screen (0x419990), then `Map_LoadFirst` |
| 0x4267e0 | `Game_Frame` | Times itself (`Sys_Milliseconds`); `Sys_TimeStep`; when `g_surfacesLost` `Dd_RestoreSurfaces` and `Img_ReloadAll`; `Map_ApplyPending`; `View_DrawAll` (the game's update runs from a view's function: to check); keeps the frame's and the last frame's duration (0x93faf8, 0x9141c4) |
| 0x425b40 | `Sys_TimeStep` | The frame's time step in **ticks of 4 ms** (`g_ticks`): the milliseconds since the last step / 4; a step over 32 ticks (128 ms) or a clock going back reuses the last step and restarts the count; 0 ticks stays 0 (the last step remembered as 1); the leftover milliseconds carry over (the base advances by ticks × 4). A float path when 0x940b8c ≥ 1 (a speed factor? to read) |
| 0x425640 | `Map_ApplyPending` | When a map change is pending (0x915204, a `Maps/` file list entry; who sets it: to find): makes it the list's current one, `Map_Load` by its name, `Map_Started`, clears the pending one |
| 0x426420 | `Map_LoadFirst` | 0x4259b0 (resets: 0x200 dwords at 0x91399c), finds the first map's name (0x940348, `Loading`) in the `Maps/` list (`FileList_Find`), else a fallback entry (0x9141b4); `Map_Load`, `Map_Started` |
| 0x421260 | `Map_Load` | Clears the map's state; reads `Maps/<name>`: the dwords `MRDT` `LEVL`, a version, (version > 0) a dword (kept at 0x93fadc), a layer count, per layer a name (its file entry, 0x41b900) and a 0x6b0-byte layer read by 0x420890; then the objects (0x420fa0); version > 1: a picture name loaded with `Img_Load` (0x915a58: the backdrop? P2) |
| 0x4263a0 | `Map_Started` | 0x425b20 (clears the object pool, 0x425590, and more), zeroes 0x434a70 / 0x434a74 |
| 0x41baa0 | `FileList_Find` | A file list (count at +4, 16-byte entries at +0x14, the name first): the entry whose name matches (0x41f1d0) |
| 0x41bb50 | `FileList_SetCurrent` | Sets a file list's current index (+0xc) to an entry |
| 0x419d70 | `View_DrawAll` | The 32 views (0x912104: function, visible, dirty, …, x, y, width, height): `View_InputBegin`; each visible view drawn by its function with the clip set to its rectangle (`Gfx_SetClip` / `Gfx_ResetClip`), its dirty flag cleared; the view 0x911ffc draws with 0x912870 cleared; `View_InputEnd` |
| 0x419000 | `View_InputBegin` | Keeps the mouse buttons' last and current state (0x913544, 0x912874) and picks the view under the mouse (0x9121fc, `View_At`) unless one has captured the mouse (0x912444) |
| 0x419070 | `View_InputEnd` | Keeps the mouse position as the last one |
| 0x418fa0 | `View_At` | The topmost view containing a point (searched from the 32nd down) |
| 0x41bff0 | `Gfx_SetClip` | The clip rectangle (left, top, right, bottom; a negative one left as is), kept in the screen |
| 0x41c050 | `Gfx_ResetClip` | The clip rectangle back to the whole screen |
| 0x41ae40 | `Img_Load` | An image by name into one of 256 slots (0x91246c, 0x50-byte records; one already loaded is reused): its file entry, then 0x41ad90 loads it; "LoadImage(): Out of Images" when full |
| 0x41b4f0 | `Img_ReloadAll` | `Img_Reload` for every loaded image with a surface |
| 0x41b310 | `Img_Reload` | Writes an image's pixels into its surfaces again (converted to the screen's format, 0x41f2f0) and sets the colour key (magenta in the screen's format) |
| 0x4178f0 | `Game_RegisterTypes` | Registers every object type (`Obj_RegisterType`: the skater, the map's objects, lifts, swings, the enemies with their `.gfx`, particles, coins, drop-off points, 50 decors `Decor%d`), the settings path (`settings.bin` in the user folder), loads `wordlist.txt` (0x4020a0), then 0x416240 |
| 0x420e30 | `Obj_RegisterType` | A named object type (name, update function, `.gfx` path, first frame, origin x and y as floats, draw order, a kind 0 / 1 / 2): a 0x28-byte record hung on the name's entry (0x41b900); the `.gfx` loaded through 0x41f160 |
| 0x420580 | `Sys_Log` | Appends one line to `log.txt` (opened and closed per call) |
| 0x41ea20 | `Sys_FOpen` | `fopen` (0x427127) keeping a flag (0x913578) |

### DirectDraw

DirectDraw 1 (`IDirectDraw`, `IDirectDrawSurface`); the game always draws into a back surface.

| Address | Our name | What it does |
|---|---|---|
| 0x41c080 | `Dd_InitFullscreen` | `DirectDrawCreate`, exclusive full screen, `SetDisplayMode` 640 × 480 × `g_screenBits` (failing: 15 ↔ 16 or 24 ↔ 32 tried); a primary with one back buffer (a flip chain); at 15 / 16 bits the masks logged, 555 when R + G + B ≠ 0xffff (`g_screenBits` 15), an odd red mask sets 0x913550; a popup window over the screen |
| 0x41c430 | `Dd_InitWindowed` | The desktop below 15 bits: full screen at 16 instead. Else `DirectDrawCreate`, a primary, an off-screen back surface 640 × 480 in the desktop's format (`g_screenBits` its bits), a clipper on the window; the window captioned, sized to a 640 × 480 client |
| 0x41d6c0 | `Dd_Flip` | The full-screen present: `Flip`, again while `DDERR_WASSTILLDRAWING` |
| 0x41d6f0 | `Dd_BlitToWindow` | The windowed present: the back surface `Blt` (waiting) onto the window's client rectangle on the primary |
| 0x41cad0 | `Dd_RestoreSurfaces` | `Restore` on the primary, the back surface and every image surface (0x912f40, 24-byte entries); clears `g_surfacesLost` |

### Input

| Address | Our name | What it does |
|---|---|---|
| 0x41ddd0 | `Input_EndFrame` | The mouse position (client coordinates in a window) to 0x912878 / 0x91287c; the 256 key states (0x912a64: 1 pressed → 2 held, 3 released → 0); while typing (0x913564): Enter ends it (`Input_EndTyping` 0), Escape cancels (−1), Backspace removes a character, other keys add theirs (0x41dce0) to the buffer (0x912e38, length 0x912de0, room 0x912b64) |
| 0x41dda0 | `Input_EndTyping` | Ends typing and calls its callback (0x912de4) with 0 (Enter) or −1 (Escape) |
| 0x41d940 | `Input_MouseLook` | When set, the mouse's horizontal motion moves an int (0x912de8) and a float (0x912e28) within limits, the cursor re-centred (used by the game? to check) |
| 0x41db60 | `Input_MouseDelta` | When 0x912c78 is set: the mouse's offset from the window's centre (0x912e24, 0x912e20), the cursor re-centred |

### Sound (FMOD 3)

| Address | Our name | What it does |
|---|---|---|
| 0x401f80 | `Snd_Init` | Needs FMOD ≥ 3.71 ("FMOD Error: Wrong DLL Version"); a 5 MB memory pool (`FSOUND_SetMemorySystem`); `FSOUND_Init` 44,100 Hz, 64 channels; `Snd_LoadAll`, the effects' volume |
| 0x402020 | `Snd_Shutdown` | `Snd_FreeAll`, `Music_Stop`, `FSOUND_Close` |
| 0x401400 | `Snd_LoadAll` | Loads every `Audio/PP-*.ogg` into its global (the 106 names, one table) |
| 0x401a90 | `Snd_FreeAll` | Frees them |
| 0x401000 | `Snd_Load` | `FSOUND_Sample_Load`: 16-bit mono signed, no loop |
| 0x401020 | `Snd_LoadLoop` | The same, looping (the `*Loop.ogg` effects) |
| 0x401050 | `Snd_LoadSingle` | `Snd_Load` into a list of up to 32 samples that play one at a time (`Snd_Play` stops the last play first) |
| 0x401040 | `Snd_Free` | `FSOUND_Sample_Free` |
| 0x401270 | `Snd_PlayFree` | `FSOUND_PlaySound` on a free channel |
| 0x4012d0 | `Snd_Play` | Plays a sample; a single one stops its previous channel first |
| 0x401330 | `Snd_PlayTuned` | `Snd_Play` with a frequency, volume and pan (each skipped when negative); the channel returned |
| 0x401280 | `Snd_PlayEx` | Plays paused, sets the volume and pan (skipped when negative), unpauses; the channel returned |
| 0x4013d0 | `Snd_SetVolume` | `FSOUND_SetVolume` on a channel |
| 0x4013e0 | `Snd_Stop` | `FSOUND_StopSound` |
| 0x4013f0 | `Snd_SetFrequency` | `FSOUND_SetFrequency` |
| 0x401240 | `Snd_SetEffectsVolume` | Keeps it (0x433070), sets FMOD's effects master volume |
| 0x401250 | `Music_SetVolume` | Keeps it (0x433074), sets the song's |
| 0x4010b0 | `Music_Play` | A tune 0-14 → the order of `PP-RetroBlast.oxm` it starts at: 0→0, 1→80, 2→16, 3→100, 4→48, 5→64, 6→9, 7→12, 8→36, 9→88, 10→72, 11→1, 12→3, 13→5, 14→7. The song is loaded once (looping) and then only the order changes; the same tune again does nothing |
| 0x401210 | `Music_Stop` | Frees the song |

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
| 0x913540 | `g_surfacesLost` | Non-zero: the surfaces need restoring (`Game_Frame`) |
| 0x93fb14 | `g_ticks` | The frame's time step in 4 ms ticks (`Sys_TimeStep`) |
| 0x912894 | `g_ddraw` | The `IDirectDraw` |
| 0x912e08 | `g_primary` | The primary surface |
| 0x912c70 | `g_backBuffer` | The back surface the game draws into |
| 0x437800 | `g_song` | The music (`PP-RetroBlast.oxm`) |
