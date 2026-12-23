#include "presents.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// Mean brightness of every 8 x 8 pixels of the original picture, in hex: only enough to know it by.
static const int CW = Presents::W / 8, CH = Presents::H / 8;
static const char THUMB[] =
    "00000000000001000000000000000000000000000000000000000100000000000000000000000000"
    "001329251E1128283B2B2202261C24230723100E1715272C29082F2A3603111E0000212A34040000"
    "00010C69732D3B605D44474A61657643377756695A6F0D2D2C144066563748703742206556240000"
    "00003F6B3A1200115C2538685667490000652530375933463E0B001A5A1922561208001A5C1A0000"
    "01218E590761717581A0528E8A8C974B01962E41501F937A186A7075869D3B630D6A7075869C1000"
    "00065A402C666A6A6A6070948CA768D76DCD4B3328002B1A326A776A6A58181332696A6A6A570400"
    "0000000000000000000033939EA66160B762540A2132280003170D00000000000000000000000000"
    "00000000000000000000055A8EA674659DA0630000000E4521250000000000000000000000000000"
    "00000000000000000000000057A2A36D6F748E5B514835352F000000000000000000000000000000"
    "0000000000000000000000002A9EA9687C724101080300001E180000000000000000000000000000"
    "0000000000000000000000003875A3658884592001000000002F0000000000000000000000000000"
    "00000000000000000000000036168E7387836B470000000000380000000000000000000000000000"
    "00000000000000000000000035000C2B5D74690600000000003C0000000000000000000000000000"
    "0000000000000000000000003400010C6C8A57000000000000350000000000000000000000000000"
    "0000000000000000000000004003075E68750C000000000000310000000000000000000000000000"
    "000000000000000000000000123A3D447A4000000000000433502001000000000000000000000000"
    "00000000000000000000000000373414865F00000000075CAAC79136010000000000000000000000"
    "00000000000000000000000000003D182175200000002D589DD87454190000000000000000000000"
    "000000000000000000000000000000233727260C2036457147807378280000000000000000000000"
    "00000000000000000000000000000000000821260C00356588478B651E0000000000000000000000"
    "0000000000000000000000000000000000000000000013455A605B3D080000000000000000000000"
    "00000000000000000000000000000000000000000000001530372A0C000000000000000000000000"
    "00000000000000000001000000000100000000000000000001030000000000000000000000000000"
    "00000000000000000007433F4A4E253C1A1149213A35313F39463E304A0000000000000000000000"
    "000000000000000000025E104E53495A17444A5764413B452736393E602300000000000000000000"
    "000000000000000000001E00180F3B221D222218222236060F081822220700000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000"
    ;

bool Presents::load(const std::vector<uint8_t>& jpeg) {
    int n;
    uint8_t* p = jpeg.empty() ? nullptr : stbi_load_from_memory(jpeg.data(), int(jpeg.size()), &iw, &ih, &n, 3);
    if (!p) return false;
    rgb.assign(p, p + size_t(iw) * ih * 3);
    stbi_image_free(p);
    return true;
}

