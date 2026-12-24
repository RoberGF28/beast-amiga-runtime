#include "pictures.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// Mean colour of every 16 x 16 pixels of the original pictures, in hex: only enough to know them by.
static const int CW = 20, CH = 13, W = CW * 16, H = CH * 16;
static const char OWL[] =
    "0505050F10140A0B0E12131616161908080A0E0F120E0F130B0C0E0707070B0B0D1212140B0B0C1313170C0D0E0B0B0D0000000F10130C0C0E000000"
    "00000044455633384726293142434E484958595A71373B4E3D40533E42534F53692D2A342323272A2D363A3B4546485921222522252D373740000000"
    "09090A5E59633D3C3F6E69727B73817A6D879384A38A829176727A39353E28242B544D5A474549716C7579727F3330364341456D687179727F040404"
    "0000000000000000000000000000004A41529E8DAF675974958F9B2F28361512181F1B2418171A030303000000000000000000000000000000000000"
    "00000000000000000000000000000000000070647C88779975658549444E2625261B1A1B1A161D000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000003F37478171928675964F42580000000000001A171E000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000001B181E110E1471608131293800000000000019161C000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000241F283A2F446858770302040000000101022E263508060A000000000000000000000000000000000000"
    "0000000000000000000000000000000000000E0C1027202E5F536B08070A000000383046B7ACC6625770060509000000000000000000000000000000"
    "00000000000000000000000000000000000000000008070A1B181F201C241A161D504566695C727967840E0D1A000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000001514293A3A652A2848020103000000000000000000000000000000"
    "0000000000000000000000000303031E202722262F181A1F0C0C0D1A1B211A1C231A1C231E20291D1F24111216000000000000000000000000000000"
    "000000000000000000000000010101201D232F2B353E394325232634303837323B2E2B321B191E29272B29262D000000000000000000000000000000";
static const char REFLECTIONS[] =
    "000000190A0A361414150707060303311212381616230D0D2D1111290F0F1E0B0C250C0C240E0E180A0A391515321313210D0D210C0C010101010102"
    "010202381515511C1C371516240E0F4117174B1C1D2F0F104F1E1E521C1D3E16172810113C15155A22235721212F0F10532020290E0F010102030405"
    "0605051F170A0706040203040203040102030202020203041C0C0D240E0F0D0607020203010203020304020304030406010202010202020204010203"
    "0A08053A290F110D05050609040508020304020204020305451C1D481D1E351415020203030406010102020204090B0F020203050506020203010102"
    "0A0D140B0E150A0D140B0F1705070A070A100B0F180A0D1505070C080C15090C1304060B090C14080D16070B14090D1505070B040505020304010101"
    "27355129364F27334B24304719202F202A3F232E432B3445333A49434B5B3A404E1A1C223B3C431D20293A3B41454343383635030407060910020305"
    "3E3E40514D4B504C4959524C2E2924645B53514A4351483D584C3D120F0B4D463F6E645A645B526A61562A2520302C2A2F323B1A273F384969080A0D"
    "81716152494006060749433B6F665D74695D847A6F7B7267433D3500000038312850473D2C272110141E233048223252293A5C404F6E38445C06080B"
    "6B6359302C2700000025201B443E38695B4E5F554A3C332639302524211F2229370A0F191B28442031522C3D5F32436536415933405845464F505058"
    "50525B3236420811221D222E262A3526272C2D303A1B2336121E3613203B1926402233542233552A3B5D5B6C8E1F283A444E63979394AAA29C7A777A"
    "1122441122441122441122441122441122441122441122441122441122442536584A5B7D47587A18243C53648522262F7B7A82AA9F96938C8AA8A3A0"
    "11203F11203F11203F11203F11203F11203F11203F11203F11203F11203F17284A4C5D7F39445C0D10172A3449938B88B0A59CAEA49A969291ABA29C"
    "10203F10203F10203F10203F10203F10203F10203F10203F10203F0E1C380F192E495978374359020305343742D8C8B7C6B7AAD5C6B8646671817F84";
