// The "Psygnosis presents" picture in high resolution. It finds the original picture on the Amiga
// screen by its looks, so the machine itself is not touched, and follows its position and fades.
#pragma once
#include <cstdint>
#include <vector>

class Presents {
public:
    static const int W = 320, H = 216;      // the part of the screen it covers, in lores pixels

    bool load(const std::vector<uint8_t>& jpeg);
    // Look at a new frame: `screen` is the top left of the visible part, 640 hires pixels wide.
    void update(const uint32_t* screen, int pitch);

    float blend = 0;                        // 0 original picture, 1 high resolution
    float light = 0;                        // brightness, 1 when the original is fully faded in
    int dx = 0, dy = 0;                     // where the original is, against the stored picture

    // The picture at w x h, 0xFFRRGGBB, averaged down so that fine detail does not shimmer.
    std::vector<uint32_t> scaled(int w, int h) const;

private:
    bool match(const uint32_t* screen, int pitch, float& gain);
    int iw = 0, ih = 0;
    std::vector<uint8_t> rgb;
};
