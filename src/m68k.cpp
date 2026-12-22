// 68000 interpreter. Cycle counts come from the bus accesses each instruction makes
// plus its internal cycles (idle(1) = 2 CPU cycles).
#include "amiga.h"
#include <cstdio>
#include <utility>

namespace {

struct AddressError { uint32_t addr; bool write; };
struct Illegal {};

inline int32_t sx8(uint32_t v) { return int8_t(v); }
inline int32_t sx16(uint32_t v) { return int16_t(v); }
inline uint32_t mask(int sz) { return sz == 1 ? 0xFFu : sz == 2 ? 0xFFFFu : 0xFFFFFFFFu; }
inline uint32_t msb(int sz) { return sz == 1 ? 0x80u : sz == 2 ? 0x8000u : 0x80000000u; }

struct Ea { enum Kind { D, A, M, I } kind; int reg; uint32_t v; };

struct Core {
    Amiga& m;
    CpuRegs& r;
    explicit Core(Amiga& mm) : m(mm), r(mm.cpu) {}

    // ---- bus ----
    uint16_t fetch() {
        if (r.pc & 1) throw AddressError{r.pc, false};
        uint16_t w = m.rd16(r.pc);
        r.pc += 2;
        return w;
    }
    uint32_t fetch32() { uint32_t h = fetch(); return h << 16 | fetch(); }
    uint32_t load(uint32_t a, int sz) {
        if (sz == 1) return m.rd8(a);
        if (a & 1) throw AddressError{a, false};
        if (sz == 2) return m.rd16(a);
        uint32_t h = m.rd16(a);
        return h << 16 | m.rd16(a + 2);
    }
    void store(uint32_t a, uint32_t v, int sz) {
        if (sz == 1) { m.wr8(a, uint8_t(v)); return; }
        if (a & 1) throw AddressError{a, true};
        if (sz == 2) { m.wr16(a, uint16_t(v)); return; }
        m.wr16(a, v >> 16);
        m.wr16(a + 2, uint16_t(v));
    }
    void push32(uint32_t v) { r.a[7] -= 4; store(r.a[7], v, 4); }
    void push16(uint32_t v) { r.a[7] -= 2; store(r.a[7], v, 2); }
    uint32_t pop32() { uint32_t v = load(r.a[7], 4); r.a[7] += 4; return v; }
    uint16_t pop16() { uint16_t v = uint16_t(load(r.a[7], 2)); r.a[7] += 2; return v; }

    // ---- status ----
    uint16_t ccr() const { return r.x << 4 | r.n << 3 | r.z << 2 | r.v << 1 | r.c; }
    uint16_t sr() const { return r.t << 15 | r.s << 13 | r.ipl << 8 | ccr(); }
    void setCcr(uint16_t v) { r.x = v >> 4 & 1; r.n = v >> 3 & 1; r.z = v >> 2 & 1; r.v = v >> 1 & 1; r.c = v & 1; }
    void setSr(uint16_t v) {
        setCcr(v);
        uint8_t s = v >> 13 & 1;
        if (s != r.s) { std::swap(r.a[7], r.otherSp); r.s = s; }
        r.t = v >> 15; r.ipl = v >> 8 & 7;
    }
    void nz(uint32_t v, int sz) { r.n = (v & msb(sz)) != 0; r.z = (v & mask(sz)) == 0; }
    void logic(uint32_t v, int sz) { nz(v, sz); r.v = r.c = 0; }
    bool cond(int c) const {
        bool b;
        switch (c >> 1) {
            case 0: b = true; break;
            case 1: b = !r.c && !r.z; break;
            case 2: b = !r.c; break;
            case 3: b = !r.z; break;
            case 4: b = !r.v; break;
            case 5: b = !r.n; break;
            case 6: b = r.n == r.v; break;
            default: b = r.n == r.v && !r.z; break;
        }
        return c & 1 ? !b : b;
    }

    void exception(int vec, uint32_t retPc, int idleCk) {
        uint16_t old = sr();
        setSr((old | 0x2000) & 0x7FFF);
        m.idle(idleCk);
        push32(retPc);
        push16(old);
        r.pc = load(vec * 4, 4);
        r.stopped = 0;
    }
    bool privileged() { if (r.s) return true; exception(8, r.opPc, 7); return false; }

