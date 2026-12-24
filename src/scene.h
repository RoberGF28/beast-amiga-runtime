// What the machine drew this frame, line by line, for a front end that wants to draw it again in
// its own way: where the bitplanes came from, the colours, the sprites, and the blitter's copies.
#pragma once
#include <cstdint>
#include <vector>

struct Scene {
    struct Sprite {
        bool on, attached;
        int16_t x;              // in the units of Line::left
        uint16_t data[2];       // the pixels of this line
    };
    struct Line {
        bool on;                // the bitplanes were fetched
        uint32_t pf[2];         // where they started: plane 1 and plane 2
        uint16_t con0, con1, con2, color[32];
        Sprite sprite[8];
    };
    struct Blit { uint32_t a, d; int16_t amod, dmod; uint16_t con0, con1, words, lines; };
    Line line[313];
    std::vector<Blit> blits;    // since the last clear()
};
