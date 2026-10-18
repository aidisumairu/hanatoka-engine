# AirStrike 3D II — address list

Our names for functions and globals. Behaviour in our words; see [../reverse-engineering.md](../reverse-engineering.md)
for the rules. Gulf Thunder's executable is the same build; its addresses differ and get their own list when needed.

## v2.51 (`AirStrike3D II.exe`, SHA-1 `2a079c4a07b0265cf4e4823d937fe17cde9eb8dd`)

### File system ([../formats/apk.md](../formats/apk.md))

| Address | Our name | What it does |
|---|---|---|
| 0x406050 | `F_Init` | Logs "Initializing file system", mounts every `data\*.apk` through `F_LoadPackFile` (logging each file count, or "corrupted"), then sorts the pak table by file name, descending |
| 0x405f30 | `F_LoadPackFile` | Opens an archive (path in ECX), reads the 16-byte header and the 1,024-byte key, reads the directory and decrypts it with `F_Xor` from key index 0; at most 128 paks ("Too many paks"); returns the entry count, 0 on failure |
| 0x405ef0 | `F_Xor` | XORs a buffer (ECX) of ESI bytes with the key (argument), key index starting at EDI, modulo 1,024 |
| 0x406200 | `F_Shutdown` | Frees every pak's directory and closes its file |
| 0x406240 | `F_FOpen` | Opens a game file (path in ECX): the loose `data\<path>` first, else the first matching entry in pak order (path lower-cased, `/` → `\`, exact compare); returns a 16-byte handle (pak index or −1 for loose, entry index, position, FILE*); logs "File '%s' not found." |
| 0x406440 | `F_Locate` | For BASS: fills a record with the file to open, the offset and the size of a game file (paks first, else the loose path with offset and size 0) |
| 0x406600 | `F_Read` | Reads from a handle (count in EAX, handle in EBX): loose files straight; pak entries clamped to the entry's size and decrypted with `F_Xor` at the current position if flagged |

### Globals

| Address | Our name | What it is |
|---|---|---|
| 0x49f9f8 | `f_numPaks` | Number of mounted paks |
| 0x49fa00 | `f_paks` | The pak table, 128 records of 0x44C bytes: path (64), FILE* (+0x40), key (+0x44, 1,024), entry count (+0x444), directory (+0x448) |

### Other

| Address | Our name | What it does |
|---|---|---|
| 0x4156b0 | `Com_Printf` | The log (as AirStrike 3D's) |
