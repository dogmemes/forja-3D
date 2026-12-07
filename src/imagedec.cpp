// Forja 3D — ver imagedec.h
#include "imagedec.h"
#include <algorithm>
#include <cmath>
#include <cstring>

// ======================= inflate (zlib / deflate) =======================
namespace {
struct Bits {
    const uint8_t* p; size_t n, pos = 0; uint32_t buf = 0; int cnt = 0;
    int bit() {
        if (cnt == 0) { if (pos >= n) return -1; buf = p[pos++]; cnt = 8; }
        const int b = buf & 1; buf >>= 1; cnt--; return b;
    }
    int bits(int k) { int v = 0; for (int i = 0; i < k; i++) { const int b = bit(); if (b < 0) return -1; v |= b << i; } return v; }
};
struct Huff { uint16_t counts[16] = {}; uint16_t symbols[320] = {}; };
void build(Huff& h, const uint8_t* lengths, int n) {
    std::memset(h.counts, 0, sizeof h.counts);
    for (int i = 0; i < n; i++) h.counts[lengths[i]]++;
    h.counts[0] = 0;
    uint16_t offs[16] = {};
    for (int i = 1; i < 16; i++) offs[i] = offs[i - 1] + h.counts[i - 1];
    for (int i = 0; i < n; i++) if (lengths[i]) h.symbols[offs[lengths[i]]++] = (uint16_t)i;
}
int decodeSym(Bits& b, const Huff& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        const int bit = b.bit();
        if (bit < 0) return -1;
        code |= bit;
        const int count = h.counts[len];
        if (code - count < first) return h.symbols[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    return -1;
}
const uint16_t LBASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const uint8_t LEXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const uint16_t DBASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const uint8_t DEXT[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool inflateBlock(Bits& b, std::vector<uint8_t>& out, const Huff& lit, const Huff& dist) {
    for (;;) {
        int s = decodeSym(b, lit);
        if (s < 0) return false;
        if (s < 256) { out.push_back((uint8_t)s); continue; }
        if (s == 256) return true;
        s -= 257;
        if (s >= 29) return false;
        const int e = b.bits(LEXT[s]);
        if (e < 0) return false;
        const int length = LBASE[s] + e;
        const int ds = decodeSym(b, dist);
        if (ds < 0 || ds >= 30) return false;
        const int de = b.bits(DEXT[ds]);
        if (de < 0) return false;
        const size_t d = DBASE[ds] + de;
        if (d > out.size()) return false;
        const size_t start = out.size() - d;
        for (int i = 0; i < length; i++) out.push_back(out[start + i]);
    }
}
}  // namespace

bool inflateZlib(const uint8_t* data, size_t n, std::vector<uint8_t>& out) {
    if (n < 2) return false;
    Bits b{data + 2, n - 2};
    int last = 0;
    do {
        last = b.bit();
        const int type = b.bits(2);
        if (last < 0 || type < 0) return false;
        if (type == 0) {
            b.cnt = 0;
            if (b.pos + 4 > b.n) return false;
            const int len = b.p[b.pos] | (b.p[b.pos + 1] << 8);
            b.pos += 4;
            if (b.pos + len > b.n) return false;
            out.insert(out.end(), b.p + b.pos, b.p + b.pos + len);
            b.pos += len;
        } else if (type == 1) {
            static Huff lit, dist;
            static bool init = false;
            if (!init) {
                uint8_t l[288];
                for (int i = 0; i < 144; i++) l[i] = 8;
                for (int i = 144; i < 256; i++) l[i] = 9;
                for (int i = 256; i < 280; i++) l[i] = 7;
                for (int i = 280; i < 288; i++) l[i] = 8;
                build(lit, l, 288);
                uint8_t d[30];
                for (int i = 0; i < 30; i++) d[i] = 5;
                build(dist, d, 30);
                init = true;
            }
            if (!inflateBlock(b, out, lit, dist)) return false;
        } else if (type == 2) {
            const int hlit = b.bits(5) + 257, hdist = b.bits(5) + 1, hclen = b.bits(4) + 4;
            static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            uint8_t cl[19] = {};
            for (int i = 0; i < hclen; i++) cl[order[i]] = (uint8_t)b.bits(3);
            Huff ch; build(ch, cl, 19);
            uint8_t lens[320] = {};
            int i = 0;
            while (i < hlit + hdist) {
                const int s = decodeSym(b, ch);
                if (s < 0) return false;
                if (s < 16) lens[i++] = (uint8_t)s;
                else if (s == 16) { if (i == 0) return false; const int r = 3 + b.bits(2); const uint8_t pv = lens[i - 1]; for (int k = 0; k < r && i < 320; k++) lens[i++] = pv; }
                else if (s == 17) { const int r = 3 + b.bits(3); for (int k = 0; k < r && i < 320; k++) lens[i++] = 0; }
                else { const int r = 11 + b.bits(7); for (int k = 0; k < r && i < 320; k++) lens[i++] = 0; }
            }
            Huff lit, dist;
            build(lit, lens, hlit);
            build(dist, lens + hlit, hdist);
            if (!inflateBlock(b, out, lit, dist)) return false;
        } else return false;
    } while (!last);
    return true;
}

// ============================== PNG ==============================
namespace {
uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

bool decodePng(const uint8_t* d, size_t n, Image& out, std::string& err) {
    size_t pos = 8;
    int w = 0, h = 0, depth = 0, ctype = 0, inter = 0;
    std::vector<uint8_t> idat, pal, trns;
    while (pos + 8 <= n) {
        const uint32_t len = be32(d + pos);
        const char* type = (const char*)d + pos + 4;
        const uint8_t* c = d + pos + 8;
        if (pos + 12 + len > n) break;
        if (!std::memcmp(type, "IHDR", 4)) { w = (int)be32(c); h = (int)be32(c + 4); depth = c[8]; ctype = c[9]; inter = c[12]; }
        else if (!std::memcmp(type, "PLTE", 4)) pal.assign(c, c + len);
        else if (!std::memcmp(type, "tRNS", 4)) trns.assign(c, c + len);
        else if (!std::memcmp(type, "IDAT", 4)) idat.insert(idat.end(), c, c + len);
        else if (!std::memcmp(type, "IEND", 4)) break;
        pos += 12 + len;
    }
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) { err = "PNG sin tamaño"; return false; }
    if (inter) { err = "PNG entrelazado (guárdalo sin entrelazar)"; return false; }
    const int chans = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : 4;
    const int bpp = std::max(1, chans * depth / 8);
    const size_t stride = ((size_t)w * chans * depth + 7) / 8;
    std::vector<uint8_t> raw;
    raw.reserve((stride + 1) * h);
    if (!inflateZlib(idat.data(), idat.size(), raw) || raw.size() < (stride + 1) * h) { err = "PNG dañado"; return false; }
    std::vector<uint8_t> img(stride * h);
    for (int y = 0; y < h; y++) {
        const uint8_t f = raw[y * (stride + 1)];
        const uint8_t* src = &raw[y * (stride + 1) + 1];
        uint8_t* row = &img[y * stride];
        const uint8_t* up = y ? &img[(y - 1) * stride] : nullptr;
        for (size_t x = 0; x < stride; x++) {
            const int a = x >= (size_t)bpp ? row[x - bpp] : 0, b = up ? up[x] : 0, c = (up && x >= (size_t)bpp) ? up[x - bpp] : 0;
            int v = src[x];
            switch (f) {
                case 1: v += a; break;
                case 2: v += b; break;
                case 3: v += (a + b) / 2; break;
                case 4: { const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c); v += (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c); break; }
                default: break;
            }
            row[x] = (uint8_t)v;
        }
    }
    out.w = w; out.h = h;
    out.rgba.assign((size_t)w * h * 4, 255);
    auto sample = [&](const uint8_t* row, int x, int ch) -> int {
        if (depth == 8) return row[x * chans + ch];
        if (depth == 16) return row[(x * chans + ch) * 2];
        const int per = 8 / depth, byte = row[x / per], shift = (per - 1 - x % per) * depth;
        const int v = (byte >> shift) & ((1 << depth) - 1);
        return ctype == 3 ? v : v * 255 / ((1 << depth) - 1);
    };
    for (int y = 0; y < h; y++) {
        const uint8_t* row = &img[y * stride];
        for (int x = 0; x < w; x++) {
            uint8_t* o = &out.rgba[((size_t)y * w + x) * 4];
            if (ctype == 3) {
                const int i = sample(row, x, 0);
                if ((size_t)i * 3 + 2 < pal.size()) { o[0] = pal[i * 3]; o[1] = pal[i * 3 + 1]; o[2] = pal[i * 3 + 2]; }
                o[3] = (size_t)i < trns.size() ? trns[i] : 255;
            } else if (ctype == 0 || ctype == 4) {
                o[0] = o[1] = o[2] = (uint8_t)sample(row, x, 0);
                o[3] = ctype == 4 ? (uint8_t)sample(row, x, 1) : 255;
            } else {
                o[0] = (uint8_t)sample(row, x, 0); o[1] = (uint8_t)sample(row, x, 1); o[2] = (uint8_t)sample(row, x, 2);
                o[3] = ctype == 6 ? (uint8_t)sample(row, x, 3) : 255;
            }
        }
    }
    return true;
}

// ============================== JPG (baseline) ==============================
struct JHuff { uint8_t bits[17] = {}; uint8_t vals[256] = {}; int mincode[17], maxcode[18], valptr[17]; };
void jbuild(JHuff& h) {
    int code = 0, k = 0;
    for (int l = 1; l <= 16; l++) {
        h.valptr[l] = k; h.mincode[l] = code;
        code += h.bits[l]; k += h.bits[l];
        h.maxcode[l] = h.bits[l] ? code - 1 : -1;
        code <<= 1;
    }
    h.maxcode[17] = 0x7fffffff;
}
struct JComp { int id, h, v, tq, td = 0, ta = 0, pred = 0; std::vector<uint8_t> plane; int pw = 0, ph = 0; };
struct JReader {
    const uint8_t* d; size_t n, pos; uint32_t buf = 0; int cnt = 0; bool marker = false;
    int bit() {
        if (cnt == 0) {
            if (pos >= n || marker) { buf = 0; cnt = 8; }
            else {
                uint8_t b = d[pos++];
                if (b == 0xFF) { const uint8_t nx = pos < n ? d[pos] : 0; if (nx == 0) pos++; else { marker = true; b = 0; } }
                buf = b; cnt = 8;
            }
        }
        cnt--;
        return (buf >> cnt) & 1;
    }
    int bits(int k) { int v = 0; for (int i = 0; i < k; i++) v = (v << 1) | bit(); return v; }
    void reset() { cnt = 0; marker = false; }
};
int jdecode(JReader& r, const JHuff& h) {
    int code = 0;
    for (int l = 1; l <= 16; l++) {
        code = (code << 1) | r.bit();
        if (h.maxcode[l] >= 0 && code <= h.maxcode[l]) return h.vals[h.valptr[l] + code - h.mincode[l]];
    }
    return 0;
}
int extend(int v, int t) { return v < (1 << (t - 1)) ? v - (1 << t) + 1 : v; }
const uint8_t ZZ[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
                        35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

void idct(const float* in, uint8_t* out, int stride) {
    static float c[8][8];
    static bool init = false;
    if (!init) {
        for (int x = 0; x < 8; x++)
            for (int u = 0; u < 8; u++) c[x][u] = (u == 0 ? std::sqrt(0.5f) : 1.f) * std::cos((2 * x + 1) * u * 3.14159265f / 16) * 0.5f;
        init = true;
    }
    float tmp[64];
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) { float s = 0; for (int u = 0; u < 8; u++) s += c[x][u] * in[y * 8 + u]; tmp[y * 8 + x] = s; }
    for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) {
            float s = 0;
            for (int v = 0; v < 8; v++) s += c[y][v] * tmp[v * 8 + x];
            out[y * stride + x] = (uint8_t)std::clamp((int)std::lround(s + 128), 0, 255);
        }
}

