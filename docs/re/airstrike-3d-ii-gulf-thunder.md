# AirStrike 3D II: Gulf Thunder — address list

Our names per executable build; behaviour in our words (rules: [../reverse-engineering.md](../reverse-engineering.md)).
The build is AirStrike 3D II's engine with the game's own data and look, so each function is listed with its
AirStrike 3D II counterpart ([airstrike-3d-ii.md](airstrike-3d-ii.md), where the names and descriptions are).

## 2.71 (`AirStrike3D II - Gulf.exe`, SHA-1 `d503799a2f68570229d90510bca62cb29d452ad2`)

Paired 2026-10-24: by their code with the addresses masked (unique matches), then through the calls of paired
functions, each pair of the menus checked by its code. "Same code": identical once the addresses are mapped;
"differs": the differences are in [../game/menus.md](../game/menus.md) "Gulf Thunder's menus".

| Address | Our name | Its AirStrike 3D II counterpart |
|---|---|---|
| 0x401b80 | `Sys_LoadSettings` | II 0x401b90; differs |
| 0x404040 |  | II 0x404040; differs |
| 0x4057c0 |  | II 0x405860; same code |
| 0x405aa0 |  | II 0x405b40; same code |
| 0x405be0 |  | II 0x405c80; same code |
| 0x406940 | `G_LoadBin` | II 0x4069e0; differs |
| 0x406bd0 | `G_SaveGameBin` | II 0x406c70; differs |
| 0x4077b0 |  | II 0x407850; same code |
| 0x407920 | `M_DrawHelicopterPreview` | II 0x4079c0; same code |
| 0x40abe0 | `HUD_Draw` | II 0x40ac80; same code |
| 0x40ac20 | `G_LoadComic` | II 0x40acc0; differs: one comic of eight, `gfx\ui\comix\loading1_<row 0, 1>_<column 0 … 3>` (0x436e70) into 0x4bfe9c … 0x4bfeb8; the progress 0x4bfe74 (read 2026-10-25) |
| 0x40acb0 | `G_DrawLoading` | II 0x40adf0; differs: unless 0x5410e2, white at alpha 207, blended, two rows at y 65 and 321: (256 × c, y) 256 square, the fourth 64 wide (UV 1/128 … 0.992); then the menus' backdrop (0x429b00, white); the bar light grey (0xffbfbfbf) at (340, 575); the level's name (the level record +0x10) centred at (400, 550) orange, "Loading" at (260, 571) light grey |
| 0x40d3a0 | `G_FindLevel` | II 0x40d410; same code |
| 0x40e5f0 | `G_Teardown` | II 0x40e660; same code |
| 0x40f6e0 |  | II 0x410cb0; same code |
| 0x40f700 | `G_RestartLevel` | II 0x410cd0; same code |
| 0x40f7f0 | `G_NewGame` | II 0x410dc0; same code |
| 0x40f8a0 | `SL_GameOver` | II 0x410e70; same code |
| 0x40f8e0 | `G_Init` | II 0x410eb0; same code |
| 0x40f9e0 |  | II 0x410fb0; same code |
| 0x40fa22 |  | II 0x410ff2; same code |
| 0x40fad0 | `MW_CharTyped` | II 0x4110a0; same code |
| 0x40fb20 |  | II 0x4110f0; differs |
| 0x40fdc0 | `UI_MouseMove` | II 0x411390; same code |
| 0x412320 | `G_StartingUpgrades` | II 0x4138f0; differs |
| 0x412ab0 |  | II 0x414080; differs |
| 0x412f70 | `G_CarryOver` | II 0x414540; same code |
| 0x413000 | `G_Rank` | II 0x4145d0; same code |
| 0x413040 | `G_CheckTopScore` | II 0x414610; same code |
| 0x4130f0 | `G_InsertTopScore` | II 0x4146c0; differs |
| 0x414750 | `MainWndProc` | II 0x415d20; differs |
| 0x415130 | `Joy_Pov` | II 0x416700; same code |
| 0x4154b0 | `Joy_Frame` | II 0x416a80; same code |
| 0x4158e0 | `AnglesToAxis` | II 0x416eb0; same code |
| 0x4163a0 | `R_SetColor` | II 0x417970; same code |
| 0x416420 | `R_Add2DQuad` | II 0x4179f0; same code |
| 0x4164c0 |  | II 0x417a90; same code |
| 0x416590 |  | II 0x417b60; same code |
| 0x416690 | `R_Add2DPicture` | II 0x417c60; same code |
| 0x416780 | `R_Add2DFill` | II 0x417d50; differs |
| 0x4167f0 |  | II 0x417dc0; differs |
| 0x420720 | `SL_FreeAll` | II 0x421ce0; same code |
| 0x420f30 | `S_SetVolumes` | II 0x4224f0; same code |
| 0x4211a0 |  | II 0x422760; same code |
| 0x4211d0 | `S_Update` | II 0x422790; same code |
| 0x4212c0 | `S_ChangeMusic` | II 0x422880; same code |
| 0x4216f0 |  | II 0x422cb0; same code |
| 0x4218f0 |  | II 0x422eb0; same code |
| 0x421a90 |  | II 0x423050; differs |
| 0x421bf0 |  | II 0x4231b0; differs |
| 0x421c63 |  | II 0x423223; differs |
| 0x421ef0 |  | II 0x4234b0; same code |
| 0x421fa0 | `UI_KeyName` | II 0x423560; same code |
| 0x422070 |  | II 0x423630; same code |
| 0x4220f0 |  | II 0x4236b0; same code |
| 0x422110 |  | II 0x4236d0; differs |
| 0x422300 |  | II 0x4238c0; same code |
| 0x422370 |  | II 0x423930; same code |
| 0x422440 |  | II 0x423a00; differs |
| 0x422500 |  | II 0x423ac0; differs |
| 0x4226e0 |  | II 0x423ca0; differs |
| 0x4227f0 |  | II 0x423d90; differs |
| 0x422860 | `UI_DrawLabel` | II 0x423e00; differs |
| 0x4228a0 |  | II 0x423e40; differs |
| 0x422950 |  | II 0x423f00; differs |
| 0x422be0 |  | II 0x424300; same code |
| 0x422c50 |  | II 0x424370; same code |
| 0x422e80 |  | II 0x4245a0; differs |
| 0x423080 |  | II 0x424800; same code |
| 0x4230f0 |  | II 0x424870; same code |
| 0x423120 |  | II 0x4248a0; differs |
| 0x423430 |  | II 0x424bb0; differs |
| 0x423880 |  | II 0x425020; same code |
| 0x423960 |  | II 0x425100; same code |
| 0x423ab0 |  | II 0x425250; differs |
| 0x423b30 |  | II 0x4252d0; differs |
| 0x423bd0 |  | II 0x4253c0; same code |
| 0x423cc0 |  | II 0x4254b0; same code |
| 0x424510 |  | II 0x425d00; same code |
| 0x424560 | `R_DrawText` | II 0x425d50; same code |
| 0x424a40 | `R_DrawTextShadow` | II 0x426230; same code |
| 0x424bf0 | `R_DrawDigits` | II 0x4263e0; same code |
| 0x424d80 | `UI_DrawMenu` | II 0x426570; differs |
| 0x4252f0 | `UI_DrawPanel` | II 0x426ae0; differs |
| 0x425c50 |  | II 0x427630; differs |
| 0x425e80 |  | II 0x427860; same code |
| 0x425f60 |  | II 0x427940; same code |
| 0x426040 |  | II 0x427a20; differs |
| 0x4260b5 |  | II 0x427a95; differs |
| 0x426111 |  | II 0x427af1; differs |
| 0x426150 |  | II 0x427b30; same code |
| 0x426180 |  | II 0x427b60; differs |
| 0x4263d0 |  | II 0x427db0; differs |
| 0x426560 | `M_LevelDone` | II 0x427f40; differs |
| 0x4265d0 |  | II 0x427fb0; same code |
| 0x426620 |  | II 0x428000; differs |
| 0x4266c0 | `M_BuildQuitMenu` | II 0x428090; same code |
| 0x426770 |  | II 0x428140; same code |
| 0x4267c0 |  | II 0x428190; same code |
| 0x4267f0 | `M_GameDoneText` | II 0x4281c0; same code |
| 0x426a60 |  | II 0x428430; same code |
| 0x426ff0 |  | II 0x4289c0; differs |
| 0x4270f0 |  | II 0x428ac0; same code |
| 0x427190 |  | II 0x428b60; same code |
| 0x4271c0 |  | II 0x428b90; differs |
| 0x4273e0 |  | II 0x428db0; differs |
| 0x427540 |  | II 0x428f10; same code |
| 0x4275e0 |  | II 0x428fb0; differs |
| 0x427820 |  | II 0x4291f0; differs |
| 0x427b70 |  | II 0x429530; differs |
| 0x427e10 |  | II 0x4297d0; same code |
| 0x427e40 | `M_BackEvent` | II 0x429800; same code |
| 0x427e60 |  | II 0x429820; same code |
| 0x427ed0 |  | II 0x429890; differs |
| 0x427f90 |  | II 0x429950; differs |
| 0x428210 |  | II 0x429bd0; differs |
| 0x428430 |  | II 0x429f60; differs |
| 0x4286b0 |  | II 0x42a1e0; differs |
| 0x4287b0 |  | II 0x42a2e0; differs |
| 0x428a20 |  | II 0x42a550; differs |
| 0x428bb0 |  | II 0x42a6e0; differs |
| 0x428c90 |  | II 0x42a7b0; differs |
| 0x428d60 |  | II 0x42a880; same code |
| 0x428da0 |  | II 0x42a8c0; differs |
| 0x428de9 |  | II 0x42a909; differs |
| 0x428e80 |  | II 0x42a9a0; same code |
| 0x428ec0 |  | II 0x42a9e0; differs |
| 0x428f00 |  | II 0x42aa20; differs |
| 0x429070 |  | II 0x42ab90; same code |
| 0x4290e0 | `UI_UpdateFocus` | II 0x42ac00; same code |
| 0x4291d0 | `UI_ItemAtMouse` | II 0x42acf0; same code |
| 0x429220 | `UI_PlaceItem` | II 0x42ad40; same code |
| 0x429290 | `UI_AddItem` | II 0x42adb0; same code |
| 0x429370 | `UI_FocusNext` | II 0x42ae90; same code |
| 0x429440 |  | II 0x42af60; differs |
| 0x4296d0 | `UI_Init` | II 0x42b1f0; differs |
| 0x4297b0 | `UI_PushMenu` | II 0x42b2c0; same code |
| 0x429830 | `UI_PopMenu` | II 0x42b340; same code |
| 0x4298b0 | `UI_Frame` | II 0x42b3c0; same code |
| 0x429b00 |  | II 0x42b610; its own (the backdrop) |
| 0x42a060 | `M_MainMenuEvent` | II 0x42b7c0; differs |
| 0x42a130 |  | II 0x42b890; same code |
| 0x42a160 |  | II 0x42b8c0; differs |
| 0x42a200 | `UI_BuildMenus` | II 0x42b950; differs |
| 0x42a4a0 |  | II 0x42bc10; same code |
| 0x42a4d0 |  | II 0x42bc40; same code |
| 0x42a500 |  | II 0x42bc70; differs |
| 0x42a560 | `M_BuildNameEntry` | II 0x42bcd0; differs |
| 0x42a630 |  | II 0x42bda0; same code |
| 0x42a830 |  | II 0x42bfa0; same code |
| 0x42ab00 |  | II 0x42c270; same code |
| 0x42ac60 |  | II 0x42c3d0; same code |
| 0x42ad30 |  | II 0x42c4a0; same code |
| 0x42adf0 |  | II 0x42c560; same code |
| 0x42af20 | `M_BindMouseButton` | II 0x42c690; same code |
| 0x42af90 |  | II 0x42c700; differs |
| 0x42b0f0 |  | II 0x42c860; differs |
| 0x42b160 |  | II 0x42c8d0; differs |
| 0x42b5c0 |  | II 0x42cd30; same code |
| 0x42c0d0 | `M_StartMenuEvent` | II 0x42d7b0; same code |
| 0x42c160 |  | II 0x42d840; differs |
| 0x42c1d0 | `M_BuildStartMenu` | II 0x42d8b0; differs |
| 0x42c780 |  | II 0x42de60; same code |
| 0x42c7d0 |  | II 0x42deb0; differs |
| 0x42c9f0 |  | II 0x42e0d0; differs |
| 0x42cae0 | `R_Draw2DQuad` | II 0x42e1c0; same code |
| 0x42f060 | `R_AddEntity` | II 0x430740; differs |
| 0x42f2d0 | `R_Draw2D` | II 0x4309b0; same code |
| 0x42f340 | `R_SetupScene` | II 0x430a20; same code |
| 0x42f720 | `R_BeginFrame` | II 0x430e00; same code |
| 0x434510 | `R_Set2DTwoStages` | II 0x435bf0; same code |
| 0x40ece0 / 0x40ed10 / 0x40ed30 | `IntroPageDivoGames_Init` / `IntroPageDivoGames_Done` / `IntroPageDivoGames_Draw` | II 0x40ed10 / 0x40ed40 / 0x40ed60; the same values (no comic pages: the Story classes absent, read 2026-10-25) |
| 0x42a180 | (the main menu's version and copyright) | II 0x42b8c0's; the same places (20 / 780, 580), flags and grey |
| 0x42c470 | (the tutorial tip's frame) | II 0x42db70; the lines in its red (0xff0000ff), the same layout |
| 0x427820 / 0x407920 | (Choose Helicopter's frame, its 3D preview) | II 0x4291f0 / 0x4079c0: the same numbers (read 2026-10-26); the name, Speed and Armor in its light grey |
