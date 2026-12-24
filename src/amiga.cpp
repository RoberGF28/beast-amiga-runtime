// The machine: memory map, DMA slots, copper, bitplanes, sprites, CIAs, keyboard.
#include "amiga.h"
#include <cstdio>
#include <cstring>
#include <type_traits>

static_assert(std::is_trivially_copyable<AmigaState>::value, "save states copy AmigaState");

enum { INT_SOFT = 2, INT_PORTS = 3, INT_COPER = 4, INT_VERTB = 5, INT_BLIT = 6, INT_AUD0 = 7, INT_EXTER = 13 };
enum { DMA_SPR = 5, DMA_BLT = 6, DMA_COP = 7, DMA_BPL = 8, DMA_PRI = 10 };

Amiga::Amiga() : fb(size_t(W) * LINES, 0xFF000000u) { memset(static_cast<AmigaState*>(this), 0, sizeof(AmigaState)); }

void Amiga::halt(const std::string& why) {
    if (!halted) message = why;
    halted = 1;
    frameDone = true;
}

void Amiga::runFrame() {
    frameDone = lit = loud = false;
    while (!frameDone) {
        if (trace) fprintf(stderr, "%06X %04X d0=%08X d1=%08X a0=%08X a1=%08X a7=%08X sr=%04X v=%d\n", cpu.pc, peek16(cpu.pc),
                           cpu.d[0], cpu.d[1], cpu.a[0], cpu.a[1], cpu.a[7], cpuSR(*this), v);
        cpuStep(*this);
        instructions++;
    }
    quietFrames = lit || loud ? 0 : quietFrames + 1;
}

bool Amiga::waiting() const {
    if (halted) return false;
    // tst.b $af0 / bne: the title screen's loop until the music has faded.
    if ((cpu.pc == 0x6844C || cpu.pc == 0x68450) && peek32(0x6844C) == 0x4A380AF0 && peek16(0x68450) == 0x66FA) return true;
    return quietFrames >= 5;
}

int Amiga::irqLevel() const {
    uint16_t p = intena & intreq & 0x3FFF;
    if (!(intena & 0x4000) || !p) return 0;
    if (p & 0x2000) return 6;
    if (p & 0x1800) return 5;
    if (p & 0x0780) return 4;
    if (p & 0x0070) return 3;
    if (p & 0x0008) return 2;
    return 1;
}

// ---- memory map -------------------------------------------------------------

// Spends the time of one CPU bus cycle. Chip RAM and the custom registers wait for a free DMA slot.
void Amiga::access(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < 0x200000 || (a >= 0xC00000 && a < 0xE00000)) {
        tick(false);
        cpuWait = 0;
        while (!tick(true)) cpuWait++;
        cpuWait = 0;
    } else if (a >= 0xBF0000 && a < 0xC00000) {     // the CIAs run off the slow E clock
        tick(false);
        while (eclk != 3) tick(false);
        idle(2);
    } else idle(2);
}

uint16_t Amiga::peek16(uint32_t a) const {
    a &= 0xFFFFFE;
    if (a < CHIP) return uint16_t(ram[a] << 8 | ram[a + 1]);
    if (a >= SLAVE && a < SLAVE + SLAVE_SIZE) return uint16_t(ext[a - SLAVE] << 8 | ext[a - SLAVE + 1]);
    return 0;
}
void Amiga::poke8(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    if (a < CHIP) ram[a] = v;
    else if (a >= SLAVE && a < SLAVE + SLAVE_SIZE) ext[a - SLAVE] = v;
}
void Amiga::poke16(uint32_t a, uint16_t v) { poke8(a, v >> 8); poke8(a + 1, uint8_t(v)); }

