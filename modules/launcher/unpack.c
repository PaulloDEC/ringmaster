/* See unpack.h. */
#include "unpack.h"
#include <string.h>

/* ------------------------------------------------------------ SHA-256 (FIPS 180-4) */
static const uint32_t K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
    0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
    0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
    0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
static void block(Sha256 *s, const uint8_t *p)
{
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++)
        w[i] = w[i - 16] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, s->h, sizeof v);
    for (int i = 0; i < 64; i++) {
        uint32_t a = v[0], e = v[4];
        uint32_t t = v[7] + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & v[5]) ^ (~e & v[6])) + K[i] + w[i];
        uint32_t u = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & v[1]) ^ (a & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 28); v[4] += t; v[0] = t + u;
    }
    for (int i = 0; i < 8; i++) s->h[i] += v[i];
}
void sha256_init(Sha256 *s)
{
    static const uint32_t h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    memcpy(s->h, h, sizeof h); s->len = 0; s->n = 0;
}
void sha256_add(Sha256 *s, const void *data, size_t n)
{
    const uint8_t *p = data; s->len += n;
    while (n) {
        if (!s->n && n >= 64) { block(s, p); p += 64; n -= 64; continue; }
        size_t k = 64 - s->n; if (k > n) k = n;
        memcpy(s->buf + s->n, p, k); s->n += (unsigned)k; p += k; n -= k;
        if (s->n == 64) { block(s, s->buf); s->n = 0; }
    }
}
void sha256_end(Sha256 *s, uint8_t out[32])
{
    uint64_t bits = s->len * 8; uint8_t pad[72] = { 0x80 }, l[8];
    size_t z = (s->n < 56 ? 56 : 120) - s->n;
    for (int i = 0; i < 8; i++) l[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha256_add(s, pad, z); sha256_add(s, l, 8);
    for (int i = 0; i < 32; i++) out[i] = (uint8_t)(s->h[i / 4] >> (24 - 8 * (i % 4)));
}

/* ------------------------------------------------------------ DEFLATE */
typedef struct { const uint8_t *in; size_t n, at; uint32_t bits; int nb, bad; } In;
static uint32_t get(In *s, int n)
{
    while (s->nb < n) {
        if (s->at >= s->n) { s->bad = 1; return 0; }
        s->bits |= (uint32_t)s->in[s->at++] << s->nb; s->nb += 8;
    }
    uint32_t v = s->bits & ((1u << n) - 1);
    s->bits >>= n; s->nb -= n;
    return v;
}
typedef struct { uint16_t count[16], sym[288]; } Huff;
/* canonical code from lengths; 0 = more codes than fit */
static int huff(Huff *h, const uint8_t *len, int n)
{
    uint16_t at[16]; int left = 1;
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++) h->count[len[i]]++;
    for (int l = 1; l < 16; l++) { left = left * 2 - h->count[l]; if (left < 0) return 0; }
    at[1] = 0;
    for (int l = 1; l < 15; l++) at[l + 1] = (uint16_t)(at[l] + h->count[l]);
    for (int i = 0; i < n; i++) if (len[i]) h->sym[at[len[i]]++] = (uint16_t)i;
    h->count[0] = 0;
    return 1;
}
static int sym(In *s, const Huff *h)
{
    int code = 0, first = 0, idx = 0;
    for (int l = 1; l < 16; l++) {
        code |= (int)get(s, 1);
        if (s->bad) return -1;
        int c = h->count[l];
        if (code - c < first) return h->sym[idx + (code - first)];
        idx += c; first = (first + c) << 1; code <<= 1;
    }
    s->bad = 1;
    return -1;
}
int inflate_raw(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen)
{
    static const uint16_t lb[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const uint8_t le[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const uint16_t db[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const uint8_t de[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    static const uint8_t order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    In s = { in, inlen, 0, 0, 0, 0 };
    size_t o = 0; int last;
    do {
        last = (int)get(&s, 1);
        int type = (int)get(&s, 2);
        if (s.bad || type == 3) return 0;
        if (type == 0) {
            s.bits = 0; s.nb = 0;                    /* to the next whole byte */
            if (s.at + 4 > s.n) return 0;
            unsigned n = s.in[s.at] | s.in[s.at + 1] << 8, c = s.in[s.at + 2] | s.in[s.at + 3] << 8;
            s.at += 4;
            if ((n ^ c) != 0xFFFF || n > s.n - s.at || n > outlen - o) return 0;
            memcpy(out + o, s.in + s.at, n); o += n; s.at += n;
            continue;
        }
        uint8_t len[320]; Huff ll, dd; int nl = 288, nd = 30;
        if (type == 1) {
            for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            for (int i = 0; i < 30; i++) len[288 + i] = 5;
        } else {
            nl = (int)get(&s, 5) + 257; nd = (int)get(&s, 5) + 1;
            int nc = (int)get(&s, 4) + 4, i = 0;
            if (s.bad || nl > 286 || nd > 30) return 0;
            memset(len, 0, 19);
            for (int k = 0; k < nc; k++) len[order[k]] = (uint8_t)get(&s, 3);
            if (s.bad || !huff(&ll, len, 19)) return 0;
            while (i < nl + nd) {
                int y = sym(&s, &ll), rep, v = 0;
                if (y < 0) return 0;
                if (y < 16) { len[i++] = (uint8_t)y; continue; }
                if (y == 16) { if (!i) return 0; v = len[i - 1]; rep = 3 + (int)get(&s, 2); }
                else rep = y == 17 ? 3 + (int)get(&s, 3) : 11 + (int)get(&s, 7);
                if (s.bad || i + rep > nl + nd) return 0;
                while (rep--) len[i++] = (uint8_t)v;
            }
        }
        if (!huff(&ll, len, nl) || !huff(&dd, len + nl, nd)) return 0;
        for (;;) {
            int y = sym(&s, &ll);
            if (y < 0) return 0;
            if (y < 256) { if (o >= outlen) return 0; out[o++] = (uint8_t)y; continue; }
            if (y == 256) break;
            y -= 257; if (y > 28) return 0;
            size_t n = lb[y] + get(&s, le[y]);
            int d = sym(&s, &dd); if (d < 0 || d > 29) return 0;
            size_t back = db[d] + get(&s, de[d]);
            if (s.bad || back > o || n > outlen - o) return 0;
            for (; n; n--, o++) out[o] = out[o - back];
        }
    } while (!last);
    return !s.bad && o == outlen;
}
