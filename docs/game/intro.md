# The intros

What the games show before the main menu (read 2026-10-25 in AirStrike 3D II 2.51; the address list in
[../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md) "Intros and Settings.xml"). Built in `modules/airstrike/game/Intro`.

## The sequence

`G_StartIntros` (0x410530) builds a page list: per `<Intros>` entry of `data\Settings.xml`
([../formats/settings-xml.md](../formats/settings-xml.md)) a DivoGames page (`<BuiltIn name="DivoGames">`) or an image
page (`<Image>`; `<Video>` makes none), then in AirStrike 3D II the comic's four pages (`IntroPageStory1` … `4`).
AirStrike 3D and Gulf Thunder have the DivoGames page only (their executables have no Story classes). The shipped files
have one entry, `BuiltIn DivoGames`; their `Image` entries are disabled (`ImageTemp`), so Hanatoka builds no image page.

Each page has a clock from its start (the DivoGames page's from −0.5) run at a speed of 1; **each key or click
multiplies the speed by 4** (0x4110f0, 0x416041; Hanatoka: a gamepad press too). A page whose texture can't load is
skipped (its init fails). After the last page: the music stopped, the brightness back (it's 0.5, the image as it is,
during the intros), the main menu. No menu music plays during the intros (user, 2026-10-25, as the originals): Hanatoka
stops the background level's music when they start and starts it when they end. `-nointro` skips the intros (for
checks).

**Hanatoka's splash** (user, 2026-10-26; built): the engine's animated splash (`hanatoka::splash`, ported from the
user's Remotion project, drawn natively with its jingle) as a page after the original's developer / publisher pages
and before the rest: in all three games DivoGames, then Hanatoka (`Intro::Page::Hanatoka`, always, even without a
DivoGames entry), then (II) Story1 … 4. 4.5 s on its own clock: a fade in from black over 0.5 s with the animation and
the jingle from 0, the fade out to black over the last 0.5 s (the jingle's gain with it, stopped at the page's end);
a press doesn't speed it up but skips to its fade out (`Intro::splashEnd`: the clock + 0.5). It draws its whole frame
through the renderer (not the 2D layer, no brightness); `-nointro` skips it as well.

## The pages (800 × 600 2D layer)

- **DivoGames** (8 s; all three games the same): white; `gfx\logo.tga`'s symbol (u 0.7 … 1) widening from the centre
  over 2 s to 104 × 268 at (348, 166); from 2 s the lettering's two parts fading in by alpha over 2 s; from 7 s white
  over it all, opaque at 8.
- **Story1, Story2** (7 s each): black; eight pieces `gfx\ui\comix\intro\Frame#<n>_<row>_<column>.tga` at their own
  size, four columns 256 apart at y 150 and 406; fading in from white over 2 s; out from 5 s to 7 (Story1 to white,
  Story2 to black). Story1 starts `music\track02.mo3`.
- **Story3** (20 s): the top row's four pieces sliding up from y 200 as the black fades over 2 s; then groups fading in
  over a second at 3, 5, 10 and 12 s, each kept; black again from 18 s.
- **Story4** (11 s): eight pieces at y 90 and 346, from black over 2 s; two more fading in at 3 s; black from 9 s.

The pieces' places and times are in the address list.