    // ---- effective addresses ----
    uint32_t index(uint32_t base) {
        uint16_t e = fetch();
        uint32_t x = e & 0x8000 ? r.a[e >> 12 & 7] : r.d[e >> 12 & 7];
        if (!(e & 0x800)) x = sx16(x);
        m.idle(1);
        return base + sx8(e) + x;
    }
    Ea ea(int mode, int reg, int sz, bool dest = false) {
        int step = sz == 1 && reg == 7 ? 2 : sz;
        switch (mode) {
            case 0: return {Ea::D, reg, 0};
            case 1: return {Ea::A, reg, 0};
            case 2: return {Ea::M, reg, r.a[reg]};
            case 3: { uint32_t a = r.a[reg]; r.a[reg] += step; return {Ea::M, reg, a}; }
            case 4: if (!dest) m.idle(1); r.a[reg] -= step; return {Ea::M, reg, r.a[reg]};
            case 5: { uint32_t a = r.a[reg]; return {Ea::M, reg, a + sx16(fetch())}; }
            case 6: return {Ea::M, reg, index(r.a[reg])};
        }
        switch (reg) {
            case 0: return {Ea::M, 0, uint32_t(sx16(fetch()))};
            case 1: return {Ea::M, 0, fetch32()};
            case 2: { uint32_t b = r.pc; return {Ea::M, 0, b + sx16(fetch())}; }
            case 3: { uint32_t b = r.pc; return {Ea::M, 0, index(b)}; }
            case 4: { uint32_t v = sz == 4 ? fetch32() : fetch(); return {Ea::I, 0, v & mask(sz)}; }
        }
        throw Illegal{};
    }
    uint32_t get(const Ea& e, int sz) {
        switch (e.kind) {
            case Ea::D: return r.d[e.reg] & mask(sz);
            case Ea::A: return r.a[e.reg] & mask(sz);
            case Ea::I: return e.v;
            default: return load(e.v, sz);
        }
    }
    void put(const Ea& e, uint32_t v, int sz) {
        if (e.kind == Ea::D) r.d[e.reg] = (r.d[e.reg] & ~mask(sz)) | (v & mask(sz));
        else if (e.kind == Ea::A) r.a[e.reg] = v;
        else if (e.kind == Ea::M) store(e.v, v, sz);
        else throw Illegal{};
    }
    // Address for LEA/PEA/JMP/JSR/MOVEM.
    uint32_t control(int mode, int reg) {
        if (mode < 2 || mode == 3 || mode == 4 || (mode == 7 && reg > 3)) throw Illegal{};
        return ea(mode, reg, 2).v;
    }

    // ---- arithmetic ----
    uint32_t add(uint32_t d, uint32_t s, int sz, uint32_t x = 0) {
        uint32_t k = mask(sz), v = (d + s + x) & k, h = msb(sz);
        r.x = r.c = (((s & d) | (~v & (s | d))) & h) != 0;
        r.v = ((s ^ v) & (d ^ v) & h) != 0;
        nz(v, sz);
        return v;
    }
    uint32_t sub(uint32_t d, uint32_t s, int sz, uint32_t x = 0) {
        uint32_t v = cmp(d, s, sz, x);
        r.x = r.c;
        return v;
    }
    uint32_t cmp(uint32_t d, uint32_t s, int sz, uint32_t x = 0) {
        uint32_t k = mask(sz), v = (d - s - x) & k, h = msb(sz);
        r.c = (((s & ~d) | (v & (~d | s))) & h) != 0;
        r.v = ((s ^ d) & (v ^ d) & h) != 0;
        nz(v, sz);
        return v;
    }
    uint32_t addx(uint32_t d, uint32_t s, int sz) { uint8_t z = r.z; uint32_t v = add(d, s, sz, r.x); r.z = z && !v; return v; }
    uint32_t subx(uint32_t d, uint32_t s, int sz) { uint8_t z = r.z; uint32_t v = sub(d, s, sz, r.x); r.z = z && !v; return v; }
    uint32_t abcd(uint32_t d, uint32_t s) {
        uint32_t lo = (d & 15) + (s & 15) + r.x, v = (d & 0xF0) + (s & 0xF0) + lo, raw = v;
        if (lo > 9) v += 6;
        r.c = r.x = v > 0x9F;
        if (r.c) v += 0x60;
        v &= 0xFF;
        r.v = (~raw & v & 0x80) != 0; r.n = v >> 7;
        if (v) r.z = 0;
        return v;
    }
    uint32_t sbcd(uint32_t d, uint32_t s) {
        int lo = int(d & 15) - int(s & 15) - r.x, v = int(d & 0xF0) - int(s & 0xF0) + lo, raw = v;
        if (lo < 0) v -= 6;
        r.c = r.x = v < 0;
        if (raw < 0) v -= 0x60;
        uint32_t u = uint32_t(v) & 0xFF;
        r.v = (uint32_t(raw) & ~u & 0x80) != 0; r.n = u >> 7;
        if (u) r.z = 0;
        return u;
    }
    uint32_t shift(int type, bool left, uint32_t v, int n, int sz) {
        uint32_t k = mask(sz), h = msb(sz);
        v &= k;
        r.v = 0;
        if (!n) { r.c = type == 2 ? r.x : 0; nz(v, sz); return v; }
        while (n--) {
            uint32_t out;
            if (left) {
                out = (v & h) != 0;
                uint32_t in = type == 3 ? out : type == 2 ? r.x : 0;
                uint32_t nv = (v << 1 | in) & k;
                if (type == 0 && ((nv ^ v) & h)) r.v = 1;
                v = nv;
            } else {
                out = v & 1;
                uint32_t in = type == 3 ? out : type == 2 ? r.x : type == 0 ? (v & h) != 0 : 0;
                v = v >> 1 | (in ? h : 0);
            }
            r.c = uint8_t(out);
            if (type != 3) r.x = uint8_t(out);
        }
        nz(v, sz);
        return v;
    }

