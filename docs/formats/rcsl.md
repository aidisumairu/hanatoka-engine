# `RCSL` compiled scripts (AirStrike engine)

The entities' behaviour (`scripts\…\*.scr`, named by an object definition's `script` or a map object's script): the
engine's own scripting language, SL, compiled to bytecode. Only the bytecode ships. One format and one virtual machine
in both engine branches (version 0x10 everywhere; AirStrike 3D's `SL_Execute` is the same code as AirStrike 3D II's).
Code: `modules/airstrike/script/` (`ScriptFile`, `ScriptDisassembler`, `ScriptBuiltins`, the interpreter
`ScriptMachine`, the maths built-ins); tools: `hanatoka-airstrike script <game folder> <path>` (a listing), `scripts
<game folder>` (every script checked) and `vm <game folder>` (every script's events run on stub engine built-ins).

Evidence: AirStrike 3D II's `SL_Load` (0x421f60), `SL_CreateThread` (0x421db0), `SL_Precache` (0x421ed0),
`SL_Execute` (0x41eb10), `SL_RunEntity` (0x41f130) and the event callers; AirStrike 3D's `SL_Execute` (0x419be0)
compared instruction by instruction ([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)). Checked on every script of
every install (2026-10-19): 339 in AirStrike 3D, 631 in AirStrike 3D II, 665 in Gulf Thunder all read to their last
byte; every operand, jump and call is in range and every name is one the branch knows. AirStrike 3D's objects and maps
name 5 scripts that don't exist (`scripts\cannon.scr`, `cannonbase.scr`, `j_cannon.scr`, `effects\boss_tank_expl1.scr`,
`items\i_help.scr`).

## File

All values little-endian. **Header**, 0x38 bytes:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | magic `RCSL` (else "File header corrupted.") |
| 0x04 | 4 | version: 0x10 (not checked) |
| 0x08 | 4 | CASH entries |
| 0x0c | 4 | DEFS entries |
| 0x10 | 4 | FUNC entries |
| 0x14 | 4 | DATA entries |
| 0x18 | 4 | data slots: the thread's variables, 4 bytes each |
| 0x1c | 4 | STRG size in bytes |
| 0x20 | 4 | CODE instructions |
| 0x24 | 5 × 4 | entry points (instruction index, −1 for none): spawn, main, damage, touch, callback |

