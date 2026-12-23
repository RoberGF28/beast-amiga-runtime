// Leaves two pictures of the original intro out: "An Amiga game by Reflections" and the red
// landscape that waits for fire. The machine still goes through them, but unseen, unheard and as
// fast as it can, and the runtime presses fire for the player.
#pragma once
#include <cstdint>

class Skip {
public:
    static const int CHECK = 8;             // while hidden, look at one frame in this many

    // Look at a new frame: `screen` is the top left of the visible part, 640 hires pixels wide.
    // `known` says that the picture is one to show; `frames` is how many have run since the last look.
    void update(const uint32_t* screen, int pitch, bool known, int frames);
    void restart() { *this = Skip(); }      // the machine starts from the intro
    void inGame() { restart(); intro = false; }     // a saved state was loaded

    bool hidden = false;                    // hurry through this
    bool blank() const { return hidden || dawn > 0; }       // show black
    bool fire() const { return hidden && red && held % 50 < 25; }

private:
    bool intro = true;                      // the red landscape has not been reached yet
    bool red = false, gaveUp = false;
    int held = 0;                           // frames hidden so far
    int dawn = 0;                           // > 0: a picture is fading in, too dark to tell which
};