    // ---- instructions ----
    void step() {
        int lvl = m.irqLevel();
        if (lvl > r.ipl) {
            exception(24 + lvl, r.pc, 9);
            r.ipl = uint8_t(lvl);
            return;
        }
        if (r.stopped) { m.idle(2); return; }
        r.opPc = r.pc;
        bool traced = r.t;
        try {
            r.op = fetch();
            execute(r.op);
            if (traced && !r.stopped) exception(9, r.pc, 7);
        } catch (Illegal&) {
            exception((r.op >> 12) == 10 ? 10 : (r.op >> 12) == 15 ? 11 : 4, r.opPc, 7);
        } catch (AddressError& e) {
            char b[120];
            snprintf(b, sizeof b, "address error at $%06X (address $%08X)", r.opPc, e.addr);
            if (m.peek32(12) >= Amiga::SLAVE || (r.a[7] & 1)) { m.halt(b); return; }
            uint16_t old = sr(), op = r.op;
            uint32_t pc = r.pc;
            setSr((old | 0x2000) & 0x7FFF);
            m.idle(9);
            push32(pc); push16(old); push16(op); push32(e.addr);
            push16((op & 0xFFE0) | (e.write ? 0 : 0x10) | 8 | (old & 0x2000 ? 5 : 1));
            r.pc = load(12, 4);
        }
    }

