# Shadow of the Beast Amiga runtime

A small, dedicated Amiga 500 runtime for Windows that plays your own copy of
*Shadow of the Beast* (Psygnosis, 1989) as a native program. It contains no game
data and needs no Kickstart ROM. The game runs unmodified in look and play:
no filters, no effects, no cheats. What differs is the 16:9 picture and the intro: the
"Psygnosis presents" picture is redrawn in high resolution and two others are left out.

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

Two pictures of the original intro are left out: "An Amiga game by Reflections" and the
red landscape with two beasts, where the Amiga waited for **fire**. The runtime recognises
them, keeps the screen black, hurries through and presses fire itself, so the game starts
on its own. The original then takes about 21 seconds to fade its music and unpack the game;
the runtime skips through that too, and through silent black loading screens. Nothing else
is sped up. Hold Tab to hurry the rest of the intro.

## Picture

The game's 320 x 200 pixels fill a 16:9 picture, in the window and fullscreen. That makes
them 11% wider than high; on a PAL television they were about 7% wider. Nothing is cut off.

## The opening picture

`presents.jpg` (2560 x 1728) replaces the original "Psygnosis presents" picture. The runtime
recognises the original on the Amiga screen, draws the new one in its place and follows
its fades; the game itself is not changed. Delete `presents.jpg` to see the original.
It was made with the scripts in `tools/presents`: `scene.py` renders the owl, ring and
sphere with Blender, `letters.py` draws the lettering.

    pip install bpy numpy pillow scipy
    python tools/presents/scene.py work 2560 96
    python tools/presents/letters.py work assets/presents.jpg

## How it works

- `m68k.cpp`: 68000 interpreter; its timing comes from its bus accesses.
- `amiga.cpp`, `blitter.cpp`: OCS chipset, one colour clock at a time (DMA slots,
  copper, bitplanes, sprites, blitter), the CIAs and the keyboard. PAL, 49.92 Hz.
- `paula.cpp`: the four sound channels and the A500's output filters.
- `whdload.cpp`: a replacement for the seven WHDLoad services the archive's loader
  calls.
- `lha.cpp`: the archive reader.
- `presents.cpp`: recognises the opening picture and scales its replacement
  (`stb_image.h`, public domain, reads the JPEG).
- `skip.cpp`: recognises the two intro pictures that are left out.
- `main.cpp`: the window, sound output and controls (SDL2).

The WHDLoad loader makes some changes of its own to the 1989 program: it loads from
files instead of floppies, passes the copy protection, corrects blitter timing, and
lets fire end the death sequence. Those stay. Its F1 infinite-energy cheat is blocked
and its changes for AGA Amigas are switched off, because this is an A500.

## Building

Run `build.ps1` (WinLibs MinGW-w64 GCC; SDL2 is fetched if it is missing).
`tools/probe.cpp` is a headless driver for testing, `tools/lhax.cpp` lists an archive.