uint16_t Amiga::rd16(uint32_t a) {
    access(a);
    a &= 0xFFFFFE;
    if (a >= 0xDF0000 && a < 0xE00000) return customRead(a & 0x1FE);
    if (a >= 0xBF0000 && a < 0xC00000) return uint16_t((a & 0x2000 ? 0xFF : ciaRead(1, a >> 8 & 15)) << 8 | (a & 0x1000 ? 0xFF : ciaRead(0, a >> 8 & 15)));
    return peek16(a);
}
uint8_t Amiga::rd8(uint32_t a) {
    a &= 0xFFFFFF;
    if (a >= 0xBF0000 && a < 0xC00000) {
        access(a);
        if (a & 1) return a & 0x1000 ? 0xFF : ciaRead(0, a >> 8 & 15);
        return a & 0x2000 ? 0xFF : ciaRead(1, a >> 8 & 15);
    }
    uint16_t w = rd16(a);
    return a & 1 ? uint8_t(w) : uint8_t(w >> 8);
}
void Amiga::wr16(uint32_t a, uint16_t v) {
    access(a);
    a &= 0xFFFFFE;
    if (a >= 0xDF0000 && a < 0xE00000) customWrite(a & 0x1FE, v, false);
    else if (a >= 0xBF0000 && a < 0xC00000) {
        if (!(a & 0x1000)) ciaWrite(0, a >> 8 & 15, uint8_t(v));
        if (!(a & 0x2000)) ciaWrite(1, a >> 8 & 15, v >> 8);
    } else poke16(a, v);
}
void Amiga::wr8(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    if (a >= 0xDF0000 && a < 0xE00000) { wr16(a, uint16_t(v << 8 | v)); return; }
    access(a);
    if (a >= 0xBF0000 && a < 0xC00000) {
        if ((a & 1) && !(a & 0x1000)) ciaWrite(0, a >> 8 & 15, v);
        if (!(a & 1) && !(a & 0x2000)) ciaWrite(1, a >> 8 & 15, v);
    } else poke8(a, v);
}

// ---- one colour clock ---------------------------------------------------------

// Runs one colour clock. Returns true if the bus was free and, if the CPU wants it, the CPU got it.
bool Amiga::tick(bool cpuWants) {
    if (h == 0) lineStart();
    bool busy = false;
    if ((h & 1) && h <= 5) busy = true;                                     // memory refresh
    else if ((h & 1) && h >= 0x0D && h <= 0x13) {
        int n = (h - 0x0D) >> 1;
        if (aud[n].req && aud[n].dma) { audioFetch(n); busy = true; }
    }
    if (bitplaneSlot()) busy = true;
    if (!busy) busy = spriteSlot();
    if (!busy) busy = copperSlot();
    if (bbusy && dma(DMA_BLT)) {
        bool yield = cpuWants && cpuWait >= 3 && !dma(DMA_PRI);
        if (!busy && !yield) busy = blitterSlot();
    }
    if (drawing) pixels();
    if (scene && h == 0x60) observe();
    audioTick();
    if (++eclk == 5) { eclk = 0; ciaTick(); }
    cck++;
    if (++h == LINE_CCK) {
        h = 0;
        ciaTod(1);
        if (++v == LINES) { v = 0; frame++; frameDone = true; }
    }
    return !busy;
}

// The registers as they are when the beam is well inside the picture.
void Amiga::observe() {
    Scene::Line& l = scene->line[v];
    l.con0 = bplcon[0]; l.con1 = bplcon[1]; l.con2 = bplcon[2];
    memcpy(l.color, color, sizeof color);
    for (int i = 0; i < 8; i++) {
        const Sprite& s = spr[i];
        Scene::Sprite& o = l.sprite[i];
        o.on = s.active == 1 && s.armed;
        o.attached = s.ctl & 0x80;
        o.x = int16_t((s.pos & 0xFF) << 1 | (s.ctl & 1));
        o.data[0] = s.data; o.data[1] = s.datb;
    }
}

void Amiga::lineStart() {
    if (scene) scene->line[v].on = false;
    if (v == 0) {
        intreq |= 1 << INT_VERTB;
        copPc = cop1; copState = 0; copSkip = false;
        ciaTod(0);
        vdiw = false;
    }
    int vs = diwstrt >> 8, ve = diwstop >> 8;
    if (!(ve & 0x80)) ve |= 0x100;
    if (v == vs) vdiw = true;
    if (v == ve) vdiw = false;
    if (color[0]) lit = true;
    else if (dma(DMA_BPL) || dma(DMA_SPR)) for (uint16_t c : color) if (c) lit = true;
    fetching = false;
    hdiw = false;
    ham = 0;
    if (keyTimer > 0) keyTimer--;
    if (keyCount && !keyTimer) {                                            // next byte from the keyboard
        uint8_t k = keys[0];
        memmove(keys, keys + 1, size_t(--keyCount));
        cia[0].sdr = uint8_t(~(k << 1 | k >> 7));
        cia[0].icr |= 8;
        keyWait = true;
        keyTimer = 2000;                                                    // resend rate if there is no handshake
    }
}