    void execute(uint16_t op) {
        const int mode = op >> 3 & 7, reg = op & 7, rx = op >> 9 & 7, ss = op >> 6 & 3;
        const int sz = ss == 0 ? 1 : ss == 1 ? 2 : 4;
        switch (op >> 12) {
        case 0x0: immediateOrBit(op, mode, reg, rx, ss, sz); return;
        case 0x1: case 0x2: case 0x3: {
            int s = op >> 12 == 1 ? 1 : op >> 12 == 3 ? 2 : 4, dm = ss | (op >> 6 & 4);
            uint32_t v = get(ea(mode, reg, s), s);
            if (dm == 1) { r.a[rx] = s == 2 ? sx16(v) : v; return; }
            Ea d = ea(dm, rx, s, true);
            logic(v, s);
            put(d, v, s);
            return;
        }
        case 0x4: misc(op, mode, reg, rx, ss, sz); return;
        case 0x5:
            if (ss == 3) {
                int c = op >> 8 & 15;
                if (mode == 1) {
                    uint32_t base = r.pc;
                    int32_t disp = sx16(fetch());
                    if (cond(c)) { m.idle(2); return; }
                    uint16_t n = uint16_t(r.d[reg]) - 1;
                    r.d[reg] = (r.d[reg] & 0xFFFF0000) | n;
                    if (n != 0xFFFF) { m.idle(1); r.pc = base + disp; } else m.idle(3);
                    return;
                }
                Ea e = ea(mode, reg, 1);
                bool b = cond(c);
                if (e.kind == Ea::D) { if (b) m.idle(1); } else get(e, 1);
                put(e, b ? 0xFF : 0, 1);
                return;
            } else {
                uint32_t q = rx ? rx : 8;
                if (mode == 1) { m.idle(2); if (op & 0x100) r.a[reg] -= q; else r.a[reg] += q; return; }
                Ea e = ea(mode, reg, sz);
                uint32_t v = get(e, sz);
                v = op & 0x100 ? sub(v, q, sz) : add(v, q, sz);
                if (e.kind == Ea::D && sz == 4) m.idle(2);
                put(e, v, sz);
                return;
            }
        case 0x6: {
            uint32_t base = r.pc;
            int c = op >> 8 & 15;
            int32_t disp = sx8(op);
            bool word = !disp;
            if (word) disp = sx16(fetch());
            if (c == 1) { m.idle(1); push32(r.pc); if (!word) m.idle(2); r.pc = base + disp; return; }
            if (cond(c)) { m.idle(word ? 1 : 3); r.pc = base + disp; } else m.idle(2);
            return;
        }
        case 0x7:
            if (op & 0x100) throw Illegal{};
            r.d[rx] = uint32_t(sx8(op));
            logic(r.d[rx], 4);
            return;
        case 0x8:
            if (ss == 3) { divide(mode, reg, rx, op & 0x100); return; }
            if ((op & 0x1F0) == 0x100) { bcd(op, reg, rx, false); return; }
            alu(op, mode, reg, rx, sz, [&](uint32_t d, uint32_t s) { uint32_t v = d | s; logic(v, sz); return v; });
            return;
        case 0x9: case 0xD: {
            bool isAdd = op >> 12 == 0xD;
            if (ss == 3) {
                int s = op & 0x100 ? 4 : 2;
                Ea e = ea(mode, reg, s);
                uint32_t v = get(e, s);
                if (s == 2) v = sx16(v);
                m.idle(s == 2 || e.kind != Ea::M ? 2 : 1);
                if (isAdd) r.a[rx] += v; else r.a[rx] -= v;
                return;
            }
            if ((op & 0x130) == 0x100) {
                if (op & 8) {
                    m.idle(1);
                    Ea se = ea(4, reg, sz, true); uint32_t s = get(se, sz);
                    Ea de = ea(4, rx, sz, true); uint32_t d = get(de, sz);
                    put(de, isAdd ? addx(d, s, sz) : subx(d, s, sz), sz);
                } else {
                    Ea de{Ea::D, rx, 0};
                    uint32_t d = get(de, sz), s = r.d[reg] & mask(sz);
                    if (sz == 4) m.idle(2);
                    put(de, isAdd ? addx(d, s, sz) : subx(d, s, sz), sz);
                }
                return;
            }
            alu(op, mode, reg, rx, sz, [&](uint32_t d, uint32_t s) { return isAdd ? add(d, s, sz) : sub(d, s, sz); });
            return;
        }
        case 0xB:
            if (ss == 3) {
                int s = op & 0x100 ? 4 : 2;
                uint32_t v = get(ea(mode, reg, s), s);
                if (s == 2) v = sx16(v);
                m.idle(1);
                cmp(r.a[rx], v, 4);
            } else if (!(op & 0x100)) {
                uint32_t v = get(ea(mode, reg, sz), sz);
                if (sz == 4) m.idle(1);
                cmp(r.d[rx] & mask(sz), v, sz);
            } else if (mode == 1) {
                uint32_t s = get(ea(3, reg, sz), sz), d = get(ea(3, rx, sz), sz);
                cmp(d, s, sz);
            } else {
                Ea e = ea(mode, reg, sz);
                uint32_t v = get(e, sz) ^ (r.d[rx] & mask(sz));
                if (e.kind == Ea::D && sz == 4) m.idle(2);
                logic(v, sz);
                put(e, v, sz);
            }
            return;
        case 0xC:
            if (ss == 3) {
                uint32_t s = get(ea(mode, reg, 2), 2), d = r.d[rx] & 0xFFFF;
                if (op & 0x100) {
                    m.idle(17 + __builtin_popcount((s << 1 ^ s) & 0xFFFF));
                    r.d[rx] = uint32_t(sx16(s) * sx16(d));
                } else {
                    m.idle(17 + __builtin_popcount(s));
                    r.d[rx] = s * d;
                }
                logic(r.d[rx], 4);
                return;
            }
            if ((op & 0x1F0) == 0x100) { bcd(op, reg, rx, true); return; }
            if ((op & 0x1F8) == 0x140) { m.idle(1); std::swap(r.d[rx], r.d[reg]); return; }
            if ((op & 0x1F8) == 0x148) { m.idle(1); std::swap(r.a[rx], r.a[reg]); return; }
            if ((op & 0x1F8) == 0x188) { m.idle(1); std::swap(r.d[rx], r.a[reg]); return; }
            alu(op, mode, reg, rx, sz, [&](uint32_t d, uint32_t s) { uint32_t v = d & s; logic(v, sz); return v; });
            return;
        case 0xE:
            if (ss == 3) {
                if (op & 0x800) throw Illegal{};
                Ea e = ea(mode, reg, 2);
                if (e.kind != Ea::M) throw Illegal{};
                put(e, shift(op >> 9 & 3, op & 0x100, get(e, 2), 1, 2), 2);
            } else {
                int n = op & 0x20 ? r.d[rx] & 63 : rx ? rx : 8;
                m.idle((sz == 4 ? 2 : 1) + n);
                put({Ea::D, reg, 0}, shift(op >> 3 & 3, op & 0x100, r.d[reg], n, sz), sz);
            }
            return;
        }
        throw Illegal{};    // lines A and F
    }

