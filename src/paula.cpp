// Paula: four DMA sample channels, the A500's output filters, and resampling to 48 kHz.
#include "amiga.h"

// The next word starts playing on channel n.
void Amiga::audioWord(int n) {
    Audio& a = aud[n];
    if (!a.haveNext) {
        if (!a.dma) { a.state = 0; a.out = 0; return; }
        // DMA has not delivered in time: the old word repeats.
    } else a.dat = a.next;
    a.haveNext = 0;
    if (a.irqNext || !a.dma) { intreq |= 1 << (7 + n); a.irqNext = 0; }
    a.state = 2;
    a.out = int8_t(a.dat >> 8);
    a.timer = a.per ? a.per : 65536;
    if (a.dma) a.req = 1;
}

void Amiga::audioFetch(int n) {
    Audio& a = aud[n];
    a.req = 0;
    a.next = chip(a.pt);
    a.haveNext = 1;
    a.pt += 2;
    bool first = a.state == 1;
    if (--a.cnt == 0) { a.pt = a.lc; a.cnt = a.len; a.irqNext = 1; }
    if (first) {
        bool again = a.irqNext;
        a.irqNext = 1;              // the first interrupt says that the pointers can be changed
        audioWord(n);
        a.irqNext = again;
    }
}

void Amiga::audioTick() {
    for (int n = 0; n < 4; n++) {
        Audio& a = aud[n];
        if (a.state < 2 || --a.timer > 0) continue;
        if (a.state == 2) { a.state = 3; a.out = int8_t(a.dat); a.timer = a.per ? a.per : 65536; }
        else audioWord(n);
    }
    accL += aud[0].out * aud[0].vol + aud[3].out * aud[3].vol;
    accR += aud[1].out * aud[1].vol + aud[2].out * aud[2].vol;
    accN++;
    sndPos += SOUND_HZ / CCK_HZ;
    if (sndPos >= 1) { sndPos -= 1; audioSample(); }
}

void Amiga::audioSample() {
    double in[2] = {accL / accN / 16384.0, accR / accN / 16384.0};
    if (in[0] > 0.002 || in[0] < -0.002 || in[1] > 0.002 || in[1] < -0.002) loud = true;
    accL = accR = 0; accN = 0;
    bool filter = !(cia[0].pra & 2);
    for (int c = 0; c < 2; c++) {
        lp[c] += (in[c] - lp[c]) * 0.438;                       // fixed RC low-pass, 4.4 kHz
        double o = lp[c];
        // The switchable "LED" filter: 12 dB/octave at 3.2 kHz.
        double* z = led[c];
        double y = 0.03478 * o + 0.06956 * z[0] + 0.03478 * z[1] + 1.4147 * z[2] - 0.5538 * z[3];
        z[1] = z[0]; z[0] = o; z[3] = z[2]; z[2] = y;
        sound.push_back(float(filter ? y : o));
    }
}
