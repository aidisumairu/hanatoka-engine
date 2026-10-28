# `wordlist.txt` (Pizza Panic)

The game's text, made to be translated: one line per text, a reference name and the text, both in double quotes, then
an optional `//` comment. Reader: `modules/pizzapanic/formats/WordList.h`; tool: `hanatoka-pizzapanic words <game
folder>` (the texts by number).

Evidence: `Game_LoadWords`, `Words_Load` (0x4020a0, 0x41bcd0; [../re/pizza-panic.md](../re/pizza-panic.md)), loaded
once at start-up by `Game_RegisterTypes`. Checked on 1.02's file (2026-10-28): 165 texts.

## Reading

Byte by byte: each `"` opens a string or closes the open one, wherever it stands (a quote inside a comment would shift
every pair after it: the file's header asks translators not to use quotes). Of the strings closed, every second one
(the right column) is added to the word list, in order; the left column is never kept, so a text is found by its
number, not by its name. A string still open at the end of the file is dropped; lines without quotes (the header, the
trial's texts at the end of 1.02's file) are ignored. The game's buffer is 1,024 bytes, unchecked.

The texts are Latin-1 bytes as written (the file is CRLF; the English one is plain ASCII), drawn with the game's own
font. In a text, `@` is a line break and `%d` / `%s` are filled in (`printf`).

## 1.02 (English)

Text 0 is the version shown (`v1.02`), 1 the trial's; then the play messages (2 `PLAYER HIT`, 3 `EARN AT LEAST $%d`,
…), the pause menu, the level summary, the profiles and tooltips, the shop, and last the level and race names (… 164
`Spinach Race`). Which number each screen uses is read with its code (P4, P5).