    template <class F> void alu(uint16_t op, int mode, int reg, int rx, int sz, F f) {
        if (op & 0x100) {
            Ea e = ea(mode, reg, sz);
            uint32_t v = get(e, sz);
            put(e, f(v, r.d[rx] & mask(sz)), sz);
        } else {
            Ea e = ea(mode, reg, sz);
            uint32_t v = get(e, sz);
            if (sz == 4) m.idle(e.kind == Ea::M ? 1 : 2);
            put({Ea::D, rx, 0}, f(r.d[rx] & mask(sz), v), sz);
        }
    }
    void bcd(uint16_t op, int reg, int rx, bool isAdd) {
        m.idle(1);
        if (op & 8) {
            Ea se = ea(4, reg, 1, true); uint32_t s = get(se, 1);
            Ea de = ea(4, rx, 1, true); uint32_t d = get(de, 1);
            put(de, isAdd ? abcd(d, s) : sbcd(d, s), 1);
        } else {
            uint32_t d = r.d[rx] & 0xFF, s = r.d[reg] & 0xFF;
            put({Ea::D, rx, 0}, isAdd ? abcd(d, s) : sbcd(d, s), 1);
        }
    }
    void divide(int mode, int reg, int rx, bool isSigned) {
        uint32_t s = get(ea(mode, reg, 2), 2), d = r.d[rx];
        r.c = 0;
        if (!s) { exception(5, r.pc, 7); return; }
        if (isSigned) {
            int64_t q = int64_t(int32_t(d)) / sx16(s), rem = int64_t(int32_t(d)) % sx16(s);
            if (q < -32768 || q > 32767) { m.idle(8); r.v = 1; r.n = 1; r.z = 0; return; }
            m.idle(72);
            r.d[rx] = uint32_t(rem) << 16 | (uint32_t(q) & 0xFFFF);
            r.v = 0; nz(uint32_t(q), 2);
        } else {
            uint32_t q = d / s, rem = d % s;
            if (q > 0xFFFF) { m.idle(3); r.v = 1; r.n = 1; r.z = 0; return; }
            m.idle(36 + 15 + (16 - __builtin_popcount(q)) / 2);
            r.d[rx] = rem << 16 | q;
            r.v = 0; nz(q, 2);
        }
    }

