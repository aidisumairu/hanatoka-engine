# Ghidra projects with Hanatoka's names

The games' Ghidra projects live outside the repo (`E:\RE\hanatoka\`, one per executable version; never committed).
Their names come from the address lists in `docs/re/`, which stay the record: the `rea` MCP sessions are ephemeral,
so a name found there is written into the docs first, then applied here.

- `names.py`: a `docs/re/<title>.md` file's address rows as a names list (address, name, description; tab-separated)
- `HanatokaNames.java`: a Ghidra script that applies such a list (a function, made if Ghidra has none, or a label per
  address; the description as a plate comment) and names the script built-ins `SL_<name>` from the executable's own
  table

Projects: `airstrike-3d-ii` (`AirStrike3D II.exe` 2.51), `airstrike-3d-ii-gulf-thunder` (`AirStrike3D II - Gulf.exe`
2.71: the built-ins only so far), `airstrike-3d` (`AirStrike3D.orig.exe`, the January 2007 build) and
`airstrike-3d-october` (`AirStrike3D.exe`, the October build, 2026-10-26); `pizza-panic` (`PizzaPanic.exe` 1.02, 2026-10-28). `docs/re/airstrike-3d.md` covers both
AirStrike 3D builds: the rows tagged with a build hold in that build only, so give names.py the build's name
(`January` / `October`) for those two projects. Last applied 2026-10-26 (the AirStrike four), 2026-11-02 (`pizza-panic`, 446 names: functions, globals and the 106 sound samples).

Create a project (PowerShell; Ghidra 12.1, JDK 21):

    $env:JAVA_HOME = 'C:\Program Files\Eclipse Adoptium\jdk-21.0.12.101-hotspot'
    # (without a BOM: Windows PowerShell's > and Set-Content -Encoding utf8 add one, and the first address won't parse)
    [IO.File]::WriteAllLines('E:\RE\hanatoka\airstrike-3d-ii.names', [string[]](python tools/ghidra/names.py docs/re/airstrike-3d-ii.md), (New-Object Text.UTF8Encoding($false)))
    E:\Software\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat E:\RE\hanatoka airstrike-3d-ii `
        -import "games\AirStrike3DII\AirStrike3D II.exe" `
        -scriptPath tools\ghidra -postScript HanatokaNames.java E:\RE\hanatoka\airstrike-3d-ii.names

Update the names after the docs gained some (no new analysis; Ghidra closed):

    E:\Software\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat E:\RE\hanatoka airstrike-3d-ii `
        -process "AirStrike3D II.exe" -noanalysis `
        -scriptPath tools\ghidra -postScript HanatokaNames.java E:\RE\hanatoka\airstrike-3d-ii.names

Open them in the Ghidra GUI: File > Open Project > `E:\RE\hanatoka\airstrike-3d-ii.gpr`.