void Amiga::key(uint8_t code, bool down) {
    if (code == 0x50) return;               // F1 is a cheat added by the loader, not part of the game
    if (keyCount < 60) keys[keyCount++] = uint8_t(code | (down ? 0 : 0x80));
}

bool Amiga::bitplaneSlot() {
    int stop = ddfstop & 0xFC; if (stop > 0xD8) stop = 0xD8;
    if (!fetching) {
        int start = ddfstrt & 0xFC; if (start < 0x18) start = 0x18;
        if (h != start || !vdiw || !dma(DMA_BPL)) return false;
        fetching = true; unitPos = 0; lastUnit = h >= stop;
        if (scene) { scene->line[v].on = true; scene->line[v].pf[0] = bplpt[0]; scene->line[v].pf[1] = bplpt[1]; }
    } else if (unitPos == 8) {
        if (lastUnit) { fetching = false; return false; }
        unitPos = 0; lastUnit = h >= stop;
    }
    static const int8_t lores[8] = {-1, 3, 5, 1, -1, 2, 4, 0}, hires[4] = {3, 1, 2, 0};
    bool hi = bplcon[0] & 0x8000;
    int n = bplcon[0] >> 12 & 7, u = unitPos++;
    if (n > 6) n = 4;
    int p = hi ? hires[u & 3] : lores[u];
    if (p < 0 || p >= n || !dma(DMA_BPL)) return false;
    bpldat[p] = chip(bplpt[p]);
    bplpt[p] += 2;
    if (lastUnit && (!hi || u >= 4)) bplpt[p] += bplmod[p & 1];
    if (p == 0) { memcpy(latch, bpldat, sizeof latch); latchIn = 4; }
    return true;
}

bool Amiga::spriteSlot() {
    if (!(h & 1) || h < 0x15 || h > 0x33 || v < 25 || !dma(DMA_SPR)) return false;
    int i = (h - 0x15) >> 2;
    bool second = (h - 0x15) & 2;
    Sprite& s = spr[i];
    int vs = s.pos >> 8 | (s.ctl & 4) << 6, ve = s.ctl >> 8 | (s.ctl & 2) << 7;
    if (!second) {
        if (v == vs) s.active = 1;
        if (v == 25 || v == ve) s.active = 2;                               // 2: this line fetches the control words
    }
    if (!s.active) return false;
    uint16_t w = chip(s.pt);
    s.pt += 2;
    if (s.active == 2) {
        if (second) s.active = 0;
        customWrite(0x140 + i * 8 + (second ? 2 : 0), w, true);
    } else customWrite(0x144 + i * 8 + (second ? 2 : 0), w, true);
    return true;
}

bool Amiga::copperSlot() {
    if ((h & 1) || h >= 0xE0 || copState == 4 || !dma(DMA_COP)) return false;
    switch (copState) {
        case 0: copIr1 = chip(copPc); copPc += 2; copState = 1; return true;
        case 1:
            copIr2 = chip(copPc); copPc += 2;
            if (copIr1 & 1) { copState = copIr2 & 1 ? 3 : 2; copSkip = false; return true; }
            copState = 0;
            if (copSkip) { copSkip = false; return true; }
            {
                int r = copIr1 & 0x1FE;
                if (r < 0x40 || (r < 0x80 && !(copcon & 2))) copState = 4;
                else customWrite(r, copIr2, true);
            }
            return true;
        default: {
            int vm = copIr2 >> 8 | 0x80, hm = copIr2 & 0xFE;
            int vb = v & 0xFF & vm, vt = copIr1 >> 8 & vm, hb = h & 0xFE & hm, ht = copIr1 & 0xFE & hm;
            bool hit = (vb > vt || (vb == vt && hb >= ht)) && ((copIr2 & 0x8000) || !bbusy);
            if (copState == 3) { copSkip = hit; copState = 0; }
            else if (hit) copState = 0;
            return false;
        }
    }
}