static const char LANDSCAPE[] =
    "280F11240B0B3D1210581C1367211360221742171643211F3413124014144E18133814133915173714154B1A183314172A0F122910152F161A2F1E1F"
    "5B1E1E4F17176C1C1A90281E8D2720A432248F2D27532928341111561A19582D2B431D1B6B23257B29279738339636338031388C393E8741475D3C38"
    "8A26204E16165F14145914146D1A1681241CA4382D9C54495827272F19173F1C1C3B1516803B32932D29C76752BF604DA3453C943B3A71484452302C"
    "48171672221E681E1B7A2B22B5432FA1382BA4372A9E33287E2F2B3314135120234D2321B86E5D994239CA755FC4826EB1665993414199675B502927"
    "8B3F36BC7662A36755B15F4C793C34402321341B19A477676A3B37653A335D3732674037C38E78B37868AE6E60BE7663B37768A8685D69483FA7695D"
    "915E51C5806995584967433F633A375C30300B08072E16184429266E363152181687312B6F2B275A211F5819196E1F1E7B27277E4D48491F21824C4B"
    "9D4C3F6D232286473F744F4A947167765C521505040D04042E0D0C6D1A1788211C841F1C7F1F1E7821206720206B23247432316B4C4244181A381315"
    "9D362B93382D6D423B96776F5C312F2D1312721C186317166316164A151578251C7B23208F231E752020521D1D431616774D45422A24200303190202"
    "CB8267B978629D6051593F3A5D2B2B672D2B7B221F7325228F211B891E1B81201D6E201F74201F591D1D280A0A1601011C05053C201C3E2621190202"
    "D58C71AD75649C6C5E7F564D8B423A592F2B8D3B32751C1B8D1F1A96221B8F221D78201E992A216B22215B372F563B34492F295A4039675246190202"
    "A3362A8733307D5149723B368F2D245319176F2E2A7B2924901F19A2291DB73520A92F20962720812E272E1716300B0B3D121448171A42161B3C161A"
    "94342B922B235F2D294F2C285B1D1B80251F5C18173C1312501816622222962A1E78201AA42E21912A223A1A184C2D2A642E3187393AAC60578D4044"
    "9C332A892723A034284C2E292C0E0B541B177E2B239C3023CF402383291B4B1411A43423943C2F774E43964A3F694F4736201E763E37A44E48AF594F";
static const char* const LOOKS[Pictures::COUNT] = {OWL, REFLECTIONS, LANDSCAPE};
const char* const Pictures::FILES[COUNT] = {"presents.jpg", "reflections.jpg", "landscape.jpg"};

bool Pictures::load(int n, const std::vector<uint8_t>& jpeg) {
    int c;
    Image& i = img[n];
    uint8_t* p = jpeg.empty() ? nullptr : stbi_load_from_memory(jpeg.data(), int(jpeg.size()), &i.w, &i.h, &c, 3);
    if (!p) return false;
    i.rgb.assign(p, p + size_t(i.w) * i.h * 3);
    stbi_image_free(p);
    return true;
}

typedef uint32_t Sums[H + 1][W + 1][3];
struct Match { double likeness = 0, gain = 0; bool whole = false; };    // likeness 1: the same but for brightness

