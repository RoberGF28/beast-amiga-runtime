# Shadow of the Beast Amiga runtime

A small, dedicated Amiga 500 runtime for Windows that plays your own copy of
*Shadow of the Beast* (Psygnosis, 1989) as a native program. It contains no game
data and needs no Kickstart ROM. The game plays exactly as it did on the Amiga; what differs
is the picture: 16:9, in high resolution, with the pictures of the intro redrawn.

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
| F6 / F7          | Save / load the state (`beast.state`) |
| F8               | Restart from the intro                |
| F11, Alt+Enter   | Fullscreen                            |
| F12              | Screenshot (BMP)                      |
| Tab (hold), RB   | Fast forward                          |

## Loading

The last intro picture (red landscape, two beasts) waits for **fire**, as on the Amiga.
The original then takes about 21 seconds to fade its music and unpack the game. The
runtime skips through that music fade and through silent black loading screens. Nothing
else is sped up. Hold Tab to hurry the rest of the intro.

## Picture

Everything is 16:9, in the window and fullscreen. The game's 320 x 200 pixels fill it, which
makes them 11% wider than high; on a PAL television they were about 7% wider. Nothing is cut
off.

- The game is redrawn in high resolution as it plays: `hires.cpp` turns the steps of the
  pixels into clean edges and lets neighbouring shades run into each other.
- Three pictures of the intro are replaced by new ones of up to 2560 x 1440: `presents.jpg`,
  `reflections.jpg` and `landscape.jpg`. The runtime recognises the originals on the Amiga
  screen and follows their fades. Delete a file to see the original picture, drawn like the
  game.
- Changes go through black, so an original picture never shows before its new one.

The new pictures were made with the scripts in `tools/pictures`; each says how to run it.
`scene.py` and `letters.py` make the first, `reflections.py` the second (both with Blender)
and `landscape.py` the third, from a picture of the original screen.

## How it works

- `m68k.cpp`: 68000 interpreter; its timing comes from its bus accesses.
- `amiga.cpp`, `blitter.cpp`: OCS chipset, one colour clock at a time (DMA slots,
  copper, bitplanes, sprites, blitter), the CIAs and the keyboard. PAL, 49.92 Hz.
- `paula.cpp`: the four sound channels and the A500's output filters.
- `whdload.cpp`: a replacement for the seven WHDLoad services the archive's loader
  calls.
- `lha.cpp`: the archive reader.
- `hires.cpp`: redraws the screen in high resolution.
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