// ---- Denise -------------------------------------------------------------------

static inline uint32_t rgb(uint16_t c) {
    return 0xFF000000u | uint32_t(c >> 8 & 15) * 17 << 16 | uint32_t(c >> 4 & 15) * 17 << 8 | uint32_t(c & 15) * 17;
}

void Amiga::pixels() {
    const bool hi = bplcon[0] & 0x8000, dual = bplcon[0] & 0x400, hamMode = (bplcon[0] & 0x800) && !hi && !dual;
    int planes = bplcon[0] >> 12 & 7;
    if (planes > 6) planes = 6;
    const int m = hi ? 7 : 15, ds = diwstrt & 0xFF, de = (diwstop & 0xFF) | 0x100;
    uint32_t* out = &fb[size_t(v) * W + h * 4];

    // Border: nothing but the background colour. Drawing proper resumes 16 pixels before the
    // window opens, which is enough to shift out anything left in the bitplanes and sprites.
    const int x0 = h * 2;
    if (!vdiw || (!hdiw && !latchIn && !pend[0] && !pend[1] && (x0 + 1 < ds - 16 || (x0 > de && x0 > ds)))) {
        out[0] = out[1] = out[2] = out[3] = rgb(color[0]);
        if (!vdiw) { latchIn = 0; pend[0] = pend[1] = false; }
        return;
    }
    for (int k = 0; k < 2; k++, out += 2) {
        const int px = h * 2 + k, at = px - 1;
        // A fetched word becomes loadable 3 pixels after its last plane arrives; until then a long
        // scroll delay still has to load the previous word.
        if (latchIn && !--latchIn) { memcpy(hold, latch, sizeof hold); pend[0] = pend[1] = true; }
        for (int o = 0; o < 2; o++)
            if (pend[o] && (at & m) == ((o ? bplcon[1] >> 4 : bplcon[1]) & m)) {
                pend[o] = false;
                for (int p = o; p < 6; p += 2) sh[p] = hold[p];
            }
        if (px == ds) hdiw = true;
        if (px == de) hdiw = false;

        // Sprites: the lowest-numbered visible one wins.
        int sc = 0, sg = 9;
        for (int i = 0; i < 8; i++) {
            Sprite& s = spr[i];
            if (s.armed && at == ((s.pos & 0xFF) << 1 | (s.ctl & 1))) { s.sha = s.data; s.shb = s.datb; }
        }
        for (int i = 0; i < 8; i += 2) {
            Sprite &a = spr[i], &b = spr[i + 1];
            if (!(a.sha | a.shb | b.sha | b.shb)) continue;
            int ca = a.sha >> 15 | (a.shb >> 15) << 1, cb = b.sha >> 15 | (b.shb >> 15) << 1;
            a.sha <<= 1; a.shb <<= 1; b.sha <<= 1; b.shb <<= 1;
            if (sc) continue;
            if (b.ctl & 0x80) { if (ca | cb) { sc = 16 + (cb << 2 | ca); sg = i / 2; } }
            else if (ca | cb) { sc = 16 + i * 2 + (ca ? ca : cb); sg = i / 2; }
        }

        for (int sub = 0; sub < 2; sub++) {
            int idx = 0;
            for (int p = 0; p < planes; p++) idx |= (sh[p] >> 15) << p;
            if (hi || sub) for (int p = 0; p < 6; p++) sh[p] <<= 1;
            if (!hdiw || !vdiw) { out[sub] = rgb(color[0]); continue; }
            int pri = bplcon[2] >> 3 & 7, ci = idx;
            if (dual) {
                int p1 = (idx & 1) | (idx >> 1 & 2) | (idx >> 2 & 4), p2 = (idx >> 1 & 1) | (idx >> 2 & 2) | (idx >> 3 & 4);
                if (p1 && (!p2 || !(bplcon[2] & 0x40))) { ci = p1; pri = bplcon[2] & 7; }
                else ci = p2 ? 8 + p2 : 0;
            }
            uint32_t col;
            if (hamMode) {
                if (sub == 0) {
                    uint32_t v4 = idx & 15;
                    switch (idx >> 4 & 3) {
                        case 0: ham = color[v4]; break;
                        case 1: ham = (ham & 0xFF0) | v4; break;
                        case 2: ham = (ham & 0x0FF) | v4 << 8; break;
                        case 3: ham = (ham & 0xF0F) | v4 << 4; break;
                    }
                }
                col = ham;
            } else if (planes == 6 && !dual) col = ci & 32 ? (color[ci & 31] >> 1 & 0x777) : color[ci & 31];
            else col = color[ci & 31];
            if (sc && (!idx || sg < pri)) col = color[sc];
            out[sub] = rgb(uint16_t(col));
        }
    }
}

