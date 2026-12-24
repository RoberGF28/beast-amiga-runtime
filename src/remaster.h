// Draws the first zone again with redrawn graphics. The game runs as always: this only reads what
// the machine was going to show (Scene) and puts the matching picture from the pack in every
// place, in a true 16:9 view with more scenery at both sides. Any graphic that the pack does not
// have is drawn with its own pixels, and a screen it does not know is left to the plain picture.
#pragma once
#include <cstdint>
#include <map>
#include <vector>
#include "amiga.h"

class Remaster {
public:
    bool load(const std::vector<uint8_t>& pack);        // slow: decodes every picture
    bool ready() const { return n > 0; }
    void follow(const Amiga& m, Scene& s);                     // after every frame: takes the blits
    void forget() { for (auto& o : objects) o.clear(); }
    bool draw(const Amiga& m, const Scene& s);          // false: not a screen it knows
    int width() const { return viewW * n; }
    int height() const { return 200 * n; }
    std::vector<uint32_t> out;                          // 0xFFRRGGBB
    bool title = false;                                 // the last draw showed the names before a game
    int unknown = 0;                                    // graphics without a picture in the last draw

private:
    struct Image { int w = 0, h = 0; std::vector<uint32_t> px; };       // premultiplied alpha
    struct Tint { bool plain = true, solid = false; int gain[3] = {256, 256, 256}; uint32_t color = 0; };
    struct Column { uint16_t pal[7]; Image img; };
    struct Object { uint32_t base, plane, stride; uint64_t hash; uint16_t pal[7]; Image img; };
    struct Figure { std::vector<uint64_t> keys; int rows; uint16_t pal[15]; Image img; };
    struct Placed { uint32_t a, d, plane; int stride, words, lines, shift; };
    struct Item {                                       // something to draw in this frame
        const Image* img; Tint tint; int x, y, w, h, sx, sy, layer, alpha;     // lores units; layer: see draw()
    };

    bool isZone(const Amiga& m, const Scene& s) const;
    bool isWell(const Amiga& m, const Scene& s);
    static uint64_t hash(const Amiga& m, uint32_t a, uint32_t bytes, uint64_t h);
    static Tint tint(const uint16_t* now, const uint16_t* ref, int count);
    void span(uint32_t* o, const uint32_t* s, int count, const Tint& t, int alpha) const;
    Image* scratch(int w, int h);
    int fade(int x, int w) const;

    int n = 0, viewX = 0, viewW = 0;
    uint64_t backHash = 0, fenceHash = 0;
    Image back, fence;
    Image heaven, titles, well;                            // may be missing
    uint16_t skyPal[200] = {};
    std::vector<uint64_t> titleHash;
    uint16_t wellPal[7] = {};
    int wellFrom = 0, wellRow = 0, wellX = 0;           // first byte of a line it takes; where it is now
    std::vector<uint64_t> wellHash;                     // one for each of its rows
    std::multimap<uint64_t, int> wellRows;
    uint16_t backPal[200][6] = {};
    uint16_t fencePal[7] = {};
    std::map<uint64_t, std::vector<Column>> columns;
    std::vector<Object> known;
    std::vector<Figure> figures;
    std::multimap<uint64_t, std::pair<int, int>> byKey; // sprite data -> figure, column
    std::vector<Placed> objects[2];                     // what each of the two buffers holds
    long world = 0;                                     // how far the level had scrolled
    std::vector<Item> items;
    std::vector<Image> made;                            // plain-pixel pictures of this frame
    size_t used = 0;
};
