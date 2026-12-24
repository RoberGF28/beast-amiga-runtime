#include "remaster.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <thread>
#include "ident.h"
#define STBI_NO_STDIO
#include "stb_image.h"

// Where the zone keeps its things.
static const uint32_t BUFFER[2] = {0x5BAC0, 0x67FA0};               // foreground, 84 bytes a line
static const uint32_t PLANE = 0x41A0, BACK = 0x74480, BACK_PLANE = 0x3E80;
static const uint32_t MAP_PTR = 0x382BE, TILES = 0x46300, EMPTY = 0x37CFC;
static const uint32_t MAP = 0x44E00, MAP_END = 0x456C0;               // the level, seven bytes a column
static const int TOP = 44, FENCE = 175;                             // first line; row of the wall
static const int LEFT = 0x90, SHOWN = 288;                          // what the Amiga shows
static const int FETCH = 129;                                       // where bit 0 of a line appears
static const int HUD_SHIFT = 27, HUD_DOWN = 5;

static uint32_t rgb(uint16_t c) { return 0xFF000000u | uint32_t(c >> 8 & 15) * 17 << 16 | uint32_t(c >> 4 & 15) * 17 << 8 | uint32_t(c & 15) * 17; }
static uint16_t word(const Amiga& m, uint32_t a) { a &= Amiga::CHIP - 2; return uint16_t(m.ram[a] << 8 | m.ram[a + 1]); }
static uint32_t lword(const Amiga& m, uint32_t a) { return uint32_t(word(m, a)) << 16 | word(m, a + 2); }
static bool bit(const Amiga& m, uint32_t a, int x) { return m.ram[(a + uint32_t(x >> 3)) & (Amiga::CHIP - 1)] >> (7 - (x & 7)) & 1; }

uint64_t Remaster::hash(const Amiga& m, uint32_t a, uint32_t bytes, uint64_t h) {
    for (uint32_t i = 0; i < bytes; i += 2) h = hashAdd(h, word(m, a + i));
    return h;
}

// ------------------------------------------------------------------------------------ the pack
namespace {
struct Reader {
    const uint8_t* p; const uint8_t* end; bool ok = true;
    uint64_t num(int bytes) {
        uint64_t v = 0;
        if (end - p < bytes) { ok = false; p = end; return 0; }
        for (int i = 0; i < bytes; i++) v |= uint64_t(*p++) << i * 8;
        return v;
    }
};
}