    void immediateOrBit(uint16_t op, int mode, int reg, int rx, int ss, int sz) {
        if ((op & 0x138) == 0x108) {                                    // MOVEP
            uint32_t a = r.a[reg] + sx16(fetch());
            int n = op & 0x40 ? 4 : 2;
            if (op & 0x80) for (int i = 0; i < n; i++) store(a + i * 2, r.d[rx] >> (8 * (n - 1 - i)), 1);
            else {
                uint32_t v = 0;
                for (int i = 0; i < n; i++) v = v << 8 | load(a + i * 2, 1);
                put({Ea::D, rx, 0}, v, n);
            }
            return;
        }
        if ((op & 0x100) || rx == 4) {                                  // BTST BCHG BCLR BSET
            uint32_t bit = op & 0x100 ? r.d[rx] : fetch();
            Ea e = ea(mode, reg, 1);
            int s = e.kind == Ea::D ? 4 : 1;
            bit &= s == 4 ? 31 : 7;
            uint32_t v = get(e, s), b = 1u << bit;
            r.z = !(v & b);
            if (s == 4) m.idle(ss == 0 ? 1 : (bit > 15 ? 2 : 1) + (ss == 2));
            if (ss == 1) put(e, v ^ b, s);
            if (ss == 2) put(e, v & ~b, s);
            if (ss == 3) put(e, v | b, s);
            return;
        }
        if (ss == 3 || rx == 7) throw Illegal{};
        uint32_t imm = sz == 4 ? fetch32() : fetch() & mask(sz);
        if ((op & 0x3F) == 0x3C) {                                      // to CCR / SR
            if (ss > 1 || (rx != 0 && rx != 1 && rx != 5)) throw Illegal{};
            if (ss == 1 && !privileged()) return;
            m.idle(6);
            uint16_t v = ss ? sr() : ccr();
            v = rx == 0 ? v | imm : rx == 1 ? v & imm : v ^ imm;
            if (ss) setSr(v); else setCcr(v);
            return;
        }
        Ea e = ea(mode, reg, sz);
        uint32_t v = get(e, sz);
        if (e.kind == Ea::D && sz == 4) m.idle(rx == 6 ? 1 : 2);
        switch (rx) {
            case 0: v |= imm; logic(v, sz); break;
            case 1: v &= imm; logic(v, sz); break;
            case 2: v = sub(v, imm, sz); break;
            case 3: v = add(v, imm, sz); break;
            case 5: v ^= imm; logic(v, sz); break;
            case 6: cmp(v, imm, sz); return;
        }
        put(e, v, sz);
    }

