// Loading, reset, and a replacement for the WHDLoad services the game's loader
// ("slave") calls. The machine traps when the CPU reaches the RESLOAD address range.
#include "amiga.h"
#include <cctype>
#include <cstdio>
#include <cstring>

static std::string lower(std::string s) { for (char& c : s) c = char(tolower(uint8_t(c))); return s; }

static uint32_t be32(const std::vector<uint8_t>& d, size_t p) {
    return p + 4 <= d.size() ? uint32_t(d[p]) << 24 | d[p + 1] << 16 | d[p + 2] << 8 | d[p + 3] : 0;
}

bool Amiga::load(std::vector<LhaFile> in, std::string& err) {
    std::string dir;
    slave.clear();
    for (auto& f : in) {
        std::string n = lower(f.name);
        if (n.size() < 6 || n.compare(n.size() - 6, 6, ".slave")) continue;
        if (!f.crcOk) { err = f.name + " is damaged (checksum mismatch)"; return false; }
        // An AmigaDOS executable with a single code hunk.
        const auto& d = f.data;
        size_t p = 0x18;
        size_t size = be32(d, 0x1C) * size_t(4);
        if (be32(d, 0) != 0x3F3 || be32(d, 8) != 1 || (be32(d, p) & 0x3FFFFFFF) != 0x3E9 || p + 8 + size > d.size() ||
            (p + 8 + size + 4 <= d.size() && be32(d, p + 8 + size) != 0x3F2) || size > SLAVE_SIZE || size < 0x34 ||
            memcmp(&d[p + 12], "WHDLOADS", 8)) { err = f.name + " is not a loader this runtime understands"; return false; }
        slave.assign(d.begin() + p + 8, d.begin() + p + 8 + size);
        dir = f.name.substr(0, f.name.find_last_of('/') + 1);
        break;
    }
    if (slave.empty()) { err = "no WHDLoad .slave file in the archive"; return false; }
    if (be32(slave, 0x10) != CHIP || be32(slave, 0x20) || be32(slave, 0x2C)) { err = "this game needs a different memory setup or a Kickstart ROM"; return false; }
    files.clear();
    for (auto& f : in) if (f.name.compare(0, dir.size(), dir) == 0) {
        f.name = lower(f.name.substr(dir.size()));
        files.push_back(std::move(f));
    }
    reset();
    return true;
}

void Amiga::reset() {
    memset(static_cast<AmigaState*>(this), 0, sizeof(AmigaState));
    message.clear();
    memcpy(ext, slave.data(), slave.size());
    // Vectors nobody has claimed lead to service().
    for (int i = 2; i < 48; i++) poke32(uint32_t(i) * 4, RESLOAD + 0x100 + uint32_t(i) * 2);
    copState = 4;
    cop1 = cop2 = 0x400;
    poke32(0x400, 0xFFFFFFFE);
    diwstrt = 0x2C81; diwstop = 0x2CC1; ddfstrt = 0x38; ddfstop = 0xD0;
    cia[0].ddra = 3;
    cia[0].mask = 8;                        // the system leaves the keyboard interrupt on
    for (auto& c : cia) { c.la = c.lb = c.ta = c.tb = 0xFFFF; }
    cpuReset(*this, SLAVE + peek16(SLAVE + 0x18), CHIP);
    cpu.a[0] = RESLOAD;
}

const LhaFile* Amiga::find(std::string name) const {
    name = lower(name);
    for (auto& f : files) if (f.name == name) return &f;
    return nullptr;
}

std::string Amiga::cstr(uint32_t a) const {
    std::string s;
    for (; s.size() < 200; a++) {
        uint16_t w = peek16(a);
        char c = char(a & 1 ? w : w >> 8);
        if (!c) break;
        s += c;
    }
    return s;
}

// A patch list: commands that change the game's code in memory. Bit 15 of a command means a
// 16-bit address, bit 14 no address at all (the IF / ENDIF kind).
void Amiga::applyPatches(uint32_t list, uint32_t base) {
    uint32_t p = list;
    int skip = 0;
    for (;;) {
        uint16_t cmd = peek16(p); p += 2;
        int op = cmd & 0xFF;
        if (op == 0) return;
        if (cmd & 0x4000) {
            if (op == 0x28) { if (skip) skip--; }                   // ENDIF
            else if (op >= 0x1D && op <= 0x21) skip++;              // IF CUSTOMn: every option is off
            else { halt("unknown patch command " + std::to_string(op)); return; }
            continue;
        }
        uint32_t a;
        if (cmd & 0x8000) { a = peek16(p); p += 2; } else { a = peek32(p); p += 4; }
        a += base;
        bool on = !skip;
        switch (op) {
            case 1: if (on) poke16(a, 0x4E75); break;                                                       // RTS
            case 2: case 3: {                                                                               // JMP, JSR
                uint32_t to = list + int16_t(peek16(p)); p += 2;
                if (on) { poke16(a, op == 2 ? 0x4EF9 : 0x4EB9); poke32(a + 2, to); }
                break;
            }
            case 7: if (on) poke16(a, peek16(p)); p += 2; break;
            case 8: if (on) poke32(a, peek32(p)); p += 4; break;
            default: halt("unknown patch command " + std::to_string(op)); return;
        }
    }
}