// ---- custom registers -----------------------------------------------------------

uint16_t Amiga::customRead(int r) {
    switch (r) {
        case 0x002: return uint16_t((dmacon & 0x07FF) | (bbusy ? 0x4000 : 0) | (bzero ? 0x2000 : 0));
        case 0x004: return uint16_t(0x8000 | v >> 8);
        case 0x006: return uint16_t((v & 0xFF) << 8 | h);
        case 0x00A: return 0;
        case 0x00C: {                                   // joystick, in the mouse counters' coding
            bool u = joy & 1, d = joy & 2, l = joy & 4, rt = joy & 8;
            return uint16_t(l << 9 | (l != u) << 8 | rt << 1 | int(rt != d));
        }
        case 0x00E: { uint16_t c = clxdat; clxdat = 0; return uint16_t(c | 0x8000); }
        case 0x010: return adkcon;
        case 0x016: return 0xFF00;
        case 0x018: return 0x3000;
        case 0x01A: return 0;
        case 0x01C: return intena;
        case 0x01E: return intreq;
    }
    return 0xFFFF;
}

static void setclr(uint16_t& reg, uint16_t v) { if (v & 0x8000) reg |= v & 0x7FFF; else reg &= ~v; }

void Amiga::customWrite(int r, uint16_t val, bool) {
    auto hiw = [&](uint32_t& p) { p = (p & 0xFFFF) | uint32_t(val & 7) << 16; };
    auto low = [&](uint32_t& p) { p = (p & 0x70000) | (val & 0xFFFE); };
    if (r >= 0x180 && r < 0x1C0) { color[(r - 0x180) >> 1] = val & 0xFFF; return; }
    if (r >= 0x140 && r < 0x180) {
        Sprite& s = spr[(r - 0x140) >> 3];
        switch (r & 6) {
            case 0: s.pos = val; break;
            case 2: s.ctl = val; s.armed = 0; break;
            case 4: s.data = val; s.armed = 1; break;
            case 6: s.datb = val; break;
        }
        // New control words are compared with the beam at once: a sprite may start on the very
        // line its predecessor on the same channel ended.
        if ((r & 6) <= 2 && s.active != 2) {
            if (v == (s.pos >> 8 | (s.ctl & 4) << 6)) s.active = 1;
            if (v == (s.ctl >> 8 | (s.ctl & 2) << 7)) s.active = 0;
        }
        return;
    }
    if (r >= 0x120 && r < 0x140) { uint32_t& p = spr[(r - 0x120) >> 2].pt; if (r & 2) low(p); else hiw(p); return; }
    if (r >= 0x110 && r < 0x11C) { bpldat[(r - 0x110) >> 1] = val; if (r == 0x110) { memcpy(latch, bpldat, sizeof latch); latchIn = 4; } return; }
    if (r >= 0x0E0 && r < 0x0F8) { uint32_t& p = bplpt[(r - 0x0E0) >> 2]; if (r & 2) low(p); else hiw(p); return; }
    if (r >= 0x0A0 && r < 0x0E0) {
        Audio& a = aud[(r - 0x0A0) >> 4];
        switch (r & 0xE) {
            case 0x0: hiw(a.lc); break;
            case 0x2: low(a.lc); break;
            case 0x4: a.len = val; break;
            case 0x6: a.per = val; break;
            case 0x8: a.vol = val & 0x40 ? 64 : val & 0x3F; break;
            case 0xA:
                a.next = val; a.haveNext = 1;
                if (!a.dma && !a.state) audioWord(int(&a - aud));
                break;
        }
        return;
    }
    switch (r) {
        case 0x02E: copcon = val; break;
        case 0x040: bcon0 = val; break;
        case 0x042: bcon1 = val; break;
        case 0x044: afwm = val; break;
        case 0x046: alwm = val; break;
        case 0x048: hiw(bpt[2]); break;
        case 0x04A: low(bpt[2]); break;
        case 0x04C: hiw(bpt[1]); break;
        case 0x04E: low(bpt[1]); break;
        case 0x050: hiw(bpt[0]); break;
        case 0x052: low(bpt[0]); break;
        case 0x054: hiw(bpt[3]); break;
        case 0x056: low(bpt[3]); break;
        case 0x058: blitStart(val); break;
        case 0x060: bmod[2] = int16_t(val & 0xFFFE); break;
        case 0x062: bmod[1] = int16_t(val & 0xFFFE); break;
        case 0x064: bmod[0] = int16_t(val & 0xFFFE); break;
        case 0x066: bmod[3] = int16_t(val & 0xFFFE); break;
        case 0x070: bdat[2] = val; break;
        case 0x072: {
            int s = bcon1 >> 12;
            bhold = bcon1 & 2 ? uint16_t((uint32_t(val) << 16 | bdat[1]) >> (16 - s))
                              : uint16_t((uint32_t(bdat[1]) << 16 | val) >> s);
            bdat[1] = val;
            break;
        }
        case 0x074: bdat[0] = val; break;
        case 0x080: hiw(cop1); break;
        case 0x082: low(cop1); break;
        case 0x084: hiw(cop2); break;
        case 0x086: low(cop2); break;
        case 0x088: copPc = cop1; copState = 0; copSkip = false; break;
        case 0x08A: copPc = cop2; copState = 0; copSkip = false; break;
        case 0x08E: diwstrt = val; break;
        case 0x090: diwstop = val; break;
        case 0x092: ddfstrt = val; break;
        case 0x094: ddfstop = val; break;
        case 0x096:
            setclr(dmacon, val);
            dmacon &= 0x7FF;
            for (int i = 0; i < 4; i++) {
                bool on = dma(i);
                Audio& a = aud[i];
                if (on && !a.dma) {
                    a.dma = 1;
                    if (!a.state) { a.pt = a.lc; a.cnt = a.len; a.state = 1; a.req = 1; a.haveNext = 0; a.irqNext = 0; }
                } else if (!on && a.dma) { a.dma = 0; a.req = 0; if (a.state == 1) a.state = 0; }
            }
            break;
        case 0x09A: setclr(intena, val); break;
        case 0x09C: setclr(intreq, val); intreq &= 0x3FFF; break;
        case 0x09E: setclr(adkcon, val); break;
        case 0x100: case 0x102: case 0x104: bplcon[(r - 0x100) >> 1] = val; break;
        case 0x108: bplmod[0] = int16_t(val & 0xFFFE); break;
        case 0x10A: bplmod[1] = int16_t(val & 0xFFFE); break;
    }
}

