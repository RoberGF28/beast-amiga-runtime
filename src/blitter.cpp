// Blitter: area copies with minterms, shifts, masks and fill, and line drawing.
#include "amiga.h"
#include <cstdio>

// Colour clocks per word for each combination of channels (bits A B C D).
static const uint8_t CYCLES[16] = {2, 2, 2, 3, 3, 3, 3, 4, 2, 2, 2, 3, 3, 3, 3, 4};

void Amiga::blitStart(uint16_t size) {
    if (blitlog) fprintf(stderr, "f%u v%d pc=%06X busy=%d con=%04X,%04X A=%05X B=%05X C=%05X D=%05X mod=%d,%d,%d,%d fwm=%04X lwm=%04X size=%dx%d\n", frame, v, cpu.opPc, bbusy, bcon0, bcon1, bpt[0], bpt[1], bpt[2], bpt[3], bmod[0], bmod[1], bmod[2], bmod[3], afwm, alwm, size & 63, size >> 6);
    bw = size & 63 ? size & 63 : 64;
    bh = size >> 6 ? size >> 6 : 1024;
    if (scene) scene->blits.push_back({bpt[0], bpt[3], bmod[0], bmod[3], bcon0, bcon1, uint16_t(bw), uint16_t(bh)});
    bx = by = bcyc = 0;
    bash = bcon0 >> 12; bbsh = bcon1 >> 12;
    prevA = prevB = 0;
    dPending = false; dot = false;
    sign = bcon1 & 0x40;
    fillC = bcon1 & 4;
    bzero = true;
    bbusy = true;
}

void Amiga::blitDone() {
    if (dPending) { chipw(dHoldPt, dHold); dPending = false; }
    bbusy = false;
    intreq |= 1 << 6;
}

// Runs one blitter colour clock; returns true if it used the bus.
bool Amiga::blitterSlot() {
    bool line = bcon1 & 1;
    int ch = bcon0 >> 8 & 15;
    int n = line ? 4 : CYCLES[ch], used = line ? 2 : __builtin_popcount(ch);
    int c = bcyc++;
    if (c == 0) { if (line) blitLine(); else blitWord(); }
    if (bcyc >= n) { bcyc = 0; if (by >= bh) blitDone(); }
    return c < used;
}

uint16_t Amiga::minterm(uint16_t a, uint16_t b, uint16_t c) const {
    uint16_t d = 0;
    int f = bcon0 & 0xFF;
    if (f & 0x80) d |= a & b & c;
    if (f & 0x40) d |= a & b & ~c;
    if (f & 0x20) d |= a & ~b & c;
    if (f & 0x10) d |= a & ~b & ~c;
    if (f & 0x08) d |= ~a & b & c;
    if (f & 0x04) d |= ~a & b & ~c;
    if (f & 0x02) d |= ~a & ~b & c;
    if (f & 0x01) d |= ~a & ~b & ~c;
    return d;
}

void Amiga::blitWord() {
    const bool desc = bcon1 & 2;
    const int step = desc ? -2 : 2, dir = desc ? -1 : 1;
    const bool last = bx == bw - 1;
    if (bcon0 & 0x800) { bdat[0] = chip(bpt[0]); bpt[0] += step; }
    uint16_t a = bdat[0];
    if (bx == 0) a &= afwm;
    if (last) a &= alwm;
    if (bcon0 & 0x400) {
        uint16_t b = chip(bpt[1]); bpt[1] += step;
        bhold = desc ? uint16_t((uint32_t(b) << 16 | prevB) >> (16 - bbsh)) : uint16_t((uint32_t(prevB) << 16 | b) >> bbsh);
        prevB = bdat[1] = b;
    }
    if (bcon0 & 0x200) { bdat[2] = chip(bpt[2]); bpt[2] += step; }
    uint16_t as = desc ? uint16_t((uint32_t(a) << 16 | prevA) >> (16 - bash)) : uint16_t((uint32_t(prevA) << 16 | a) >> bash);
    prevA = a;
    // The previous word reaches memory only after this word's sources were read.
    if (dPending) { chipw(dHoldPt, dHold); dPending = false; }
    uint16_t d = minterm(as, bhold, bdat[2]);
    if (bcon1 & 0x18) {
        bool ex = bcon1 & 0x10;
        uint16_t o = 0;
        for (int i = 0; i < 16; i++) {
            bool bit = d >> i & 1;
            if (ex ? bit != fillC : bit || fillC) o |= uint16_t(1 << i);
            if (bit) fillC = !fillC;
        }
        d = o;
    }
    if (d) bzero = false;
    if (bcon0 & 0x100) { dHold = d; dHoldPt = bpt[3]; dPending = true; bpt[3] += step; }
    if (last) {
        bx = 0; by++;
        for (int i = 0; i < 4; i++) if (bcon0 & (0x800 >> i)) bpt[i] += dir * bmod[i];
        fillC = bcon1 & 4;
    } else bx++;
}

void Amiga::blitLine() {
    const bool sud = bcon1 & 0x10, sul = bcon1 & 8, aul = bcon1 & 4;
    if (bcon0 & 0x200) bdat[2] = chip(bpt[2]);
    uint16_t a = uint16_t((bdat[0] & afwm) >> bash);
    if ((bcon1 & 2) && dot) a = 0;
    dot = true;
    uint16_t b = (bdat[1] >> bbsh) & 1 ? 0xFFFF : 0;
    bbsh = (bbsh - 1) & 15;
    uint16_t d = minterm(a, b, bdat[2]);
    if (d) bzero = false;
    uint32_t to = by == 0 ? bpt[3] : bpt[2];
    auto incX = [&] { if (++bash == 16) { bash = 0; bpt[2] += 2; } };
    auto decX = [&] { if (--bash < 0) { bash = 15; bpt[2] -= 2; } };
    auto incY = [&] { bpt[2] += bmod[2]; dot = false; };
    auto decY = [&] { bpt[2] -= bmod[2]; dot = false; };
    if (!sign) {
        if (sud) { if (sul) decY(); else incY(); } else { if (sul) decX(); else incX(); }
    }
    if (sud) { if (aul) decX(); else incX(); } else { if (aul) decY(); else incY(); }
    if (bcon0 & 0x800) bpt[0] += sign ? bmod[1] : bmod[0];
    sign = int16_t(bpt[0]) < 0;
    chipw(to, d);
    bpt[3] = bpt[2];
    by++;
}
