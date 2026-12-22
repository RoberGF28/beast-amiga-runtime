// Headless test driver: probe game.lha [frames] [event...]
//   F:shot=file.bmp   F:press=ufdlr,frames   F:key=hexcode   F:trace=n   F:dump=file   F:wav=file (from F to the end)
#include "../src/amiga.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
static void bmp(const Amiga& m, const char* n) {
    int w = Amiga::W, h = Amiga::LINES * 2; std::vector<uint8_t> b(54 + w * h * 4);
    auto p = [&](int o, uint32_t v) { memcpy(&b[o], &v, 4); };
    b[0] = 'B'; b[1] = 'M'; p(2, uint32_t(b.size())); p(10, 54); p(14, 40); p(18, w); p(22, uint32_t(-h)); b[26] = 1; b[28] = 32;
    for (int y = 0; y < h; y++) memcpy(&b[54 + y * w * 4], &m.fb[(y / 2) * w], w * 4);
    std::ofstream(n, std::ios::binary).write((char*)b.data(), b.size());
}
int main(int c, char** v) {
    std::ifstream f(v[1], std::ios::binary);
    std::vector<uint8_t> d{std::istreambuf_iterator<char>(f), {}};
    std::vector<LhaFile> l; std::string e;
    static Amiga m;
    if (!readLha(d, l, e) || !m.load(l, e)) { printf("error: %s\n", e.c_str()); return 1; }
    int skipped = 0, n = c > 2 ? atoi(v[2]) : 100, until = -1, tr = 0, wavFrom = -1; const char* wav = nullptr;
    double peak = 0, sum = 0; size_t cnt = 0; std::vector<float> all;
    for (int i = 0; i < n && !m.halted; i++) {
        for (int k = 3; k < c; k++) {
            char* q; if (strtol(v[k], &q, 10) != i || *q != ':') continue; q++;
            char* a = strchr(q, '=') + 1;
            if (!strncmp(q, "shot", 4)) bmp(m, a);
            if (!strncmp(q, "press", 5)) { m.joy = 0; for (; *a && *a != ','; a++) m.joy |= *a == 'u' ? 1 : *a == 'd' ? 2 : *a == 'l' ? 4 : *a == 'r' ? 8 : 16; until = i + (*a ? atoi(a + 1) : 10); }
            if (!strncmp(q, "key", 3)) { uint8_t x = uint8_t(strtol(a, 0, 16)); m.key(x, true); m.key(x, false); }
            if (!strncmp(q, "blits", 5)) { m.blitlog = true; tr = 0; }
            if (!strncmp(q, "kd", 2)) m.key(uint8_t(strtol(a, 0, 16)), true);
            if (!strncmp(q, "ku", 2)) m.key(uint8_t(strtol(a, 0, 16)), false);
            if (!strncmp(q, "trace", 5)) tr = atoi(a);
            if (!strncmp(q, "wav", 3)) { wav = a; wavFrom = i; }
            if (!strncmp(q, "save", 4)) { std::vector<uint8_t> s; m.saveState(s); std::ofstream(a, std::ios::binary).write((char*)s.data(), s.size()); }
            if (!strncmp(q, "load", 4)) { std::ifstream s(a, std::ios::binary); if (!m.loadState({std::istreambuf_iterator<char>(s), {}})) { puts("bad state"); return 1; } }
            if (!strncmp(q, "dump", 4)) std::ofstream(a, std::ios::binary).write((char*)m.ram, m.CHIP);
        }
        if (i == until) m.joy = 0;
        m.trace = tr > 0; if (tr) tr--;
        if (m.blitlog) fprintf(stderr, "FRAME %d cop1=%05X con1=%04X pf1=%05X color=%d\n", i, m.cop1, m.peek16(m.cop1 + 0x7A), m.peek16(m.cop1 + 0x7E) << 16 | m.peek16(m.cop1 + 0x82), 0);
        if (getenv("SKIPPED")) { m.drawing = !m.waiting(); skipped += !m.drawing; }
        m.runFrame();
        for (float x : m.sound) { double y = x < 0 ? -x : x; if (y > peak) peak = y; sum += y * y; cnt++; }
        if (wavFrom >= 0) all.insert(all.end(), m.sound.begin(), m.sound.end());
        m.sound.clear();
    }
    if (getenv("SKIPPED")) printf("%d frames skipped\n", skipped);
    if (wav) { std::ofstream o(wav, std::ios::binary); std::vector<int16_t> s; for (float x : all) s.push_back(int16_t(x * 32000));
        uint32_t by = uint32_t(s.size() * 2), h[11] = {0x46464952, by + 36, 0x45564157, 0x20746D66, 16, 0x20001, 48000, 192000, 0x100004, 0x61746164, by}; o.write((char*)h, 44); o.write((char*)s.data(), by); }
    printf("frame %u pc=%06X sr=%04X instr=%llu dmacon=%04X intena=%04X bplcon0=%04X cop1=%05X peak=%.3f rms2=%.5f %s\n", m.frame, m.cpu.pc, cpuSR(m),
           (unsigned long long)m.instructions, m.dmacon, m.intena, m.bplcon[0], m.cop1, peak, cnt ? sum / cnt : 0, m.message.c_str());
}