// ---- CIAs ------------------------------------------------------------------------

void Amiga::ciaTick() {
    for (int n = 0; n < 2; n++) {
        Cia& c = cia[n];
        bool under = false;
        if ((c.cra & 0x21) == 1) {
            if (c.ta-- == 0) { c.ta = c.la; c.icr |= 1; under = true; if (c.cra & 8) c.cra &= ~1; }
        }
        if ((c.crb & 1) && ((c.crb & 0x60) == 0 || ((c.crb & 0x60) >= 0x40 && under))) {
            if (c.tb-- == 0) { c.tb = c.lb; c.icr |= 2; if (c.crb & 8) c.crb &= ~1; }
        }
        if (c.icr & c.mask & 0x1F) intreq |= 1 << (n ? INT_EXTER : INT_PORTS);
    }
}

void Amiga::ciaTod(int n) {
    Cia& c = cia[n];
    if (c.todStopped) return;
    c.tod = (c.tod + 1) & 0xFFFFFF;
    if (c.tod == c.alarm) c.icr |= 4;
}

uint8_t Amiga::ciaRead(int n, int r) {
    Cia& c = cia[n];
    switch (r) {
        case 0: {
            uint8_t in = 0xFF;
            if (n == 0 && (joy & 16)) in &= 0x7F;       // fire, port 2; no disk drive answers
            return uint8_t((c.pra & c.ddra) | (in & ~c.ddra));
        }
        case 1: return uint8_t((c.prb & c.ddrb) | (0xFF & ~c.ddrb));
        case 2: return c.ddra;
        case 3: return c.ddrb;
        case 4: return uint8_t(c.ta);
        case 5: return c.ta >> 8;
        case 6: return uint8_t(c.tb);
        case 7: return c.tb >> 8;
        case 8: { uint32_t t = c.todLatched ? c.todLatch : c.tod; c.todLatched = 0; return uint8_t(t); }
        case 9: return uint8_t((c.todLatched ? c.todLatch : c.tod) >> 8);
        case 10: c.todLatch = c.tod; c.todLatched = 1; return uint8_t(c.tod >> 16);
        case 12: return c.sdr;
        case 13: { uint8_t v13 = c.icr & 0x1F; if (v13 & c.mask) v13 |= 0x80; c.icr = 0; return v13; }
        case 14: return c.cra;
        case 15: return c.crb;
    }
    return 0xFF;
}

