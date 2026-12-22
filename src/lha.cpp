#include "lha.h"
#include <cstring>

namespace {

struct Bits {
    const uint8_t* p; size_t n; size_t pos = 0;     // pos in bits
    unsigned peek(int c) const {
        unsigned v = 0;
        for (int i = 0; i < c; i++) {
            size_t b = pos + i;
            unsigned bit = (b >> 3) < n ? (p[b >> 3] >> (7 - (b & 7))) & 1 : 0;
            v = v << 1 | bit;
        }
        return v;
    }
    unsigned get(int c) { unsigned v = peek(c); pos += c; return v; }
    bool overrun() const { return pos > n * 8 + 64; }
};

// Canonical Huffman decoder.
struct Huff {
    int single = -1;
    unsigned count[17], first[17], offs[17];
    std::vector<int> syms;
    bool build(const std::vector<int>& len) {
        single = -1;
        memset(count, 0, sizeof count);
        for (int l : len) if (l) { if (l > 16) return false; count[l]++; }
        unsigned code = 0, o = 0;
        for (int l = 1; l <= 16; l++) {
            first[l] = code; offs[l] = o;
            o += count[l];
            code = (code + count[l]) << 1;
        }
        syms.clear();
        for (int l = 1; l <= 16; l++)
            for (size_t s = 0; s < len.size(); s++) if (len[s] == l) syms.push_back(int(s));
        return true;
    }
    int decode(Bits& b) const {
        if (single >= 0) return single;
        unsigned code = 0;
        for (int l = 1; l <= 16; l++) {
            code = code << 1 | b.get(1);
            if (count[l] && code >= first[l] && code - first[l] < count[l]) return syms[offs[l] + code - first[l]];
        }
        return -1;
    }
};

bool readPtLen(Bits& b, Huff& h, int nn, int nbit, int special) {
    std::vector<int> len(nn, 0);
    int n = int(b.get(nbit));
    if (!n) { h.single = int(b.get(nbit)); return true; }
    if (n > nn) return false;
    for (int i = 0; i < n;) {
        int c = int(b.get(3));
        if (c == 7) while (b.get(1)) if (++c > 16) return false;
        len[i++] = c;
        if (i == special) for (int k = int(b.get(2)); k-- > 0 && i < nn;) len[i++] = 0;
    }
    return h.build(len);
}

bool readCLen(Bits& b, Huff& h, const Huff& pt) {
    std::vector<int> len(510, 0);
    int n = int(b.get(9));
    if (!n) { h.single = int(b.get(9)); return true; }
    if (n > 510) return false;
    for (int i = 0; i < n;) {
        int c = pt.decode(b);
        if (c < 0) return false;
        if (c <= 2) {
            int z = c == 0 ? 1 : c == 1 ? int(b.get(4)) + 3 : int(b.get(9)) + 20;
            while (z-- > 0 && i < 510) len[i++] = 0;
        } else len[i++] = c - 2;
    }
    return h.build(len);
}

bool unpack(const uint8_t* src, size_t n, size_t outSize, int dicBits, std::vector<uint8_t>& out) {
    Bits b{src, n};
    const int np = dicBits == 15 || dicBits == 16 ? dicBits + 1 : 14;
    const int pbit = np > 15 ? 5 : 4;
    const size_t dic = size_t(1) << dicBits;
    out.clear(); out.reserve(outSize);
    unsigned block = 0;
    Huff c, p;
    while (out.size() < outSize) {
        if (!block) {
            block = b.get(16);
            if (!block) block = 65536;
            Huff t;
            if (!readPtLen(b, t, 19, 5, 3) || !readCLen(b, c, t) || !readPtLen(b, p, np, pbit, -1)) return false;
        }
        block--;
        int s = c.decode(b);
        if (s < 0 || b.overrun()) return false;
        if (s < 256) { out.push_back(uint8_t(s)); continue; }
        int ln = s - 256 + 3, q = p.decode(b);
        if (q < 0) return false;
        size_t dist = q ? (size_t(1) << (q - 1)) + b.get(q - 1) : 0;
        if (dist >= dic) return false;
        while (ln-- && out.size() < outSize)
            out.push_back(dist < out.size() ? out[out.size() - 1 - dist] : uint8_t(' '));
    }
    return true;
}

uint16_t crc16(const std::vector<uint8_t>& d) {
    uint16_t c = 0;
    for (uint8_t x : d) {
        c ^= x;
        for (int i = 0; i < 8; i++) c = c & 1 ? c >> 1 ^ 0xA001 : c >> 1;
    }
    return c;
}

} // namespace

bool readLha(const std::vector<uint8_t>& a, std::vector<LhaFile>& out, std::string& err) {
    auto u16 = [&](size_t p) { return p + 2 <= a.size() ? unsigned(a[p] | a[p + 1] << 8) : 0u; };
    auto u32 = [&](size_t p) { return size_t(u16(p)) | size_t(u16(p + 2)) << 16; };
    size_t p = 0;
    out.clear();
    while (p + 22 < a.size() && a[p]) {
        if (a[p + 2] != '-' || a[p + 6] != '-') { err = "not an LHA archive"; return false; }
        std::string method(a.begin() + p + 2, a.begin() + p + 7), name, dir;
        size_t packed = u32(p + 7), size = u32(p + 11), q, end;
        int level = a[p + 20];
        unsigned crc;
        auto ext = [&](size_t s) {          // walks the extended headers; q is just past a size field
            while (s >= 3 && q + s <= a.size()) {
                std::string body(a.begin() + q + 1, a.begin() + q + s - 2);
                if (a[q] == 1) name = body;
                if (a[q] == 2) { dir = body; for (char& ch : dir) if (uint8_t(ch) == 0xFF) ch = '/'; }
                q += s;
                s = u16(q - 2);
            }
        };
        if (level < 2) {
            size_t nl = a[p + 21];
            if (p + 24 + nl > a.size()) { err = "truncated archive"; return false; }
            name.assign(a.begin() + p + 22, a.begin() + p + 22 + nl);
            crc = u16(p + 22 + nl);
            q = p + a[p] + 2;
            size_t base = q;
            if (level == 1) ext(u16(q - 2));
            end = base + packed;
        } else if (level == 2) {
            crc = u16(p + 21);
            q = p + 26;
            ext(u16(p + 24));
            q = p + u16(p);
            end = q + packed;
        } else { err = "unsupported LHA header level"; return false; }
        if (end > a.size() || q > end || size > (64u << 20)) { err = "truncated archive"; return false; }
        LhaFile f;
        f.name = dir + name;
        for (char& ch : f.name) if (ch == '\\') ch = '/';
        f.name = f.name.c_str();            // Amiga LhA stores the file comment after a NUL
        bool ok = true;
        if (method == "-lh0-") f.data.assign(a.begin() + q, a.begin() + end);
        else if (method >= "-lh4-" && method <= "-lh7-") {
            static const int bits[] = {12, 13, 15, 16};
            ok = unpack(&a[q], end - q, size, bits[method[3] - '4'], f.data);
        } else if (method != "-lhd-") { err = "unsupported LHA method " + method; return false; }
        f.crcOk = ok && crc16(f.data) == crc;
        if (method != "-lhd-") out.push_back(std::move(f));
        p = end;
    }
    return !out.empty();
}