static Match compare(const Sums& sum, int n) {
    static float wants[Pictures::COUNT][CH][CW][3];
    static bool ready = false;
    if (!ready) {
        for (int k = 0; k < Pictures::COUNT; k++) for (int i = 0; i < CW * CH * 3; i++) {
            const char s[3] = {LOOKS[k][i * 2], LOOKS[k][i * 2 + 1], 0};
            wants[k][i / 3 / CW][i / 3 % CW][i % 3] = float(strtol(s, nullptr, 16));
        }
        ready = true;
    }
    const auto& want = wants[n];
    Match m;
    for (int oy = -6; oy <= 6; oy += 2) for (int ox = -4; ox <= 4; ox += 2) {
        double a = 0, b = 0, bb = 0, aa[3] = {}, ab[3] = {};             // products apart for the top, middle and bottom
        for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
            const int x0 = std::clamp(x * 16 + ox, 0, W), x1 = std::clamp(x * 16 + 16 + ox, 0, W), y0 = std::clamp(y * 16 + oy, 0, H), y1 = std::clamp(y * 16 + 16 + oy, 0, H);
            const int band = y < 3 ? 0 : y < 11 ? 1 : 2;
            for (int c = 0; c < 3; c++) {
                const double p = want[y][x][c], q = double(sum[y1][x1][c] - sum[y0][x1][c] - sum[y1][x0][c] + sum[y0][x0][c]) / 512;
                a += p; b += q; bb += q * q; ab[band] += p * q; aa[band] += p * p;
            }
        }
        const double N = CW * CH * 3, pp = aa[0] + aa[1] + aa[2], pq = ab[0] + ab[1] + ab[2], va = pp - a * a / N, vb = bb - b * b / N;
        const double r = vb > 0 ? (pq - a * b / N) / std::sqrt(va * vb) : 0;
        if (r <= m.likeness) continue;
        m.likeness = r;
        m.gain = pq / pp;
        m.whole = true;                                                 // all parts there, equally bright
        for (int i = 0; i < 3; i++) if (ab[i] < aa[i] * m.gain * .6 || ab[i] > aa[i] * m.gain * 1.6) m.whole = false;
    }
    return m;
}

void Pictures::update(const uint32_t* screen, int pitch) {
    static Sums sum;
    int top = 0;
    for (int y = 0; y < H; y++) {
        uint32_t row[3] = {0, 0, 0};
        for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) {
            const int s = 16 - c * 8, v = screen[y * pitch + x * 2] >> s & 255, v2 = screen[y * pitch + x * 2 + 1] >> s & 255;
            row[c] += uint32_t(v + v2);
            top = std::max({top, v, v2});
            sum[y + 1][x + 1][c] = sum[y][x + 1][c] + row[c];
        }
    }
    int best = -1;
    bool nearly = false;
    Match m;
    if (top) for (int i = 0; i < COUNT; i++) {
        if (img[i].rgb.empty()) continue;
        const Match t = compare(sum, i);
        if (t.whole && t.likeness > (i == shown ? .78 : .87) && t.likeness > m.likeness) { best = i; m = t; }
        if (t.likeness > .55 && (intro || i == shown)) nearly = true;
    }

    if (best >= 0 && (shown < 0 || shown == best)) {
        // Follow the original's brightness, gliding over the 16 steps of its fades.
        shown = best;
        const float to = m.gain > .97 ? 1.f : float(m.gain);
        light += std::clamp(to - light, -.10f, .06f);
        veil = 0; held = 0; dawn = 50;
        return;
    }
    if (shown >= 0) {
        if (top > 0x44 && best < 0 && nearly && held < 100) { held++; return; }     // disturbed: wait
        light -= top && top <= 0x44 ? .02f : .10f;                      // it is over: to black first
        if (light > 0) return;
        if (shown == COUNT - 1 && best < 0) intro = false;              // the game follows the landscape
        shown = -1; light = veil = 0; held = 0; dawn = 50;
        return;
    }
    if (intro) {
        if (top == 0) { dawn = 50; held = 0; veil = 0; return; }
        if (top <= 0x44 && dawn > 0) { dawn--; return; }                // a fade-in, too dark to tell yet
        if (nearly && held < 150) { held++; veil = 0; return; }         // a picture being put together
    }
    dawn = 0;
    veil = std::min(1.f, veil + .10f);
}

std::vector<uint32_t> Pictures::scaled(int n, int h, int& w) const {
    const Image& im = img[n];
    if (im.rgb.empty() || h < 1) { w = 0; return {}; }
    w = std::max(1, int(std::lround(double(h) * im.w / im.h)));
    std::vector<uint32_t> out(size_t(w) * h);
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
    const auto tx = taps(im.w, w), ty = taps(im.h, h);
    std::vector<float> mid(size_t(w) * im.h * 3);
    for (int y = 0; y < im.h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) {
        float v = 0;
        const uint8_t* p = &im.rgb[(size_t(y) * im.w + tx[x].from) * 3 + c];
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
