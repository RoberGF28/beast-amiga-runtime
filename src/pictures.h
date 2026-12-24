// The still pictures around the game in high resolution. The original ones are recognised on the
// Amiga screen by their looks, so the machine itself is not touched. What the player sees changes
// only through black: neither an original picture nor a half-drawn one is ever shown.
#pragma once
#include <cstdint>
#include <vector>

class Pictures {
public:
    static const int COUNT = 7;
    static const char* const FILES[COUNT];
    bool load(int n, const std::vector<uint8_t>& jpeg);     // one that is missing is not replaced

    // Look at a new frame: `screen` is the top left of the visible part, 640 hires pixels wide;
    // playing: it is laid out like the game's.
    void update(const uint32_t* screen, int pitch, bool playing);
    void restart() { reset(); intro = true; }               // the machine starts from the intro
    void inGame() { reset(); intro = false; veil = 1; }     // a saved state was loaded

    // On to the next picture: black until there is one, or the game. The machine has to run on fast
    // meanwhile, and to get the fire button for as long as the old one is there.
    void skip();
    void stay() { passing = NONE; }
    bool skipping() const { return passing != NONE; }
    bool wantsFire() const { return skipping() && there; }

    int shown = -1;                         // the picture to show instead of the Amiga's, or -1
    float light = 0;                        // its brightness, 0 to 1
    float veil = 0;                         // brightness of the Amiga's own screen when shown < 0

    // Picture n, h pixels high (w is set), 0xFFRRGGBB, averaged down so that fine detail does not shimmer.
    std::vector<uint32_t> scaled(int n, int h, int& w) const;

    // What the original writes over the shown picture, redrawn for one of w x h pixels: `rows` lines
    // from `top` on, 0xAARRGGBB (not premultiplied). False if this picture has no text.
    bool text(int w, int h, std::vector<uint32_t>& out, int& top, int& rows);
    bool textChanged = false;

private:
    void read(const uint32_t* screen, int pitch, double gain);
    void reset() { shown = -1; light = veil = 0; dawn = 50; held = strange = 0; passing = NONE; letters.clear(); }
    struct Image { int w = 0, h = 0; std::vector<uint8_t> rgb, art; } img[COUNT];
    enum { NONE = -1, UNKNOWN = -2 };
    int passing = NONE;                     // the picture that is being skipped
    bool there = false, gone = false;
    bool intro = true;                      // the game has not started yet
    int dawn = 50;                          // > 0: after black, too dark to tell what is coming
    std::vector<uint32_t> letters;          // the text's pixels, 320 x 200, 0 where there is none
    int strange = 0;                        // frames of something unknown before the game
    int held = 0;                           // frames spent on something that is nearly a picture
};