bool Remaster::load(const std::vector<uint8_t>& pack) {
    Reader r{pack.data(), pack.data() + pack.size()};
    const uint64_t magic = r.num(4);
    if (magic != 0x31444842 && magic != 0x32444842) return false;   // "BHD1", or "BHD2" with sky, titles and well
    const int scale = int(r.num(2));
    if (scale < 1 || scale > 8) return false;
    auto image = [&](Image& i, int w, int h) {
        const uint32_t len = uint32_t(r.num(4));
        if (!len) return;                                           // nothing to see in it
        if (!r.ok || uint32_t(r.end - r.p) < len) { r.ok = false; return; }
        int c = 0;
        uint8_t* d = stbi_load_from_memory(r.p, int(len), &i.w, &i.h, &c, 4);
        r.p += len;
        if (!d || i.w != w * scale || i.h != h * scale) { stbi_image_free(d); i = {}; r.ok = false; return; }
        i.px.resize(size_t(i.w) * i.h);
        for (size_t k = 0; k < i.px.size(); k++) {
            const uint32_t a = d[k * 4 + 3];
            auto m = [&](int q) { return (d[k * 4 + size_t(q)] * a + 127) / 255; };
            i.px[k] = a << 24 | m(0) << 16 | m(1) << 8 | m(2);
        }
        stbi_image_free(d);
    };
    auto palette = [&](uint16_t* p) { for (int i = 0; i < 7; i++) p[i] = uint16_t(r.num(2)); };
    backHash = r.num(8); fenceHash = r.num(8);
    for (auto& l : backPal) for (auto& c : l) c = uint16_t(r.num(2));
    palette(fencePal);
    image(back, 320, 200);
    image(fence, 320, 25);
    for (uint32_t i = uint32_t(r.num(4)); i && r.ok; i--) {
        uint64_t h = hashStart();
        for (int k = 0; k < 21; k++) h = hashAdd(h, uint32_t(r.num(1)));
        Column c;
        palette(c.pal);
        image(c.img, 32, FENCE);
        columns[h].push_back(std::move(c));
    }
    for (uint32_t i = uint32_t(r.num(4)); i && r.ok; i--) {
        Object o;
        o.base = uint32_t(r.num(4)); o.plane = uint32_t(r.num(4)); o.stride = uint32_t(r.num(4)); o.hash = r.num(8);
        palette(o.pal);
        if (!o.stride || o.plane % o.stride) return false;
        image(o.img, int(o.stride) * 8, int(o.plane / o.stride));
        known.push_back(std::move(o));
    }
    for (uint32_t i = uint32_t(r.num(4)); i && r.ok; i--) {
        Figure f;
        const int cols = int(r.num(1)), h = int(r.num(2));
        // For every column, a key for its first line, its first two and so on: a figure that the
        // bottom of the screen or the ground cuts is known by the part that shows.
        for (int k = 0; k < cols * h; k++) f.keys.push_back(r.num(8));
        for (auto& c : f.pal) c = uint16_t(r.num(2));
        image(f.img, cols * 16, h);
        for (int k = 0; k < cols * h; k++) byKey.insert({f.keys[size_t(k)], {int(figures.size()), k / h}});
        f.rows = h;
        figures.push_back(std::move(f));
    }
    if (magic == 0x32444842) {
        for (auto& c : skyPal) c = uint16_t(r.num(2));
        image(heaven, 356, 200);
        for (uint32_t i = uint32_t(r.num(1)); i; i--) titleHash.push_back(r.num(8));
        image(titles, 672, FENCE);
        palette(wellPal);
        wellFrom = int(r.num(1));
        const int cols = int(r.num(1)), h = int(r.num(2));
        for (int k = 0; k < h; k++) { wellHash.push_back(r.num(8)); wellRows.insert({wellHash.back(), k}); }
        image(well, cols * 8, h);
    }
    if (!r.ok || back.px.empty()) return false;
    // At the original size it draws exactly the Amiga's part of the screen, to check it against.
    viewW = scale == 1 ? SHOWN : 356;
    viewX = LEFT + SHOWN / 2 - viewW / 2;
    out.resize(size_t(viewW) * scale * 200 * scale);
    n = scale;
    return true;
}

// Is this the zone? Its screen layout, its background and its wall.
bool Remaster::isZone(const Amiga& m, const Scene& s) const {
    for (int y = 0; y < 200; y++) {
        const auto& l = s.line[TOP + y];
        if (!l.on || (l.con0 & 0xFF00) != 0x6600 || l.pf[1] < BACK || l.pf[1] >= BACK + BACK_PLANE) return false;
        if (l.pf[0] < BUFFER[0] || l.pf[0] >= BUFFER[1] + PLANE) return false;
    }
    uint64_t h = hashStart();
    for (uint32_t i = 0; i < BACK_PLANE * 3; i += 4) h = hashAdd(h, lword(m, BACK + i));
    if (h != backHash) return false;
    const int buf = s.line[TOP].pf[0] >= BUFFER[1];
    h = hashStart();
    for (uint32_t p = 0; p < 3; p++) for (uint32_t y = FENCE + 4; y < 200; y++) h = hash(m, BUFFER[buf] + p * PLANE + 84 * y, 40, h);
    return h == fenceHash;
}

// Is this the shaft of the well? Every line of the buffer is looked up among the rows of the shaft,
// and nearly all of them have to agree on how far down it is.
bool Remaster::isWell(const Amiga& m, const Scene& s) {
    if (well.px.empty()) return false;
    const int bytes = well.w / n / 8;
    std::map<int, int> votes;
    int seen = 0, wrong = 0;
    for (int y = 0; y < 200; y++) {
        const auto& l = s.line[TOP + y];
        if (!l.on) { if (y < 150) return false; continue; }
        if ((l.con0 & 0xFF00) != 0x6600 || l.pf[0] < BUFFER[0] || l.pf[0] >= BUFFER[1] + PLANE) return false;
        uint64_t h = hashStart();
        uint32_t any = 0;
        for (uint32_t p = 0; p < 3; p++) {
            const uint32_t a = l.pf[0] + p * PLANE + uint32_t(wellFrom);
            h = hash(m, a, uint32_t(bytes), h);
            for (int k = 0; k < bytes; k += 4) any |= lword(m, a + uint32_t(k));
        }
        if (!any) continue;
        seen++;
        auto range = wellRows.equal_range(h);
        if (range.first == range.second) wrong++;
        for (auto i = range.first; i != range.second; ++i) votes[i->second - y]++;
    }
    int best = 0;
    for (auto& v : votes) if (v.second > best) { best = v.second; wellRow = v.first; }
    if (seen < 20 || best < seen * 3 / 4 || wrong > seen / 4) return false;
    wellX = FETCH + (s.line[TOP + 20].con1 & 15) + wellFrom * 8;
    return true;
}

