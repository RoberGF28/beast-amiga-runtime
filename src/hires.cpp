#include "hires.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <thread>

namespace {
struct Px { int16_t r, g, b, y, u, v; };

inline int dist(const Px& a, const Px& b) { return 3 * std::abs(a.y - b.y) + std::abs(a.u - b.u) + std::abs(a.v - b.v); }
inline bool same(const Px& a, const Px& b) { return dist(a, b) < 40; }

const int MAXN = 8;
enum { DIAGONAL, FLAT, STEEP, BOTH, LINES };                    // slopes of an edge that cuts a corner

// How much of every small pixel lies beyond an edge through the bottom right corner, 0 to 256.
struct Masks {
    int cover[LINES][MAXN * MAXN], n;
    explicit Masks(int n) : n(n) {
        const int S = 8;
        for (int k = 0; k < LINES; k++) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            int c = 0;
            for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) {
                const double fx = (x + (i + .5) / S) / n, fy = (y + (j + .5) / S) / n;
                const bool d = fx + fy > 1.5, f = fy + .5 * fx > 1, s = fx + .5 * fy > 1;
                c += k == DIAGONAL ? d : k == FLAT ? d || f : k == STEEP ? d || s : d || f || s;
            }
            cover[k][y * n + x] = c * 256 / (S * S);
        }
    }
};

void rows(const Px* p, int stride, int w, int y0, int y1, const Masks& M, uint32_t* out) {
    const int n = M.n;
    for (int y = y0; y < y1; y++) for (int x = 0; x < w; x++) {
        const Px* e = p + y * stride + x;
        uint32_t* o = out + (size_t(y) * w * n + x) * n;
        // Neighbours of a like shade take part in the blending, others do not.
        int like[9];
        bool plain = true, alone = true;
        for (int j = -1, i = 0; j <= 1; j++) for (int k = -1; k <= 1; k++, i++) {
            const int d = dist(*e, e[j * stride + k]);
            like[i] = i == 4 ? 256 : std::clamp((110 - d) * 4, 0, 256);
            if (d) plain = false;
            if (i != 4 && like[i] && d) alone = false;
        }
        if (plain || alone) {
            const uint32_t c = 0xFF000000 | uint32_t(e->r) << 16 | uint32_t(e->g) << 8 | uint32_t(e->b);
            for (int j = 0; j < n; j++) std::fill(o + size_t(j) * w * n, o + size_t(j) * w * n + n, c);
            if (plain) continue;
        } else for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
            const int fx = 2 * i + 1 - n, fy = 2 * j + 1 - n, sx = fx < 0 ? -1 : 1, sy = fy < 0 ? -1 : 1;
            const int ax = std::abs(fx), ay = std::abs(fy), N = 2 * n;          // distance to the centre, in halves
            const int w0 = (N - ax) * (N - ay) * 256, w1 = ax * (N - ay) * like[4 + sx], w2 = (N - ax) * ay * like[4 + sy * 3];
            const int w3 = ax * ay * std::min(like[4 + sx + sy * 3], std::max(like[4 + sx], like[4 + sy * 3]));
            const Px &a = e[sx], &b = e[sy * stride], &c = e[sy * stride + sx];
            const int t = w0 + w1 + w2 + w3;
            auto mix = [&](int16_t Px::*q) { return uint32_t((int64_t(e->*q) * w0 + int64_t(a.*q) * w1 + int64_t(b.*q) * w2 + int64_t(c.*q) * w3 + t / 2) / t); };
            o[size_t(j) * w * n + i] = 0xFF000000 | mix(&Px::r) << 16 | mix(&Px::g) << 8 | mix(&Px::b);
        }
        // Edges across each corner, after Hyllian's xBR rules. (rx, dx) and (dy, ry) turn the corner
        // at hand into the bottom right one.
        for (int turn = 0; turn < 4; turn++) {
            static const int RX[4] = {1, 0, -1, 0}, RY[4] = {0, 1, 0, -1};
            const int r = RX[turn] + RY[turn] * stride, d = -RY[turn] + RX[turn] * stride;      // "right" and "down"
            const Px &F = e[r], &Hh = e[d], &I = e[r + d];
            if (!dist(*e, F) || !dist(*e, Hh)) continue;
            const Px &B = e[-d], &C = e[r - d], &D = e[-r], &G = e[d - r], &F4 = e[2 * r], &I4 = e[2 * r + d], &H5 = e[2 * d], &I5 = e[2 * d + r];
            const int across = dist(*e, C) + dist(*e, G) + dist(I, H5) + dist(I, F4) + 4 * dist(Hh, F);
            const int along = dist(Hh, D) + dist(Hh, I5) + dist(F, I4) + dist(F, B) + 4 * dist(*e, I);
            if (across >= along) continue;
            if (!((!same(F, B) && !same(Hh, D)) || (same(*e, I) && !same(F, I4) && !same(Hh, I5)) || same(*e, G) || same(*e, C))) continue;
            const int ke = dist(F, G), ki = dist(Hh, C);
            const bool flat = 2 * ke <= ki && !same(*e, G) && !same(D, G), steep = ke >= 2 * ki && !same(*e, C) && !same(B, C);
            const int* mask = M.cover[flat && steep ? BOTH : flat ? FLAT : steep ? STEEP : DIAGONAL];
            const Px& c = dist(*e, F) <= dist(*e, Hh) ? F : Hh;
            for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
                const int k = mask[j * n + i];
                if (!k) continue;
                int px = i, py = j;
                for (int q = 0; q < turn; q++) { const int s = px; px = n - 1 - py; py = s; }
                uint32_t& t = o[size_t(py) * w * n + px];
                auto mix = [&](int shift, int v) { const int was = int(t >> shift & 255); return uint32_t(was + (v - was) * k / 256) << shift; };
                t = 0xFF000000 | mix(16, c.r) | mix(8, c.g) | mix(0, c.b);
            }
        }
    }
}
}

void hires(const uint32_t* src, int pitch, int w, int h, int n, std::vector<uint32_t>& out) {
    n = std::clamp(n, 1, MAXN);
    out.resize(size_t(w) * n * h * n);
    static std::vector<Px> px;
    const int stride = w + 4;
    px.resize(size_t(stride) * (h + 4));
    for (int y = -2; y < h + 2; y++) for (int x = -2; x < w + 2; x++) {
        const uint32_t* s = src + size_t(std::clamp(y, 0, h - 1)) * pitch + std::clamp(x, 0, w - 1) * 2;
        const uint32_t c = s[0] == s[1] ? s[0] : ((s[0] ^ s[1]) >> 1 & 0x7F7F7F) + (s[0] & s[1]);
        const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, l = (77 * r + 150 * g + 29 * b) >> 8;
        px[size_t(y + 2) * stride + x + 2] = {int16_t(r), int16_t(g), int16_t(b), int16_t(l), int16_t((b - l) / 2), int16_t((r - l) / 2)};
    }
    static const Masks* masks[MAXN + 1];
    if (!masks[n]) masks[n] = new Masks(n);
    const int jobs = std::clamp(int(std::thread::hardware_concurrency()), 1, 4);
    const Px* p = &px[size_t(2) * stride + 2];
    std::vector<std::thread> pool;
    for (int i = 1; i < jobs; i++) pool.emplace_back(rows, p, stride, w, h * i / jobs, h * (i + 1) / jobs, std::cref(*masks[n]), out.data());
    rows(p, stride, w, 0, h / jobs, *masks[n], out.data());
    for (auto& t : pool) t.join();
}
