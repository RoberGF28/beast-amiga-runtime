# The first zone's new graphics

`zone1.pack` is made from the game's own memory, so it is not in the repository. To make it, from
saved states of the zone (F9 in the game) in a working folder `z/` as `1.state`, `2.state`...:

1. Build `collect.cpp`, `layout.cpp` and `check.cpp` with the emulator (`src/amiga.cpp`,
   `blitter.cpp`, `m68k.cpp`, `paula.cpp`, `whdload.cpp`, `lha.cpp`; `check` also needs
   `remaster.cpp` and `pictures.cpp`).
2. `layout 1.state 3 0 q1` writes the screen's layout; `collect STATE FRAMES SEED eN MODE` plays by
   itself and writes every figure, object and piece of level it sees to the folder `eN` (1 to 16).
3. `python3 packer.py` makes `raw.pack`, with the original pixels. `check raw.pack STATE FRAMES SEED
   MODE` draws with it and compares every pixel with the emulator's picture.
4. `python3 hd.py 0 1` draws everything larger (Real-ESRGAN models for ncnn in
   `$ZONE_WORK/sr/m/models`; leaves, clouds, grass, moon and airships are painted by `leaf.py` and
   `paint2.py`), and `python3 hd.py pack zone1.pack` puts it together at six times
   the original size. `refine.py` gives every figure its outline: smooth, without the steps of the
   original pixels, and with thin parts such as claws kept. `potions.py` holds the two bottles that only
   the first screen of a game shows.

The look comes from one example picture of the zone, `ref.jpg` (not in the repository):

5. `register.py` and `align.py` find where each strip of the game's background lies in it.
   `python3 example.py` takes it apart into sky, clouds, mountains, grass and wall and makes up what
   stood behind the figures. `python3 actors.py` cuts out the monster and the hero; `actors_lib.py`
   paints their other poses with pieces of those two.
6. `extra.py` draws the display's figures, the moon and the names shown before a game
   (`python3 extra.py titles`). `shaft.cpp`, `shaft.py` and `shaftart.py` put the well's shaft together
   and enlarge it. Run them before `hd.py pack`.