// -------------------------------------------------------------------- the objects in the buffers
void Remaster::follow(const Amiga& m, Scene& s) {
    // Other places use the same buffers: nothing from there may stay behind.
    if (!n || !isZone(m, s)) { forget(); s.blits.clear(); return; }
    const auto& b = s.blits;
    for (size_t i = 0; i + 2 < b.size(); i++) {
        const auto &p = b[i], &q = b[i + 1], &r = b[i + 2];
        if (q.d - p.d != PLANE || r.d - q.d != PLANE || q.lines != p.lines || r.lines != p.lines) continue;
        const int buf = p.d >= BUFFER[1];
        if (p.d < BUFFER[0] || p.d >= BUFFER[buf] + PLANE) continue;
        const int at = int(p.d - BUFFER[buf]), row = at / 84, col = at % 84;
        if (p.a == EMPTY) {                                         // wiped: whatever was there is gone
            auto& v = objects[buf];
            v.erase(std::remove_if(v.begin(), v.end(), [&](const Placed& o) {
                const int oa = int(o.d - BUFFER[buf]), oc = oa % 84, orow = oa / 84;
                return oc < col + p.words * 2 && col < oc + o.words * 2 && orow < row + p.lines && row < orow + o.lines;
            }), v.end());
        } else if (q.a - p.a == r.a - q.a && !(p.words == 2 && p.lines == 25 && p.amod == 0)) {
            const int stride = p.words * 2 + p.amod;
            auto& v = objects[buf];                                 // the same place again: the old one is covered
            v.erase(std::remove_if(v.begin(), v.end(), [&](const Placed& o) { return o.d == p.d && o.lines == p.lines && o.words == p.words && o.a == p.a; }), v.end());
            if (stride > 0 && q.a > p.a) objects[buf].push_back({p.a, p.d, q.a - p.a, stride, p.words, p.lines, p.con0 >> 12});
        } else continue;
        i += 2;
    }
    for (auto& v : objects) if (v.size() > 64) v.erase(v.begin(), v.end() - 64);
    s.blits.clear();
}

// -------------------------------------------------------------------------------------- drawing
// How to take a picture made with the colours `ref` to the ones in use now.
Remaster::Tint Remaster::tint(const uint16_t* now, const uint16_t* ref, int count) {
    Tint t;
    int sum[3] = {}, was[3] = {}, changed = 0;
    int seen = 0, white = 0;
    for (int i = 0; i < count; i++) {
        if (ref[i] > 0xFFF) continue;                               // the picture does not use it
        seen++;
        if (now[i] == 0xFFF) white++;
        for (int c = 0; c < 3; c++) { sum[c] += now[i] >> (8 - 4 * c) & 15; was[c] += ref[i] >> (8 - 4 * c) & 15; }
        if (now[i] != ref[i]) changed++;
    }
    if (changed <= seen / 3) return t;                              // only a few colours that pulse
    t.plain = false;
    if (seen > 1 && white > seen / 2) { t.solid = true; t.color = rgb(0xFFF); return t; }     // the flash of a hit
    for (int c = 0; c < 3; c++) t.gain[c] = was[c] ? std::min(1024, sum[c] * 256 / was[c]) : 256;
    return t;
}

