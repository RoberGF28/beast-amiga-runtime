# Shadow of the Beast Amiga runtime

A small, dedicated Amiga 500 runtime for Windows that plays your own copy of
*Shadow of the Beast* (Psygnosis, 1989) as a native program. It contains no game
data and needs no Kickstart ROM. The game runs unmodified in look and play:
no filters, no effects, no cheats.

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
runtime skips through that music fade and through silent black loading screens, so it
takes about 4 seconds. Nothing else is sped up. Hold Tab to hurry the rest of the intro.

## How it works

- `m68k.cpp`: 68000 interpreter; its timing comes from its bus accesses.
- `amiga.cpp`, `blitter.cpp`: OCS chipset, one colour clock at a time (DMA slots,
  copper, bitplanes, sprites, blitter), the CIAs and the keyboard. PAL, 49.92 Hz.
- `paula.cpp`: the four sound channels and the A500's output filters.
- `whdload.cpp`: a replacement for the seven WHDLoad services the archive's loader
  calls.
- `lha.cpp`: the archive reader.
- `main.cpp`: the window, sound output and controls (SDL2).

The WHDLoad loader makes some changes of its own to the 1989 program: it loads from
files instead of floppies, passes the copy protection, corrects blitter timing, and
lets fire end the death sequence. Those stay. Its F1 infinite-energy cheat is blocked
and its changes for AGA Amigas are switched off, because this is an A500.

## Building

Run `build.ps1` (WinLibs MinGW-w64 GCC; SDL2 is fetched if it is missing).
`tools/probe.cpp` is a headless driver for testing, `tools/lhax.cpp` lists an archive.
