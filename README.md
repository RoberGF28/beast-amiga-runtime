# Shadow of the Beast Amiga runtime

A small, dedicated Amiga 500 runtime for Windows that plays your own copy of
*Shadow of the Beast* (Psygnosis, 1989) as a native program. It contains no game
data and needs no Kickstart ROM. The game plays exactly as it did on the Amiga; what differs
is the picture: 16:9, with the pictures of the intro redrawn in high resolution.

## Running

Put the WHDLoad archive (`.lha`) next to `beast.exe`, or drag it onto `beast.exe`.
The archive is read directly; there is nothing to unpack. `SDL2.dll` must stay next
to the exe.

## Controls

| Action                | Keyboard             | Gamepad            |
|-----------------------|----------------------|--------------------|
| Move, jump, crouch    | Arrow keys           | D-pad / left stick |
| Punch, kick, fire     | Space or Ctrl        | A, B, X, Y         |
| Use an exit           | Up                   | Up                 |
| Pause                 | P (fire continues)   | Start              |
| Give up this game     | Esc                  |                    |

| Key              | Runtime function                      |
|------------------|---------------------------------------|
| Enter            | Next intro picture; starts the game from the attract screen |
| F6 / F7          | Save / load the state (`beast.state`) |
| F9               | Save a numbered state (`zone_1.state`) |
| F10              | New or original graphics in the first zone |
| F8               | Restart from the intro                |
| F11, Alt+Enter   | Fullscreen                            |
| F12              | Screenshot (BMP)                      |
| Tab (hold), RB   | Fast forward                          |

## Loading

The last intro picture (red landscape, two beasts) waits for **fire**, as on the Amiga.
The original then takes about 21 seconds to fade its music and unpack the game. The
runtime skips through that music fade and through silent black loading screens. Nothing
else is sped up. Enter goes straight to the next picture of the intro and works on the red
landscape too; it does nothing while you play. Hold Tab to hurry anything else.

## Picture

Everything is 16:9, in the window and fullscreen. The game's 320 x 200 pixels fill it, which
makes them 11% wider than high; on a PAL television they were about 7% wider. Nothing is cut
off.

- The still pictures are replaced by new ones of up to 2560 x 1440: `presents.jpg`,
  `reflections.jpg`, `landscape.jpg`, `beast.jpg` (the title), `swamp.jpg` (the story),
  `bones.jpg` (the skeleton) and `well.jpg` (above the ladder). The
  runtime recognises the originals on the Amiga screen and follows their fades. The credits on the
  title and the story's running text are read from the Amiga screen and drawn with clean outlines.
  Delete a file to see the original picture, in plain pixels like the game.
- Changes go through black, so an original picture never shows before its new one. Outside the
  playing screens, one that the runtime does not know stays black for two and a half seconds, then it shows.
- `beast.jpg`, `swamp.jpg`, `bones.jpg` and `well.jpg` derive from the game's own pictures, so they are not in this repository.
- The first zone, the names that go by before a game and the shaft of the well are drawn again with new graphics and a wider 16:9 view if `zone1.pack` is next to
  the exe. The game itself runs unchanged: `src/remaster.cpp` reads what the Amiga is about to show
  and puts the matching picture in its place. The pack derives from the game, so it is not in this
  repository; `tools/zone1` makes it from your own saved states.

The new pictures were made with the scripts in `tools/pictures`; each says how to run it.
`scene.py` and `letters.py` make the first, `reflections.py` the second (both with Blender)
`landscape.py` the third, from a picture of the original screen, `titles.py` the title and the story,
and `stills.py` the skeleton and the well.

## How it works

- `m68k.cpp`: 68000 interpreter; its timing comes from its bus accesses.
- `amiga.cpp`, `blitter.cpp`: OCS chipset, one colour clock at a time (DMA slots,
  copper, bitplanes, sprites, blitter), the CIAs and the keyboard. PAL, 49.92 Hz.
- `paula.cpp`: the four sound channels and the A500's output filters.
- `whdload.cpp`: a replacement for the seven WHDLoad services the archive's loader
  calls.
- `lha.cpp`: the archive reader.
- `pictures.cpp`: recognises the intro's pictures and scales the new ones (`stb_image.h`,
  public domain, reads the JPEGs).
- `main.cpp`: the window, sound output and controls (SDL2).

The WHDLoad loader makes some changes of its own to the 1989 program: it loads from
files instead of floppies, passes the copy protection, corrects blitter timing, and
lets fire end the death sequence. Those stay. Its F1 infinite-energy cheat is blocked
and its changes for AGA Amigas are switched off, because this is an A500.

## Building

Run `build.ps1` (WinLibs MinGW-w64 GCC; SDL2 is fetched if it is missing).
`tools/probe.cpp` is a headless driver for testing, `tools/lhax.cpp` lists an archive.