void Amiga::ciaWrite(int n, int r, uint8_t val) {
    Cia& c = cia[n];
    switch (r) {
        case 0: c.pra = val; break;
        case 1: c.prb = val; break;
        case 2: c.ddra = val; break;
        case 3: c.ddrb = val; break;
        case 4: c.la = uint16_t((c.la & 0xFF00) | val); break;
        case 5: c.la = uint16_t((c.la & 0xFF) | val << 8); if (!(c.cra & 1)) c.ta = c.la; if (c.cra & 8) { c.ta = c.la; c.cra |= 1; } break;
        case 6: c.lb = uint16_t((c.lb & 0xFF00) | val); break;
        case 7: c.lb = uint16_t((c.lb & 0xFF) | val << 8); if (!(c.crb & 1)) c.tb = c.lb; if (c.crb & 8) { c.tb = c.lb; c.crb |= 1; } break;
        case 8: case 9: case 10: {
            int s = (r - 8) * 8;
            uint32_t& t = c.crb & 0x80 ? c.alarm : c.tod;
            t = (t & ~(0xFFu << s)) | uint32_t(val) << s;
            if (!(c.crb & 0x80)) c.todStopped = r != 8;
            break;
        }
        case 12: c.sdr = val; break;
        case 13: if (val & 0x80) c.mask |= val & 0x1F; else c.mask &= ~val; break;
        case 14:
            // The keyboard sends its next byte after the program pulses the serial line.
            if (n == 0 && (c.cra & 0x40) && !(val & 0x40) && keyWait) { keyWait = false; keyTimer = 40; }
            c.cra = val & ~0x10;
            if (val & 0x10) c.ta = c.la;
            break;
        case 15: c.crb = val & ~0x10; if (val & 0x10) c.tb = c.lb; break;
    }
}

// ---- save states -------------------------------------------------------------------

static const char STATE_ID[8] = {'B', 'E', 'A', 'S', 'T', '0', '0', '1'};

void Amiga::saveState(std::vector<uint8_t>& out) const {
    out.resize(8 + sizeof(AmigaState));
    memcpy(out.data(), STATE_ID, 8);
    memcpy(out.data() + 8, static_cast<const AmigaState*>(this), sizeof(AmigaState));
}

bool Amiga::loadState(const std::vector<uint8_t>& in) {
    if (in.size() != 8 + sizeof(AmigaState) || memcmp(in.data(), STATE_ID, 8)) return false;
    memcpy(static_cast<AmigaState*>(this), in.data() + 8, sizeof(AmigaState));
    message.clear();
    return true;
}