void Remaster::span(uint32_t* o, const uint32_t* s, int count, const Tint& t, int alpha) const {
    for (int i = 0; i < count; i++) {
        uint32_t p = s[i], a = p >> 24;
        if (!a) continue;
        if (!t.plain) {
            uint32_t c[3];
            for (int k = 0; k < 3; k++) {
                const int sh = 16 - 8 * k;
                c[k] = t.solid ? (t.color >> sh & 255) * a / 255 : std::min(a, (p >> sh & 255) * uint32_t(t.gain[k]) >> 8);
            }
            p = a << 24 | c[0] << 16 | c[1] << 8 | c[2];
        }
        if (alpha < 256) {
            p = ((p & 0xFF00FF) * uint32_t(alpha) >> 8 & 0xFF00FF) | ((p >> 8 & 0xFF00FF) * uint32_t(alpha) & 0xFF00FF00);
            a = p >> 24;
        }
        if (a == 255) { o[i] = p; continue; }
        const uint32_t k = 256 - a - (a >> 7), d = o[i];
        o[i] = 0xFF000000u | (p + ((d & 0xFF00FF) * k >> 8 & 0xFF00FF) + ((d >> 8 & 0xFF) * k & 0xFF00));
    }
}

Remaster::Image* Remaster::scratch(int w, int h) {
    if (used == made.size()) return nullptr;
    Image* i = &made[used++];
    i->w = w * n; i->h = h * n;
    i->px.assign(size_t(i->w) * i->h, 0);
    return i;
}

// The Amiga shows 288 pixels and things exist only while they touch them, so what is entering or
// leaving fades instead of popping up at the sides of the wider view.
int Remaster::fade(int x, int w) const {
    if (n == 1) return 256;
    const int in = std::min(x + w, LEFT + SHOWN) - std::max(x, LEFT), all = std::min(w, 24);
    return in <= 0 ? 0 : std::min(256, in * 256 / all);
}