void Amiga::service() {
    uint32_t off = cpu.pc - RESLOAD;
    uint32_t *d = cpu.d, *a = cpu.a;
    if (off >= 0x100) {
        int vec = int(off - 0x100) / 2;
        if (vec >= 25 && vec < 32) {                                // an interrupt nobody handles: acknowledge it
            static const uint16_t bits[8] = {0, 7, 8, 0x70, 0x780, 0x1800, 0x2000, 0};
            intreq &= ~bits[vec - 24];
            uint16_t sr = peek16(a[7]);
            cpu.pc = peek32(a[7] + 2);
            a[7] += 6;
            cpu.ipl = sr >> 8 & 7; cpu.x = sr >> 4 & 1; cpu.n = sr >> 3 & 1; cpu.z = sr >> 2 & 1; cpu.v = sr >> 1 & 1; cpu.c = sr & 1;
            if (!(sr & 0x2000)) { std::swap(a[7], cpu.otherSp); cpu.s = 0; }
            idle(20);
            return;
        }
        char b[80];
        snprintf(b, sizeof b, "the game crashed (exception %d at $%06X)", vec, peek32(a[7] + 2));
        halt(b);
        return;
    }
    if (trace) fprintf(stderr, "service %02X d0=%08X d1=%08X d2=%08X a0=%08X a1=%08X\n", off, d[0], d[1], d[2], a[0], a[1]);
    switch (off) {
        case 0x04: halt("the loader stopped (reason " + std::to_string(int32_t(peek32(a[7] + 4))) + ")"); return;
        case 0x08: {                                                // LoadFile(name a0, to a1)
            const LhaFile* f = find(cstr(a[0]));
            if (!f) { halt("file not found: " + cstr(a[0])); return; }
            for (size_t i = 0; i < f->data.size(); i++) poke8(a[1] + uint32_t(i), f->data[i]);
            d[0] = uint32_t(f->data.size()); d[1] = 0;
            break;
        }
        case 0x20: break;                                           // FlushCache
        case 0x28: {                                                // DiskLoad(offset d0, size d1, disk d2, to a0)
            const LhaFile* f = find("disk." + std::to_string(d[2] & 0xFF));
            if (!f || size_t(d[0]) + d[1] > f->data.size()) { halt("read past the end of disk " + std::to_string(d[2] & 0xFF)); return; }
            for (uint32_t i = 0; i < d[1]; i++) poke8(a[0] + i, f->data[d[0] + i]);
            d[0] = 0xFFFFFFFF; d[1] = 0;
            break;
        }
        case 0x30: {                                                // CRC16(length d0, from a0)
            uint16_t c = 0;
            for (uint32_t i = 0; i < d[0]; i++) {
                uint16_t w = peek16(a[0] + i);
                c ^= uint8_t((a[0] + i) & 1 ? w : w >> 8);
                for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xA001 : c >> 1;
            }
            d[0] = c;
            break;
        }
        case 0x34:                                                  // Control(tags a0)
            // Options are off (so the intro plays), except CUSTOM3: it leaves out the loader's
            // changes for AGA machines, which an A500 does not need.
            for (uint32_t t = a[0]; peek32(t); t += 8) {
                int tag = peek32(t) & 0xFFFF;
                if (tag != 0x0C) poke32(t + 4, tag == 0x09);        // 0x0C sets a callback for WHDLoad's own screen
            }
            d[0] = 0xFFFFFFFF;
            break;
        case 0x64: applyPatches(a[0], a[1]); break;                 // Patch(list a0, to a1)
        default: {
            char b[80];
            snprintf(b, sizeof b, "the loader used an unsupported WHDLoad call ($%02X)", off);
            halt(b);
            return;
        }
    }
    cpu.pc = peek32(a[7]);
    a[7] += 4;
    idle(20);
}