bool Presents::match(const uint32_t* screen, int pitch, float& gain) {
    static float want[CH][CW];
    static bool ready = false;
    if (!ready) {
        for (int i = 0; i < CW * CH; i++) { char s[3] = {THUMB[i * 2], THUMB[i * 2 + 1], 0}; want[i / CW][i % CW] = float(strtol(s, nullptr, 16)); }
        ready = true;
    }
    // Summed brightness, so that any 8 x 8 cell costs four reads.
    static uint32_t sum[H + 1][W + 1];
    for (int y = 0; y < H; y++) {
        uint32_t row = 0;
        for (int x = 0; x < W; x++) {
            for (int i = 0; i < 2; i++) { uint32_t c = screen[y * pitch + x * 2 + i]; row += (c >> 16 & 255) + (c >> 8 & 255) + (c & 255); }
            sum[y + 1][x + 1] = sum[y][x + 1] + row;
        }
    }
    if (sum[H][W] < W * H * 6u / 4) return false;                       // black, or as good as

    const int RX = 8, RY = 12;
    double best = 0, bestGain = 0;
    int bx = 0, by = 0;
    auto cell = [&](int cx, int cy, int ox, int oy) {
        int x0 = std::clamp(cx * 8 + ox, 0, W), x1 = std::clamp(cx * 8 + 8 + ox, 0, W), y0 = std::clamp(cy * 8 + oy, 0, H), y1 = std::clamp(cy * 8 + 8 + oy, 0, H);
        return double(sum[y1][x1] - sum[y0][x1] - sum[y1][x0] + sum[y0][x0]) / (64 * 6);
    };
    for (int oy = -RY; oy <= RY; oy++) for (int ox = -RX; ox <= RX; ox++) {
        double a = 0, b = 0, ab = 0, aa = 0, bb = 0;
        for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
            double p = want[y][x], q = cell(x, y, ox, oy);
            a += p; b += q; ab += p * q; aa += p * p; bb += q * q;
        }
        const double n = CW * CH, va = aa - a * a / n, vb = bb - b * b / n, c = ab - a * b / n;
        double r = vb > 0 ? c / std::sqrt(va * vb) : 0;
        if (r > best) { best = r; bestGain = ab / aa; bx = ox; by = oy; }
    }
    if (best < (blend > 0 ? .88 : .94)) return false;
    // The logo, the owl and "presents" must all be there, equally bright.
    static const int band[4] = {0, 6, 21, CH};
    for (int i = 0; i < 3; i++) {
        double ab = 0, aa = 0;
        for (int y = band[i]; y < band[i + 1]; y++) for (int x = 0; x < CW; x++) { ab += want[y][x] * cell(x, y, bx, by); aa += double(want[y][x]) * want[y][x]; }
        if (ab / aa < bestGain * .65 || ab / aa > bestGain * 1.5) return false;
    }
    gain = float(std::min(1.0, bestGain));
    if (blend == 0) { dx = bx; dy = by; }                               // keep still once shown
    return true;
}

void Presents::update(const uint32_t* screen, int pitch) {
    float gain = 0;
    if (rgb.empty()) return;
    if (!match(screen, pitch, gain)) {
        // The last steps of a fade to black are too coarse to recognise: stay until it is over.
        int top = 0;
        if (blend > 0 && light < .35f)
            for (int y = 0; y < H; y++) for (int x = 0; x < W * 2; x++) { uint32_t c = screen[y * pitch + x]; top = std::max({top, int(c >> 16 & 255), int(c >> 8 & 255), int(c & 255)}); }
        if (blend > 0 && light < .35f && top <= 0x44 && (light -= .02f) > 0) return;
        blend = light = 0;
        return;
    }
    if (gain > .97f) gain = 1;
    // The Amiga fades in 16 steps; glide between them. A picture that is fading in starts dark and
    // can be swapped at once, one that is already lit is dissolved into the new one.
    if (blend == 0) { light = gain; blend = gain < .3f ? 1.f : .04f; }
    else { light += (gain - light) * .35f; blend = std::min(1.f, blend + .04f); }
}

std::vector<uint32_t> Presents::scaled(int w, int h) const {
    std::vector<uint32_t> out(size_t(w) * h, 0xFF000000);
    if (rgb.empty()) return out;
    struct Tap { int from; std::vector<float> k; };
    auto taps = [](int in, int n) {                                     // triangle filter, at least one pixel wide
        std::vector<Tap> t(n);
        const double s = double(in) / n, r = std::max(1.0, s);
        for (int i = 0; i < n; i++) {
            const double c = (i + .5) * s - .5;
            const int a = std::max(0, int(std::ceil(c - r))), b = std::min(in - 1, int(std::floor(c + r)));
            double total = 0;
            t[i].from = a;
            for (int j = a; j <= b; j++) { double v = std::max(0.0, 1 - std::abs(j - c) / r); t[i].k.push_back(float(v)); total += v; }
            for (float& v : t[i].k) v = float(v / total);
        }
        return t;
    };
    const auto tx = taps(iw, w), ty = taps(ih, h);
    std::vector<float> mid(size_t(w) * ih * 3);
    for (int y = 0; y < ih; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) {
        float v = 0;
        const uint8_t* p = &rgb[(size_t(y) * iw + tx[x].from) * 3 + c];
        for (float k : tx[x].k) { v += k * *p; p += 3; }
        mid[(size_t(y) * w + x) * 3 + c] = v;
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t o = 0xFF;
        for (int c = 0; c < 3; c++) {
            float v = 0;
            for (size_t j = 0; j < ty[y].k.size(); j++) v += ty[y].k[j] * mid[((ty[y].from + j) * w + x) * 3 + c];
            o = o << 8 | uint32_t(std::clamp(v + .5f, 0.f, 255.f));
        }
        out[size_t(y) * w + x] = o;
    }
    return out;
}
