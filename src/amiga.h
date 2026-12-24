// Amiga 500 (OCS, PAL, 512 KB chip RAM) with a built-in replacement for the
// few WHDLoad services the game's loader uses. No Kickstart ROM is needed.
//
// Time is counted in colour clocks (cck, 3.546895 MHz, 2 CPU cycles). Every CPU
// bus access advances the chipset, so DMA contention falls out naturally.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "lha.h"
#include "scene.h"

struct CpuRegs {
    uint32_t d[8], a[8], pc, otherSp;       // otherSp: USP while in supervisor mode, SSP in user mode
    uint8_t x, n, z, v, c, s, t, ipl, stopped;
    uint16_t op;
    uint32_t opPc;
};

struct Cia {
    uint8_t pra, prb, ddra, ddrb, cra, crb, icr, mask, sdr;
    uint16_t ta, tb, la, lb;
    uint32_t tod, alarm, todLatch;
    uint8_t todLatched, todStopped;
};

struct Audio {
    uint32_t lc, pt;
    uint16_t len, per, vol, dat, next, cnt;
    int32_t timer;
    uint8_t state;          // 0 idle, 1 waiting for the first word, 2 high byte, 3 low byte
    uint8_t dma, req, haveNext, irqNext;
    int8_t out;
};

struct Sprite {
    uint32_t pt;
    uint16_t pos, ctl, data, datb, sha, shb;
    uint8_t armed, active;
};

// Everything that makes up the machine's state: plain data, so a save state is a copy of it.
struct AmigaState {
    static const uint32_t CHIP = 0x80000, SLAVE = 0x200000, SLAVE_SIZE = 0x10000, RESLOAD = 0x210000;
    uint8_t ram[CHIP];
    uint8_t ext[SLAVE_SIZE];
    CpuRegs cpu;
    Cia cia[2];
    Audio aud[4];
    Sprite spr[8];
    int h, v;
    uint64_t cck;
    uint32_t frame;
    int eclk, cpuWait;
    uint16_t dmacon, intena, intreq, adkcon;
    // copper
    uint32_t cop1, cop2, copPc;
    uint16_t copIr1, copIr2, copcon;
    int copState;           // 0,1 fetch  2 wait  3 skip  4 halted
    bool copSkip;
    // bitplanes
    uint32_t bplpt[6];
    uint16_t bpldat[6], latch[6], hold[6], sh[6];
    int latchIn;            // pixels until latch[] reaches hold[]
    int16_t bplmod[2];
    uint16_t bplcon[3], ddfstrt, ddfstop, diwstrt, diwstop;
    bool pend[2], fetching, lastUnit, vdiw, hdiw;
    int unitPos;
    uint32_t ham;
    uint16_t color[32], clxdat;
    // blitter
    uint32_t bpt[4];        // A B C D
    int16_t bmod[4];
    uint16_t bcon0, bcon1, afwm, alwm, bdat[3], bhold, prevA, prevB, dHold;
    uint32_t dHoldPt;
    bool dPending, bbusy, bzero, sign, dot, fillC;
    int bw, bh, bx, by, bcyc, bash, bbsh;
    // input
    uint8_t keys[64];
    int keyCount, keyTimer;
    bool keyWait;
    uint8_t joy;            // 1 up, 2 down, 4 left, 8 right, 16 fire
    uint8_t halted;
};

class Amiga : public AmigaState {
public:
    static const int W = 227 * 4, LINES = 313, LINE_CCK = 227;
    static constexpr double CCK_HZ = 3546895.0;
    static constexpr double FRAME_HZ = CCK_HZ / (LINE_CCK * LINES);

    Amiga();
    bool load(std::vector<LhaFile> files, std::string& err);
    void reset();
    void runFrame();
    void key(uint8_t code, bool down);

    // True while the game only makes the player wait: loading behind a silent black screen, or
    // fading the title music out after fire. Frames can then run with drawing off, much faster.
    bool waiting() const;
    bool drawing = true;                    // change it between frames only

    // Save states: a copy of AmigaState behind a short header.
    void saveState(std::vector<uint8_t>& out) const;
    bool loadState(const std::vector<uint8_t>& in);

    std::vector<uint32_t> fb;               // W x LINES, 0xFFRRGGBB, hires pixels
    std::vector<float> sound;               // interleaved stereo, SOUND_HZ; the front end drains it
    static const int SOUND_HZ = 48000;
    std::string message;                    // why the machine stopped
    bool trace = false, blitlog = false;
    Scene* scene = nullptr;                 // filled in while the machine runs, if set
    uint64_t instructions = 0;

    // Used by the CPU core.
    uint8_t rd8(uint32_t a);
    uint16_t rd16(uint32_t a);
    void wr8(uint32_t a, uint8_t v);
    void wr16(uint32_t a, uint16_t v);
    void idle(int ck) { while (ck-- > 0) tick(false); }
    int irqLevel() const;
    void service();                         // a WHDLoad call: cpu.pc is inside RESLOAD
    void halt(const std::string& why);

    // Direct memory access with no timing.
    uint16_t peek16(uint32_t a) const;
    void poke16(uint32_t a, uint16_t v);
    uint32_t peek32(uint32_t a) const { return uint32_t(peek16(a)) << 16 | peek16(a + 2); }
    void poke32(uint32_t a, uint32_t v) { poke16(a, v >> 16); poke16(a + 2, uint16_t(v)); }
    void poke8(uint32_t a, uint8_t v);

private:
    std::vector<LhaFile> files;
    std::vector<uint8_t> slave;
    bool frameDone = false;
    bool lit = false, loud = false;         // this frame showed or played something
    int quietFrames = 0;
    double sndPos = 0, accL = 0, accR = 0;
    int accN = 0;
    double lp[2] = {0, 0}, led[2][4] = {};

    uint16_t chip(uint32_t a) const { a &= CHIP - 1; return uint16_t(ram[a & ~1u] << 8 | ram[a | 1]); }
    void chipw(uint32_t a, uint16_t v) { a &= CHIP - 1; ram[a & ~1u] = v >> 8; ram[a | 1] = uint8_t(v); }
    bool dma(int bit) const { return (dmacon & 0x200) && (dmacon >> bit & 1); }

    bool tick(bool cpuWants);
    void access(uint32_t a);
    void lineStart();
    void pixels();
    void observe();
    bool bitplaneSlot();
    bool spriteSlot();
    bool copperSlot();
    bool blitterSlot();
    void blitStart(uint16_t size);
    void blitWord();
    void blitLine();
    void blitDone();
    uint16_t minterm(uint16_t a, uint16_t b, uint16_t c) const;
    void audioTick();
    void audioFetch(int n);
    void audioWord(int n);
    void audioSample();
    void ciaTick();
    void ciaTod(int n);
    uint8_t ciaRead(int n, int r);
    void ciaWrite(int n, int r, uint8_t v);
    uint16_t customRead(int r);
    void customWrite(int r, uint16_t v, bool fromCopper);
    const LhaFile* find(std::string name) const;
    std::string cstr(uint32_t a) const;
    void applyPatches(uint32_t list, uint32_t base);
};

void cpuReset(Amiga& m, uint32_t pc, uint32_t ssp);
void cpuStep(Amiga& m);
uint16_t cpuSR(const Amiga& m);