bool decodeJpg(const uint8_t* d, size_t n, Image& out, std::string& err) {
    uint16_t q[4][64] = {};
    JHuff hdc[4], hac[4];
    std::vector<JComp> comps;
    int W = 0, H = 0, restart = 0;
    size_t pos = 2;
    while (pos + 4 <= n) {
        if (d[pos] != 0xFF) { pos++; continue; }
        const uint8_t m = d[pos + 1];
        pos += 2;
        if (m == 0xD8 || (m >= 0xD0 && m <= 0xD7) || m == 0x01 || m == 0xFF) continue;
        if (m == 0xD9) break;
        const size_t len = (d[pos] << 8) | d[pos + 1];
        const uint8_t* s = d + pos + 2;
        if (pos + len > n) break;
        if (m == 0xDB) {
            size_t i = 0;
            while (i + 65 <= len - 2) {
                const int pq = s[i] >> 4, tq = s[i] & 3;
                i++;
                for (int k = 0; k < 64; k++) { q[tq][ZZ[k]] = pq ? (uint16_t)((s[i] << 8) | s[i + 1]) : s[i]; i += pq ? 2 : 1; }
            }
        } else if (m == 0xC4) {
            size_t i = 0;
            while (i < len - 2) {
                const int tc = s[i] >> 4, th = s[i] & 3;
                JHuff& h = tc ? hac[th] : hdc[th];
                int total = 0;
                for (int k = 1; k <= 16; k++) { h.bits[k] = s[i + k]; total += h.bits[k]; }
                i += 17;
                for (int k = 0; k < total && k < 256; k++) h.vals[k] = s[i + k];
                i += total;
                jbuild(h);
            }
        } else if (m == 0xC0 || m == 0xC1) {
            H = (s[1] << 8) | s[2]; W = (s[3] << 8) | s[4];
            const int nc = s[5];
            for (int i = 0; i < nc; i++) { JComp c; c.id = s[6 + i * 3]; c.h = s[7 + i * 3] >> 4; c.v = s[7 + i * 3] & 15; c.tq = s[8 + i * 3]; comps.push_back(c); }
        } else if (m == 0xC2 || m == 0xC3 || (m >= 0xC5 && m <= 0xCF && m != 0xC8 && m != 0xCC)) {
            err = "JPG progresivo (guárdalo como JPG normal o PNG)";
            return false;
        } else if (m == 0xDD) {
            restart = (s[0] << 8) | s[1];
        } else if (m == 0xDA) {
            const int ns = s[0];
            for (int i = 0; i < ns; i++)
                for (JComp& c : comps) if (c.id == s[1 + i * 2]) { c.td = s[2 + i * 2] >> 4; c.ta = s[2 + i * 2] & 15; }
            if (comps.empty() || W <= 0 || H <= 0) { err = "JPG raro"; return false; }
            int hmax = 1, vmax = 1;
            for (auto& c : comps) { hmax = std::max(hmax, c.h); vmax = std::max(vmax, c.v); }
            const int mcuW = 8 * hmax, mcuH = 8 * vmax;
            const int mx = (W + mcuW - 1) / mcuW, my = (H + mcuH - 1) / mcuH;
            for (auto& c : comps) { c.pw = mx * c.h * 8; c.ph = my * c.v * 8; c.plane.assign((size_t)c.pw * c.ph, 0); }
            JReader r{d, n, pos + len};
            int count = 0;
            float blk[64];
            for (int y = 0; y < my; y++)
                for (int x = 0; x < mx; x++) {
                    if (restart && count && count % restart == 0) {
                        // salta el marcador RSTn
                        r.reset();
                        while (r.pos + 1 < n && !(d[r.pos] == 0xFF && d[r.pos + 1] >= 0xD0 && d[r.pos + 1] <= 0xD7)) r.pos++;
                        r.pos += 2;
                        for (auto& c : comps) c.pred = 0;
                    }
                    count++;
                    for (auto& c : comps)
                        for (int by = 0; by < c.v; by++)
                            for (int bx = 0; bx < c.h; bx++) {
                                int coef[64] = {};
                                const int t = jdecode(r, hdc[c.td]);
                                const int diff = t ? extend(r.bits(t), t) : 0;
                                c.pred += diff;
                                coef[0] = c.pred;
                                for (int k = 1; k < 64;) {
                                    const int rs = jdecode(r, hac[c.ta]);
                                    const int rr = rs >> 4, ss = rs & 15;
                                    if (ss == 0) { if (rr == 15) { k += 16; continue; } break; }
                                    k += rr;
                                    if (k > 63) break;
                                    coef[ZZ[k]] = extend(r.bits(ss), ss);
                                    k++;
                                }
                                for (int k = 0; k < 64; k++) blk[k] = (float)coef[k] * q[c.tq][k];
                                idct(blk, &c.plane[(size_t)(y * c.v * 8 + by * 8) * c.pw + x * c.h * 8 + bx * 8], c.pw);
                            }
                }
            out.w = W; out.h = H;
            out.rgba.assign((size_t)W * H * 4, 255);
            for (int yy = 0; yy < H; yy++)
                for (int xx = 0; xx < W; xx++) {
                    auto at = [&](const JComp& c) { return (float)c.plane[(size_t)(yy * c.v / vmax) * c.pw + xx * c.h / hmax]; };
                    uint8_t* o = &out.rgba[((size_t)yy * W + xx) * 4];
                    if (comps.size() >= 3) {
                        const float Y = at(comps[0]), cb = at(comps[1]) - 128, cr = at(comps[2]) - 128;
                        o[0] = (uint8_t)std::clamp((int)(Y + 1.402f * cr), 0, 255);
                        o[1] = (uint8_t)std::clamp((int)(Y - 0.344136f * cb - 0.714136f * cr), 0, 255);
                        o[2] = (uint8_t)std::clamp((int)(Y + 1.772f * cb), 0, 255);
                    } else o[0] = o[1] = o[2] = (uint8_t)at(comps[0]);
                }
            return true;
        }
        pos += len;
    }
    err = "JPG sin imagen";
    return false;
}
}  // namespace

bool decodeImage(const std::string& bytes, Image& out, std::string* err) {
    std::string e;
    const uint8_t* d = (const uint8_t*)bytes.data();
    bool ok = false;
    if (bytes.size() > 8 && d[0] == 0x89 && d[1] == 'P') ok = decodePng(d, bytes.size(), out, e);
    else if (bytes.size() > 4 && d[0] == 0xFF && d[1] == 0xD8) ok = decodeJpg(d, bytes.size(), out, e);
    else e = "No es PNG ni JPG";
    if (!ok && err) *err = e;
    return ok;
}