bool Remaster::draw(const Amiga& m, const Scene& s) {
    title = false;
    if (!n) return false;
    const bool shaft = !isZone(m, s);
    if (shaft && !isWell(m, s)) return false;
    const auto& first = s.line[TOP];
    const int buf = first.pf[0] >= BUFFER[1];
    uint64_t h;

    unknown = 0; used = 0;
    if (made.size() < 64) made.resize(64);
    items.clear();
    auto lineOf = [&](int y) -> const Scene::Line& { return s.line[TOP + std::clamp(y, 0, 199)]; };
    auto start = [&](int pf, int y) {                               // screen x of the bitmap's first pixel
        const auto& l = lineOf(y);
        const int bytes = pf ? int(l.pf[1] - BACK) % 80 : int(l.pf[0] - BUFFER[buf]) % 84;
        return FETCH + (l.con1 >> (pf ? 4 : 0) & 15) - bytes * 8;
    };
    enum { BEHIND = 10, BETWEEN, FRONT, TERRAIN };

    bool level = !shaft;                                            // the buffer shows what the map says
    // The level: seven squares a column, straight from the map, so it goes on past the Amiga's sides.
    if (!shaft) {
        const int bytes = int(first.pf[0] - BUFFER[buf]) % 84;
        int x0 = start(0, 0) + bytes / 4 * 32;
        const uint32_t map = lword(m, MAP_PTR);
        // The map moves on a frame or two before the screen does, so see which of its columns is
        // the one in the buffer; where the level is empty, go by the scroll of the last frame.
        int best = 1 << 30, shift = 0;
        long near = 0;
        for (int k = -1; k <= 1; k++) {
            int wrong = 0;
            for (int c = 0; c < 10; c++) for (int t = 0; t < 7; t++) {
                const uint32_t tile = TILES + 300u * m.ram[(map + uint32_t((c + k) * 7 + t)) & (Amiga::CHIP - 1)];
                const uint32_t at = BUFFER[buf] + uint32_t((bytes / 4 + c) * 4 + t * 25 * 84);
                for (int y = 2; y < 25; y += 5) wrong += lword(m, tile + uint32_t(y) * 4) != lword(m, at + uint32_t(y) * 84);
            }
            const long w = std::labs((long(map) / 7 + k) * 32 - x0 - world);
            if (wrong < best || (wrong == best && w < near)) { best = wrong; near = w; shift = k; }
        }
        level = best <= 140;                                        // of 350; before a game the map is not there yet
        if (level) world = (long(map) / 7 + shift) * 32 - x0;
        x0 -= shift * 32;
        const uint16_t* pal = lineOf(100).color + 1;
        for (int c = -3; level && c < 13; c++) {
            const int x = x0 + c * 32;
            if (x >= viewX + viewW || x + 32 <= viewX) continue;
            const uint32_t at = map + uint32_t(c * 7);
            h = hashStart();
            bool any = false;
            for (uint32_t k = 0; k < 21; k++) {
                const uint8_t t = m.ram[(at - 7 + k) & (Amiga::CHIP - 1)];
                h = hashAdd(h, t);
                if (k >= 7 && k < 14 && t) any = true;
            }
            if (!any) continue;
            auto it = columns.find(h);
            if (it != columns.end()) {
                const Column* best = &it->second[0];
                for (auto& q : it->second) if (!memcmp(q.pal, pal, 14)) best = &q;
                // An enemy brings its own colours, which the Amiga then also uses for a tree close
                // by. Here the level keeps its own, and only darkens together with the background.
                if (!best->img.px.empty()) items.push_back({&best->img, n > 1 ? tint(lineOf(100).color + 9, backPal[100], 6) : tint(pal, best->pal, 7), x, 0, 32, FENCE, 0, 0, TERRAIN, 256});
                continue;
            }
            // Past the Amiga's sides nothing says that it is right, nor past the ends of the level.
            if (at < MAP || at >= MAP_END || (n > 1 && (x + 32 <= LEFT || x >= LEFT + SHOWN))) continue;
            unknown++;
            Image* i = scratch(32, FENCE);
            if (!i) continue;
            for (int y = 0; y < i->h; y++) for (int q = 0; q < i->w; q++) {
                const int ly = y / n, lx = q / n;
                const uint32_t t = TILES + 300u * m.ram[(at + uint32_t(ly / 25)) & (Amiga::CHIP - 1)] + uint32_t(ly % 25) * 4;
                const int v = bit(m, t, lx) | bit(m, t + 100, lx) << 1 | bit(m, t + 200, lx) << 2;
                if (v) i->px[size_t(y) * i->w + q] = rgb(pal[v - 1]);
            }
            items.push_back({i, {}, x, 0, 32, FENCE, 0, 0, TERRAIN, 256});
        }
    }
    // Without a level, what the buffer holds is all there is to go by.
    if (shaft) {
        const Tint t = tint(lineOf(100).color + 1, wellPal, 7);
        const int from = std::max(0, wellRow), to = std::min(int(wellHash.size()), wellRow + 200);
        items.push_back({&well, t, wellX, from - wellRow, well.w / n, to - from, 0, from, TERRAIN, 256});
    }
    bool drawn = shaft;
    if (!level && !shaft && !titles.px.empty()) {                   // the names that go by before a game
        uint64_t t = hashStart();
        for (uint32_t p = 0; p < 3; p++) t = hash(m, BUFFER[buf] + p * PLANE, uint32_t(84 * FENCE), t);
        if (std::find(titleHash.begin(), titleHash.end(), t) != titleHash.end()) {
            const Tint c = tint(lineOf(100).color + 9, backPal[100], 6);
            for (int x = start(0, 0) - 672; x < viewX + viewW; x += 672)
                if (x + 672 > viewX) items.push_back({&titles, c, x, 0, 672, FENCE, 0, 0, TERRAIN, 256});
            drawn = title = true;
        }
    }
    if (!level && !drawn) {
        if (Image* i = scratch(SHOWN, FENCE)) {
            bool any = false;
            for (int y = 0; y < FENCE; y++) {
                const auto& l = lineOf(y);
                const int at = LEFT - FETCH - (l.con1 & 15);
                for (int x = 0; x < SHOWN; x++) {
                    const int v = bit(m, l.pf[0], at + x) | bit(m, l.pf[0] + PLANE, at + x) << 1 | bit(m, l.pf[0] + PLANE * 2, at + x) << 2;
                    if (!v) continue;
                    any = true;
                    for (int sub = 0; sub < n; sub++) std::fill_n(&i->px[size_t(y * n + sub) * i->w + size_t(x) * n], n, rgb(l.color[v]));
                }
            }
            if (any) { unknown++; items.push_back({i, {}, LEFT, 0, SHOWN, FENCE, 0, 0, TERRAIN, 256}); }
        }
    }
    // The enemies and things in the foreground buffer.
    std::map<uint32_t, uint64_t> hashes;
    if (level) for (const Placed& o : objects[buf]) {
        const int at = int(o.d - BUFFER[buf]), row = at / 84;
        const int x = start(0, row) + at % 84 * 8 + o.shift;
        const uint16_t* pal = lineOf(row + o.lines / 2).color + 1;
        const Object* best = nullptr;
        bool exact = false;
        for (const Object& k : known) {
            if (o.a < k.base || o.a >= k.base + k.plane || uint32_t(o.stride) != k.stride || o.plane != k.plane) continue;
            auto q = hashes.find(k.base);
            if (q == hashes.end()) q = hashes.insert({k.base, hash(m, k.base, k.plane * 3, hashStart())}).first;
            if (q->second != k.hash) continue;
            const bool e = !memcmp(k.pal, pal, 14);
            if (!best || (e && !exact)) { best = &k; exact = e; }
        }
        if (best) {
            const int off = int(o.a - best->base), sy = off / o.stride, sx = off % o.stride * 8;
            // cut at the top or bottom as the game does, whole at the sides
            const int w = o.stride * 8, h2 = std::min(o.lines, int(best->plane) / o.stride - sy);
            if (n == 1) {
                const int part = std::min(w - sx, o.words * 16 - o.shift);
                items.push_back({&best->img, tint(pal, best->pal, 7), x, row, part, h2, sx, sy, TERRAIN, 256});
            } else items.push_back({&best->img, tint(pal, best->pal, 7), x - sx, row, w, h2, 0, sy, TERRAIN, fade(x - sx, w)});
            continue;
        }
        unknown++;
        const int w = std::min(o.stride * 8, o.words * 16);
        Image* i = scratch(w, o.lines);
        if (!i) continue;
        for (int y = 0; y < i->h; y++) for (int q = 0; q < i->w; q++) {
            const uint32_t a = o.a + uint32_t(y / n * o.stride);
            const int v = bit(m, a, q / n) | bit(m, a + o.plane, q / n) << 1 | bit(m, a + o.plane * 2, q / n) << 2;
            if (v) i->px[size_t(y) * i->w + q] = rgb(pal[v - 1]);
        }
        items.push_back({i, {}, x, row, w, o.lines, 0, 0, TERRAIN, 256});
    }
    // The sprites: channels side by side make one figure. Lower channels are in front.
    struct Unit { int x, h, ch; bool pair; uint64_t key; };
    auto spriteLine = [&](int y, int ch) -> const uint16_t* { return s.line[TOP + y].sprite[ch].data; };
    std::vector<std::pair<int, Item>> spr;                          // drawn from the last channel to the first
    for (int y = -40; y < 200; y++) {
        const auto& l = s.line[TOP + y];
        std::vector<Unit> u;
        auto same = [&](int v, int c) {                             // line v goes on with the figure of v - 1
            const auto &p = s.line[v].sprite[c], &q = s.line[v - 1].sprite[c];
            return p.on && q.on && p.x == q.x;
        };
        auto begins = [&](int c) {                                  // its height if it begins here
            if (!l.on || !l.sprite[c].on || same(TOP + y, c)) return 0;
            int h = 1;
            while (y + h < 200 && same(TOP + y + h, c)) h++;
            return h;
        };
        for (int c = 0; c < 8; c += 2) {
            const auto &p = l.sprite[c], &q = l.sprite[c + 1];
            const int po = begins(c), qo = begins(c + 1);
            if (po && qo && q.attached && p.x == q.x && po == qo) u.push_back({p.x + 1, po, c, true, 0});
            else {
                if (po) u.push_back({p.x + 1, po, c, false, 0});
                if (qo) u.push_back({q.x + 1, qo, c + 1, false, 0});
            }
        }
        if (u.empty()) continue;
        for (Unit& q : u) {
            q.key = hashStart();
            for (int v = 0; v < q.h; v++) for (int c = q.ch; c <= q.ch + q.pair; c++) {
                const uint16_t* d = spriteLine(y + v, c);
                q.key = hashAdd(hashAdd(q.key, d[0]), d[1]);
            }
        }
        std::sort(u.begin(), u.end(), [](const Unit& a, const Unit& b) { return a.x < b.x; });
        for (size_t i = 0; i < u.size();) {
            const Unit& q = u[i];
            const int group = q.ch / 2;
            const uint16_t* pal = l.color + (q.pair ? 17 : 17 + group * 4);
            const int colors = q.pair ? 15 : 3;
            const bool hud = n > 1 && y < 6;
            const Figure* best = nullptr;
            int from = 0;
            size_t run = 0;
            auto range = byKey.equal_range(q.key);
            for (auto it = range.first; it != range.second; ++it) {
                const Figure& f = figures[size_t(it->second.first)];
                size_t k = 0;
                auto keyOf = [&](size_t c) { return f.keys[c * size_t(f.rows) + size_t(q.h) - 1]; };
                const size_t cols = f.keys.size() / size_t(f.rows), at = size_t(it->second.second);
                if (q.h > f.rows) continue;
                while (i + k < u.size() && at + k < cols && u[i + k].h == q.h && u[i + k].key == keyOf(at + k)
                       && u[i + k].x == q.x + int(k) * 16) k++;
                if (k > run || (k == run && best && f.rows < best->rows)) { run = k; best = &f; from = it->second.second; }
            }
            if (best) {
                const int w = int(run) * 16, x = q.x - (hud ? HUD_SHIFT : 0);
                if (!best->img.px.empty())
                    spr.push_back({q.ch, {&best->img, tint(pal, best->pal, colors), x, y + (hud ? HUD_DOWN : 0), w, q.h, from * 16, 0, hud ? FRONT : group, hud ? 256 : fade(x, w)}});
                i += run;
                continue;
            }
            Image* p = scratch(16, q.h);
            bool any = false;
            for (int v = 0; p && v < p->h; v++) for (int z = 0; z < p->w; z++) {
                const uint16_t *a = spriteLine(y + v / n, q.ch), *b = spriteLine(y + v / n, q.ch | 1);
                const int g = 15 - z / n;
                int c = (a[0] >> g & 1) | (a[1] >> g & 1) << 1;
                if (q.pair) c |= (b[0] >> g & 1) << 2 | (b[1] >> g & 1) << 3;
                if (c) { any = true; p->px[size_t(v) * p->w + z] = rgb(lineOf(y + v / n).color[(q.pair ? 16 : 16 + group * 4) + c]); }
            }
            if (any) {
                unknown++;
                spr.push_back({q.ch, {p, {}, q.x - (hud ? HUD_SHIFT : 0), y + (hud ? HUD_DOWN : 0), 16, q.h, 0, 0, hud ? FRONT : group, hud ? 256 : fade(q.x, 16)}});
            }
            i++;
        }
    }
    std::stable_sort(spr.begin(), spr.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (auto& i : spr) items.push_back(i.second);

    // The sky: the Amiga changes it every few lines, here it is one smooth fall.
    float sky[202][3];
    for (int y = 0; y < 200; y++) for (int c = 0; c < 3; c++) sky[y][c] = float((lineOf(y).color[15] >> (8 - 4 * c) & 15) * 17);
    int lit[200][3];
    bool sameSky = true;
    if (!heaven.px.empty()) {
        for (int y = 0; y < 200; y++) for (int c = 0; c < 3; c++) {
            int now = 0, was = 0;                                   // over some lines, or its steps would show
            for (int k = -12; k <= 12; k++) {
                const int q = std::clamp(y + k, 0, 199);
                now += lineOf(q).color[15] >> (8 - 4 * c) & 15; was += skyPal[q] >> (8 - 4 * c) & 15;
            }
            lit[y][c] = was ? std::min(512, now * 256 / was) : now ? 256 : 0;
            if (now != was) sameSky = false;
        }
    }
    if (n > 1 && heaven.px.empty()) {
        for (int pass = 0; pass < 3; pass++) {
            float t[200][3];
            memcpy(t, sky, sizeof t);
            for (int c = 0; c < 3; c++) for (int y = 0; y < 200; y++) {
                float sum = 0;
                for (int k = -6; k <= 6; k++) sum += t[std::clamp(y + k, 0, 199)][c];
                sky[y][c] = sum / 13;
            }
        }
        for (int y = 0; y < 200; y++) {
            float* q = sky[y];
            const float g = (q[0] + q[1] + q[2]) / 3, blue = std::clamp((150 - q[0]) / 50, 0.f, 1.f) * std::min(1.f, g / 110);
            for (int c = 0; c < 3; c++) q[c] = std::clamp(g + (q[c] - g) * 1.45f + (c == 2 ? 20.f : c == 0 ? -9.f : 2.f) * blue, 0.f, 255.f);
        }
    }
    memcpy(sky[200], sky[199], sizeof sky[0]);

    const int W = width();
    const uint16_t* fpal = lineOf(195).color + 1;
    const Tint ftint = tint(fpal, fencePal, 7);
    auto layerOut = [&](uint32_t* o, int y, int sub, int layer) {
        const uint16_t con = lineOf(y).con2;
        for (const Item& i : items) {
            // sprites carry their group, and every line says how many groups go in front of what
            const int at = i.layer >= FRONT ? i.layer : i.layer < (con & 7) ? FRONT : i.layer < (con >> 3 & 7) ? BETWEEN : BEHIND;
            if (at != layer || y < i.y || y >= i.y + i.h || !i.alpha) continue;
            const int a = std::max(i.x, viewX), b = std::min(i.x + i.w, viewX + viewW);
            if (a >= b) continue;
            span(o + (a - viewX) * n, &i.img->px[size_t((y - i.y + i.sy) * n + sub) * i.img->w + size_t(a - i.x + i.sx) * n], (b - a) * n, i.tint, i.alpha);
        }
    };
    auto rows = [&](int from, int to) { for (int y = from; y < to; y++) {
        const auto& l = lineOf(y);
        const Tint bt = tint(l.color + 9, backPal[y], 6);
        const int row2 = int(l.pf[1] - BACK) / 80, bx = ((viewX - start(1, y)) % 320 + 320) % 320;
        const int fx = ((viewX - start(0, y)) % 320 + 320) % 320;
        for (int sub = 0; sub < n; sub++) {
            uint32_t* o = &out[size_t(y * n + sub) * W];
            if (shaft) {
                std::fill(o, o + W, 0xFF000000u);
                for (int layer : {int(BEHIND), int(BETWEEN), int(TERRAIN), int(FRONT)}) layerOut(o, y, sub, layer);
                continue;
            }
            if (n == 1) std::fill(o, o + W, rgb(l.color[0]));
            else if (!heaven.px.empty()) {                             // the painted sky, as light as the game's
                const uint32_t* p = &heaven.px[size_t(y * n + sub) * heaven.w];
                if (sameSky) memcpy(o, p, size_t(W) * 4);
                else for (int x = 0; x < W; x++) {
                    uint32_t v = 0xFF;
                    for (int c = 0; c < 3; c++) v = v << 8 | std::min(255u, (p[x] >> (16 - 8 * c) & 255) * uint32_t(lit[y][c]) >> 8);
                    o[x] = v;
                }
            }
            else for (int x = 0; x < W; x++) {
                // four thresholds in a square hide the steps between two shades
                static const float D[2][2] = {{.125f, .625f}, {.875f, .375f}};
                const float d = D[sub & 1][x & 1], k = (float(sub) + .5f) / float(n);
                uint32_t v = 0xFF;
                for (int c = 0; c < 3; c++) v = v << 8 | uint32_t(std::min(255.f, sky[y][c] + (sky[y + 1][c] - sky[y][c]) * k + d));
                if (x < 2) o[x] = v; else { memcpy(o + x, o, size_t(std::min(x, W - x)) * 4); x += std::min(x, W - x) - 1; }
            }
            layerOut(o, y, sub, BEHIND);
            for (int x = 0, at = bx; x < viewW;) {
                const int c = std::min(320 - at, viewW - x);
                span(o + x * n, &back.px[size_t(row2 * n + sub) * back.w + size_t(at) * n], c * n, bt, 256);
                x += c; at = 0;
            }
            layerOut(o, y, sub, BETWEEN);
            layerOut(o, y, sub, TERRAIN);
            if (y >= FENCE && !fence.px.empty())
                for (int x = 0, at = fx; x < viewW;) {
                    const int c = std::min(320 - at, viewW - x);
                    span(o + x * n, &fence.px[size_t((y - FENCE) * n + sub) * fence.w + size_t(at) * n], c * n, ftint, 256);
                    x += c; at = 0;
                }
            layerOut(o, y, sub, FRONT);
        }
    } };
    const int parts = n == 1 ? 1 : std::clamp(int(std::thread::hardware_concurrency()), 1, 4);
    std::vector<std::thread> crew;
    for (int k = 1; k < parts; k++) crew.emplace_back(rows, 200 * k / parts, 200 * (k + 1) / parts);
    rows(0, 200 / parts);
    for (auto& t : crew) t.join();
    return true;
}