Then **sections** until the end of the file, each a 4-byte tag and a 4-byte size. A known section is read by the header's
count, not by its size (the size only skips tags the loader doesn't know); in the data every size matches its count.
The order in the data is CASH, DEFS, FUNC, DATA, STRG, CODE, each only when not empty.

| Tag | Content |
|---|---|
| `CASH` | resources to look up at load: a type byte (0 object definition, 1 model, 2 texture, 3 sound; the data uses 0 and 3), a length byte, the name. Their handles are kept for the built-ins |
| `DEFS` | engine variables the script uses: a length byte and the name each (operand −1 − i) |
| `FUNC` | built-in functions the script calls: a length byte and the name each (call target −1 − i) |
| `DATA` | 8 bytes each: a 16-bit type, a 16-bit slot, a 32-bit value. Type 2: the slot starts with the value's bits; type 3: the slot starts with the address of slot `value` (references, arrays). Other types are ignored |
| `STRG` | the string pool: zero-terminated strings; scripts pass a string as its byte offset |
| `CODE` | 14 bytes per instruction |

Names resolve by name when the script is loaded: an unknown built-in logs "SL_GetExternFunc: Built-in function '%s' not
supported." and calls to it do nothing; an unknown engine variable resolves to nothing (using it would crash).

## Instructions

An instruction is an **opcode** (byte), **flags** (byte) and three 32-bit **operands a, b, c**.

**Operands** name a 4-byte cell: an index ≥ 0 is data slot s*n*; an index < 0 is engine variable −1 − *n* from DEFS,
resolved per player (each engine variable has an address for player 1 and one for player 2; the player of `self`
picks). Flag 0x01 / 0x10 makes a / b an **immediate** (the operand's own bits); flag 0x02 / 0x20 / 0x80 makes a / b / c a
**pointer**: the cell holds an address, follow it. Cells hold floats or raw addresses (entities, slots, arrays); the
compiler also stores raw integers (string offsets, counts) as immediates, recognisable as denormal floats.

Some opcodes take an operand raw instead (it is never resolved): a of `alloc`, `jmp`, `call`, `wait`; b of `index`,
`jnz`, `jz`.

| Op | Name | Effect |
|---|---|---|
| 0 | end | stop: returns 0 (main restarts from its entry next time) |
| 1 … 4 | mul, div, add, sub | c = a × b, a / b, a + b, a − b (floats) |
| 5, 6 | and, or | c = int(a) & int(b), int(a) \| int(b) (truncated to integers) |
| 7, 8 | lor, land | c = int(a) ≠ 0 or / and int(b) ≠ 0 (a first, short-circuit) |
| 9, 10 | eq, ne | c = int(a) == int(b), != (**compared as truncated integers**) |
| 11 … 14 | gt, lt, ge, le | c = a > b, a < b, a ≥ b, a ≤ b (floats; false when unordered) |
| 15 | not | c = int(a) == 0 |
| 16 | neg | c = −a |
| 17 | mov | **a = b** (the destination is a) |
| 18 | index | c = (raw) a + b × 4: the address of cell b from the address in a (fields, array elements) |
| 19, 20 | push, pop | the thread stack (512 cells): push a; b = pop. Overflow / underflow: "Script '%s': Thread stack overflow." / "underflow.", the game exits |
| 21 | alloc | c = malloc(a raw) (unused in the data) |
| 22, 23 | — | nothing |
| 24 | ret | return a (into the global return value): returns 1 |
| 25, 26 | jnz, jz | if a ≠ 0 (NaN counts as ≠ 0) / a == 0: jump b instructions from this one |
| 27 | jmp | jump a instructions from this one |
| 28 | call | a < 0: built-in FUNC[−1 − a]; a ≥ 0: the script function at instruction a, run to its end (nested `SL_Execute`). Then b = the return value |
| 29 | wait | a latent call: as `call`, then if the callee is done (a built-in sets the done flag, a script function returned with `ret`) or the thread's timer has run out, go on (timer = 0, b = the return value); otherwise yield and repeat the call next frame. Either way the thread's run ends for this frame |
| 30 | timer | the thread's timer = a (seconds; `wait` counts it down by the frame time) |

Comparison and logic results are 1.0 / 0.0. Unused in the data: 6, 21, 22, 23, 25. A run stops with "Script stall
detected." (the game exits) after 10,000 instructions without yielding.

## Threads and events

Each scripted entity has a **thread** (0x824 bytes): its script, the resolved DEFS and FUNC tables, the instruction
pointer, the stack, the string pool, the data slots (zeroed, then the DATA values), the code, the timer. The pointer
starts at the main entry.

The engine runs a thread for five **events**, with `self` = the entity:

| Entry | Event | When (AirStrike 3D II) |
|---|---|---|
| spawn | the entity is activated (also its attached children) | 0x40bee0; the score popup digits |
| main | every frame while active | the entity think (0x40cb30); it **resumes where it yielded**, and **restarts from its entry** once it ends (`end`) or returns (`ret`) |
| damage | after it lost health | 0x40b9e0 |
| touch | collision with a player or another entity; `other` = the other one | 0x40c120 |
| callback | another script's `callback(entity, msg, parm1, parm2)`; `cb_msg`, `cb_parm1`, `cb_parm2` | the `callback` built-in |

The four handlers run from their entry with slots s0 … s15 and the instruction pointer saved and restored around them
(a handler that yields loses its place).

**Built-in functions** take their arguments from the data slots s0, s1, … (the compiler moves them there before the
call), read through a global pointer to the thread's slots, and return a float in the global return value; latent ones
(`sleep`, the waypoint moves) report completion through a global done flag. E.g. `rotatez(speed)` adds speed × the
frame time to the entity's angle; `sleep` only clears the done flag, so `timer = t; wait sleep` waits t seconds.

**Engine variables** (DEFS): `self`, `other`, `cb_msg`, `cb_parm1`, `cb_parm2`, `player` (player1 / player2 in the
sequels), the player's `p_action`, `p_maxHealth` (sequels), `p_scores`, `p_lives`, `p_stars`, `p_speedfactor`,
`p_counter1` … `3`, `p_weapon`, the level's `l_night`, `l_water`, `l_waterlevel`, `frametime`, `time`, `camera`,
`cameramode` (sequels), `g_map_pos`, `g_damage_factor`, `g_health_factor`. Entity values are the address of the
entity's script block (entity + 0x84 in AirStrike 3D II); `index(self, n)` reaches its fields (e.g. n = 5: the position).

**Built-in functions**: 101 in the sequels, 85 in AirStrike 3D (the list, in table order, is in
`modules/airstrike/script/ScriptBuiltins.cpp`): maths (`random`, `sin`, `atan2`, `lerp`, `vec_*`, …), entities
(`create`, `remove`, `activate`, `AttachEntity`, `callback`, `move*`, `rotate*`, `RotateTo`, `MoveToNextWP`, …), combat
(`Shoot`, `Damage`, `RadialDamage`, `TraceLine`, `LockTarget`), the world (`TerrainHeight`, `WaterHeight`, `PlaceLight`,
`CameraQuake`, `StartSound`), the player (`G_AddPowerUp`, `G_AddMissiles`, `G_SetUpgrade`, …), the game
(`EndLevel`, `GameOver`, `RespawnPlayer`, `ShowTutorialHint`). Their behaviour is the next step (with the
interpreter).

## Details of the machine (2026-10-19)

From `SL_Execute` (0x41eb10), `SL_RunEntity` (0x41f130) and `SL_CreateThread` (0x421db0), as the interpreter
(`ScriptMachine`) does them:

- Operands are resolved before the opcode runs; an immediate is copied to a temporary, so writing to it is lost.
  Engine variables are resolved with the player of `self` (entity +0x80) read when a run starts.
- `push` stores, then counts: the overflow error comes when the count reaches 512 (511 cells usable).
- A `call` to a built-in the engine lacks does nothing, and b still gets the global return value (whatever was there).
- A script function call (`call` / `wait` with a ≥ 0) runs a nested `SL_Execute` from instruction a (its own 10,000
  steps); the caller's instruction pointer is put back afterwards.
- `wait`: the done flag is cleared, the callee runs; not done and the timer at 0: the thread waits for done forever
  (a NaN timer too); otherwise the timer counts down by the frame time and the wait ends at ≤ 0. When it ends, the
  instruction pointer moves on but the run still ends there (the next statement runs next frame). So a wait lasts
  whole frames, `timer 0.1` 7 at 60 fps (116.7 ms, the float steps) but 24 at 240 (100 ms): firing and timed events
  faster at higher rates. **Hanatoka** (user, 2026-10-26) ends a wait on the frame nearest its length at 60 fps (a tie
  the later one; `scriptTimerAt60`, ScriptThread::mTimer60), so it lasts the same at any frame rate; a wait of one 60
  fps frame or less (a per-frame yield), over a minute, or not a positive duration counts down as the original.
- The step limit counts executed instructions; the 10,000th that doesn't end the run is followed by the error.
- `SL_RunEntity` copies 16 slots whatever the script's slot count (Hanatoka gives every thread at least 16).
- Scripts touch only their slots, entity blocks and engine variables; a null entity plus a field offset (a `create`
  that failed, an empty `other`) crashes the original. Hanatoka's memory keeps 64 KB below the first cell so these
  fault too.
- Before a built-in call, if s0 == s1 == 1.0 then s0 = s1: no effect.

Over every install (`vm`, 2026-10-19), with the engine built-ins stubbed (done at once, returning 0): 611 of 631
scripts of AirStrike 3D II, 642 of 665 of Gulf Thunder and 337 of 339 of AirStrike 3D run their events without a
fault; every fault is a stub's 0 used as an entity (e.g. `create`'s result indexed at field 14).

**The FPU precision** (answered 2026-10-19). Direct3D 8 switches the x87 to 24-bit precision unless the device is
created with `D3DCREATE_FPU_PRESERVE`. The sequels' `CreateDevice` (0x42f971, from `R_Init`) passes only software or
hardware vertex processing (0x20 / 0x40, by the device's caps), so after `R_Init` **the sequels compute every float
operation in single precision** (what the interpreter assumes); AirStrike 3D's OpenGL build keeps the C runtime's 53
bits. It only changes results in the last bit of multi-step built-ins.

## The maths built-ins

AirStrike 3D II 0x41f290 … 0x41f7b0 (vectors and axes are addresses of 3 or 9 cells; angles in degrees):

| Built-in | Result |
|---|---|
| `random()`, `crandom()` | rand() / 32767; (rand() / 32767 − 0.5) × 2. `rand()` is the C runtime's (×214013 + 2531011, bits 16 … 30), seeded with `timeGetTime() & 0xFFFF` |
| `sin`, `cos`, `tan(a)` | of a × π / 180 |
| `atan(a)`, `atan2(y, x)` | in degrees |
| `abs`, `floor`, `fmod(a, b)`, `copysign(a, b)` | as the C functions |
| `floor2(a, b)` | a − fmod(a, b) |
| `min(a, b)` | b if b ≤ a or unordered, else a |
| `max(a, b)` | a if b < a, else b |
| `lerp(t, a, b)` | (b − a) × t + a |
| `vec_copy(from, to)`, `vec_add(a, b, out)`, `vec_sub(a, b, out)` | |
| `vec_ma(a, s, b, out)` | out = a + b × s |
| `vec_length(v)`, `vec_norm(v)` | the length; `vec_norm` normalises in place unless 0 and returns the old length |
| `vec_scale(v, s)`, `vec_setlen(v, l)` | in place; `vec_setlen` leaves a zero vector alone |
| `vec_toyaw(v)` | atan2(y, x) in 0 … 360, − 90; **x = 0 gives −90 whatever y is** |
| `vec_toangles(v, out)` | (−pitch, 0, yaw − 90), yaw and pitch in 0 … 360; straight up or down: pitch 90 / 270, yaw 0 |
| `ClearAxis(axis)` | identity |
| `AnglesToAxis(angles, axis)` | from (x, y, z) = (r, p, y): (cy·cp, sy·cp, sp), (sp·sr·cy − sy·cr, cy·cr + sy·sp·sr, −sr·cp), (−sr·sy − cy·sp·cr, cy·sr − sy·sp·cr, cp·cr) |
| `sleep()` | clears the done flag: `timer t; wait sleep` waits t seconds |
| `SetFlag(a, b)`, `ClearFlag(a, b)` | int(a) \| int(b), int(a) & ~int(b); they change nothing |