    void misc(uint16_t op, int mode, int reg, int rx, int ss, int sz) {
        if ((op & 0x1C0) == 0x1C0) {                                    // LEA
            uint32_t a = control(mode, reg);
            if (mode == 6 || (mode == 7 && reg == 3)) m.idle(1);
            r.a[rx] = a;
            return;
        }
        if ((op & 0x1C0) == 0x180) {                                    // CHK
            int32_t v = sx16(get(ea(mode, reg, 2), 2)), d = sx16(r.d[rx]);
            m.idle(3);
            r.z = (d & 0xFFFF) == 0; r.v = r.c = 0;
            if (d < 0 || d > v) { r.n = d < 0; exception(6, r.pc, 5); }
            return;
        }
        if (op & 0x100) throw Illegal{};
        switch (rx) {
        case 0: case 1: case 2: case 3: {
            if (ss == 3) {
                if (rx == 0) {                                          // MOVE from SR
                    Ea e = ea(mode, reg, 2);
                    if (e.kind == Ea::D) m.idle(1); else get(e, 2);
                    put(e, sr(), 2);
                } else if (rx == 2) { uint16_t v = uint16_t(get(ea(mode, reg, 2), 2)); m.idle(4); setCcr(v); }
                else if (rx == 3) { if (!privileged()) return; uint16_t v = uint16_t(get(ea(mode, reg, 2), 2)); m.idle(4); setSr(v); }
                else throw Illegal{};
                return;
            }
            Ea e = ea(mode, reg, sz);
            uint32_t v = get(e, sz);
            if (e.kind == Ea::D && sz == 4) m.idle(1);
            if (rx == 0) v = subx(0, v, sz);
            else if (rx == 1) { v = 0; logic(0, sz); }
            else if (rx == 2) v = sub(0, v, sz);
            else { v = ~v & mask(sz); logic(v, sz); }
            put(e, v, sz);
            return;
        }
        case 4:
            if (ss == 0) {                                              // NBCD
                Ea e = ea(mode, reg, 1);
                uint32_t v = get(e, 1);
                if (e.kind == Ea::D) m.idle(1);
                put(e, sbcd(0, v), 1);
            } else if (ss == 1) {
                if (mode == 0) { r.d[reg] = r.d[reg] >> 16 | r.d[reg] << 16; logic(r.d[reg], 4); }
                else {                                                  // PEA
                    uint32_t a = control(mode, reg);
                    if (mode == 6 || (mode == 7 && reg == 3)) m.idle(1);
                    push32(a);
                }
            } else if (mode == 0) {                                     // EXT
                if (ss == 2) { r.d[reg] = (r.d[reg] & 0xFFFF0000) | (sx8(r.d[reg]) & 0xFFFF); logic(r.d[reg], 2); }
                else { r.d[reg] = uint32_t(sx16(r.d[reg])); logic(r.d[reg], 4); }
            } else {                                                    // MOVEM to memory
                int s = ss == 2 ? 2 : 4;
                uint16_t list = fetch();
                if (mode == 4) {
                    uint32_t a = r.a[reg];
                    for (int i = 0; i < 16; i++) if (list >> i & 1) {
                        a -= s;
                        store(a, i < 8 ? r.a[7 - i] : r.d[15 - i], s);
                    }
                    r.a[reg] = a;
                } else {
                    uint32_t a = control(mode, reg);
                    for (int i = 0; i < 16; i++) if (list >> i & 1) { store(a, i < 8 ? r.d[i] : r.a[i - 8], s); a += s; }
                }
            }
            return;
        case 5: {                                                       // TST TAS
            if (op == 0x4AFC) throw Illegal{};
            Ea e = ea(mode, reg, ss == 3 ? 1 : sz);
            uint32_t v = get(e, ss == 3 ? 1 : sz);
            logic(v, ss == 3 ? 1 : sz);
            if (ss == 3) { if (e.kind == Ea::M) m.idle(1); put(e, v | 0x80, 1); }
            return;
        }
        case 6: {                                                       // MOVEM from memory
            if (ss < 2) throw Illegal{};
            int s = ss == 2 ? 2 : 4;
            uint16_t list = fetch();
            uint32_t a = mode == 3 ? r.a[reg] : control(mode, reg);
            for (int i = 0; i < 16; i++) if (list >> i & 1) {
                uint32_t v = load(a, s);
                if (s == 2) v = uint32_t(sx16(v));
                if (i < 8) r.d[i] = v; else r.a[i - 8] = v;
                a += s;
            }
            m.idle(2);
            if (mode == 3) r.a[reg] = a;
            return;
        }
        case 7:
            if (ss >= 2) {                                              // JSR JMP
                uint32_t a = control(mode, reg);
                m.idle(mode == 2 ? 2 : mode == 6 || (mode == 7 && reg == 3) ? 2 : mode == 7 && reg == 1 ? 0 : 1);
                if (ss == 2) push32(r.pc);
                r.pc = a;
                return;
            }
            if (ss != 1) throw Illegal{};
            switch (mode) {
                case 0: case 1: exception(32 + (op & 15), r.pc, 5); return;
                case 2: { int32_t d = sx16(fetch()); push32(r.a[reg]); r.a[reg] = r.a[7]; r.a[7] += d; return; }
                case 3: { r.a[7] = r.a[reg]; uint32_t v = pop32(); r.a[reg] = v; return; }
                case 4: if (privileged()) r.otherSp = r.a[reg]; return;
                case 5: if (privileged()) r.a[reg] = r.otherSp; return;
            }
            switch (op) {
                case 0x4E70: if (privileged()) m.idle(64); return;      // RESET
                case 0x4E71: return;
                case 0x4E72: if (privileged()) { setSr(fetch()); r.stopped = 1; } return;
                case 0x4E73: if (privileged()) { uint16_t s = pop16(); uint32_t p = pop32(); m.idle(2); setSr(s); r.pc = p; } return;
                case 0x4E75: r.pc = pop32(); m.idle(2); return;
                case 0x4E76: if (r.v) exception(7, r.pc, 5); return;
                case 0x4E77: { uint16_t s = pop16(); r.pc = pop32(); m.idle(2); setCcr(s); return; }
            }
        }
        throw Illegal{};
    }
};

} // namespace

void cpuReset(Amiga& m, uint32_t pc, uint32_t ssp) {
    m.cpu = CpuRegs{};
    m.cpu.pc = pc;
    m.cpu.s = 1;
    m.cpu.ipl = 7;
    m.cpu.a[7] = ssp;
    m.cpu.otherSp = ssp - 0x400;
}

void cpuStep(Amiga& m) {
    if (m.cpu.pc >= Amiga::RESLOAD && m.cpu.pc < Amiga::RESLOAD + 0x200) { m.service(); return; }
    Core(m).step();
}

uint16_t cpuSR(const Amiga& m) { return Core(const_cast<Amiga&>(m)).sr(); }
