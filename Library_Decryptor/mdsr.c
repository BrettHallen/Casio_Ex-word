/*
 * mdsr.c - portable re-implementation of the "MDSR2" cipher used by
 * CASIO EX-word add-in dictionary installers (MDSR2.dll).
 *
 * Written from a clean-room analysis of the DLL's behaviour. It reproduces
 * the cipher bit for bit, including the DLL's home-made software floating
 * point (truncating, non-IEEE), which is what makes the keystream.
 *
 * Structure of the cipher:
 *   - A key schedule runs a chaotic 2-D map (rotate-and-scale, Ikeda-like)
 *     driven by the key bytes and keeps 16 words of its output.
 *   - Encrypt/decrypt re-seed the map from that schedule and a 16-byte IV
 *     (the first 16 bytes of the key), and generate 24 keystream bytes
 *     per 24-byte block.
 *   - Each block is chained with a running byte sum, XORed with the
 *     keystream, then its bytes are permuted (permutation from an LCG
 *     seeded with key bytes 4..7).
 */
#include <stdint.h>
#include <string.h>
#include "mdsr.h"
#include "mdsr_table.h"

typedef uint32_t sf;               /* soft float: IEEE single bit layout */

#define HI(x)   ((uint32_t)(x) >> 16)

/* ------------------------------------------------------------------ */
/* Software floating point, replicating the DLL exactly.               */
/* ------------------------------------------------------------------ */

static sf sf_add(sf a, sf b)
{
    uint32_t ea = HI(a) & 0x7f80, eb = HI(b) & 0x7f80;
    uint32_t sa, sb, ma, mb, big, small, sbig, ssmall;
    int32_t d, e;

    if (ea == 0) return b;
    if (eb == 0) return a;
    ea >>= 7; eb >>= 7;
    sa = HI(a) & 0x8000; sb = HI(b) & 0x8000;
    ma = (a & 0x7fffff) | 0x800000;
    mb = (b & 0x7fffff) | 0x800000;
    d = (int32_t)ea - (int32_t)eb;

    if (d > 0 || (d == 0 && ma >= mb)) {
        if (d != 0 && d >= 24) return a;
        if (ea == 0xff) return a;
        mb >>= d;
        big = ma; small = mb; sbig = sa; ssmall = sb; e = (int32_t)ea;
    } else {
        d = -d;
        if (d >= 24) return b;
        if (eb == 0xff) return b;
        ma >>= d;
        big = mb; small = ma; sbig = sb; ssmall = sa; e = (int32_t)eb;
    }
    if ((uint16_t)sbig != (uint16_t)ssmall) small = (uint32_t)-(int32_t)small;
    big += small;
    if (big == 0) return 0;

    if ((HI(big) & 0xff80) == 0) {
        while (!(big & 0x800000)) {
            if (e <= 0) return sbig << 16;          /* signed zero */
            big <<= 1; e--;
        }
    } else if (HI(big) & 0xff00) {
        while (HI(big) & 0xff00) {
            if (e >= 0x7ff) return ((sbig | 0x7fff) << 16) | 0xffff;
            big >>= 1;
            big &= 0x7fffffff;
            e++;
        }
    }
    {
        uint16_t hi = (uint16_t)(((uint32_t)e << 7) | ((big >> 16) & 0x7f) | sbig);
        return ((uint32_t)hi << 16) | (big & 0xffff);
    }
}

static sf sf_sub(sf a, sf b) { return sf_add(a, b ^ 0x80000000u); }

static sf sf_mul(sf a, sf b)
{
    uint32_t ea = HI(a) & 0x7f80, eb = HI(b) & 0x7f80;
    uint32_t sign = (HI(a) ^ HI(b)) & 0x8000;
    uint32_t ma, mb, r;
    int32_t e;

    if (ea == 0x7f80) {
        if (eb == ea) return 0x7fffffffu | (sign << 16);
        return a | (sign << 16);
    }
    if (ea == 0 || eb == 0) return sign << 16;
    if (eb == 0x7f80) return b | (sign << 16);

    ma = ((a & 0x7fffff) | 0x800000) << 7;
    mb = ((b & 0x7fffff) | 0x800000) << 7;
    e = (int32_t)(eb >> 7) + (int32_t)(ea >> 7) - 0x84;
    r = (((ma & 0xffff) * HI(mb)) + ((mb & 0xffff) * HI(ma))) >> 16;
    r += HI(mb) * HI(ma);

    if ((HI(r) & 0xff80) == 0) {
        while (!(r & 0x800000)) { r <<= 1; e--; }
    } else {
        while (HI(r) & 0xff00) { r >>= 1; e++; }
    }
    if ((int16_t)e <= 0) return sign << 16;
    if ((int16_t)e >= 0xff) return 0x7fffffffu | (sign << 16);
    {
        uint16_t hi = (uint16_t)(((r >> 16) & 0x7f) | ((uint32_t)e << 7) | sign);
        return ((uint32_t)hi << 16) | (r & 0xffff);
    }
}

/* Integer -> float conversion, as done by x87 fild/fstp (round to nearest). */
static sf sf_from_u32(uint32_t v)
{
    float f = (float)(uint64_t)v;
    sf r; memcpy(&r, &f, 4); return r;
}

static sf sf_from_double(double v)
{
    float f = (float)v;
    sf r; memcpy(&r, &f, 4); return r;
}

static sf sf_sin(sf x)
{
    uint32_t sign = HI(x) & 0x8000;
    uint32_t e = HI(x) & 0x7f80;
    uint32_t m, idx, shift;
    int32_t ne;
    sf f;

    if (e == 0x7f80) return 0x7fffffffu | ((sign | 0x7fff) << 16);
    if ((x & 0x7fffffff) > 0x43fe7811) return 0;
    if (e == 0) return sign << 16;
    e >>= 7;
    if (e < 0x73) return x;
    if (e == 0x73 && (x & 0x7fffff) < 0x689769) return x;

    m = (x & 0x7fffff) | 0x800000;
    if ((int16_t)(e - 127) > 0) {
        uint32_t rem = (m << ((e - 127) & 31)) % 0x3243f6c;   /* mod 2*pi */
        if (rem > 0x1921fb6) {                                  /* > pi    */
            sign ^= 0x8000;
            rem -= 0x1921fb6;
        }
        if ((rem >> 16) > 0xff) rem = 0x1921fb6 - rem;
        idx = (rem >> 16) & 0xffff;
        shift = 16;
    } else {
        shift = 16 - (uint32_t)(int32_t)(int16_t)(e - 127);
        idx = m >> (shift & 31);
    }
    /* The DLL converts the table entry's *bit pattern* as an integer. */
    f = sf_from_u32(mdsr_sin_table[idx]);
    ne = (int32_t)((HI(f) >> 7) & 0xff) - (int32_t)shift;
    if ((int16_t)ne <= 0) return sign << 16;
    if ((int16_t)ne >= 0xff) return 0x7fffffffu | ((sign | 0x7fff) << 16);
    {
        uint16_t hi = (uint16_t)((HI(f) & 0x7f) | ((uint32_t)ne << 7) | sign);
        return ((uint32_t)hi << 16) | (f & 0xffff);
    }
}

static const sf SF_HALF_PI = 0x3fc90fdb;

static sf sf_cos(sf x)
{
    if ((x & 0x7fffffff) > 0x43fe7811) return 0x3f800000;
    return sf_sin(sf_sub(SF_HALF_PI, x));
}

/* ------------------------------------------------------------------ */
/* Cipher state                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    sf f[17];            /* f[i] = float at object offset 4*i (0x00..0x40) */
    sf g[8];             /* offsets 0x44..0x60 (zero)                     */
    sf theta;            /* offset 0xcc                                   */
    uint8_t K[256];      /* offset 0xfc: key / IV bytes                   */
    sf sched[40];        /* offset 0x1fc                                  */
    int klen;            /* 0x29c */
    int kidx;            /* 0x2a4 */
    int kwrap;           /* 0x2b0 */
    sf x, y;             /* outputs at 0x320 / 0x324                      */
    uint8_t ks[24];      /* keystream block, 0x43c                        */
    uint8_t P[24];       /* permutation, 0x908                            */
    uint8_t Q[24];       /* partial-block permutation, 0x920              */
    int nQ;
} mdsr_obj;

#define F(off) (o->f[(off) / 4])

static void obj_init(mdsr_obj *o)
{
    static const double init[17] = {
        0.995, 0.5, 0.5, 0.75, 0.75, 1.0, 1.0, 0.75, 0.75,
        1.0, 1.0, -1.0, -1.0, 1.5, 2.3, 1.0, 1.0
    };
    int i;
    memset(o, 0, sizeof *o);
    for (i = 0; i < 17; i++) o->f[i] = sf_from_double(init[i]);
}

/* One iteration of the chaotic map. */
static void obj_step(mdsr_obj *o)
{
    sf c, s, t1, t2, t3;
    uint32_t b;

    o->theta = sf_add(sf_add(sf_mul(F(0x04), F(0x34)), F(0x38)), F(0x14));

    if (o->kidx == o->klen) o->kidx = o->kwrap;
    b = ((o->K[o->kidx] & (uint8_t)F(0x34) & (uint8_t)F(0x38)) * (uint8_t)o->theta) & 0xff;
    o->kidx++;
    o->theta = sf_add(o->theta, sf_from_double((double)(int32_t)b * 0.004));

    c = sf_cos(o->theta);
    s = sf_sin(o->theta);

    t1 = sf_mul(s, F(0x38));
    t2 = sf_mul(c, F(0x34));
    t3 = sf_sub(t2, t1);
    o->x = sf_add(sf_mul(F(0x00), t3), F(0x24));

    t1 = sf_mul(c, F(0x38));
    t2 = sf_mul(s, F(0x34));
    t3 = sf_add(t2, t1);
    o->y = sf_add(sf_mul(F(0x00), t3), F(0x28));

    F(0x34) = o->x;
    F(0x38) = o->y;
}

/* 24 bytes of keystream from four map iterations. */
static void obj_keystream(mdsr_obj *o)
{
    int i;
    for (i = 0; i < 4; i++) {
        obj_step(o);
        o->ks[6 * i + 0] = (uint8_t)(o->x);
        o->ks[6 * i + 1] = (uint8_t)(o->x >> 8);
        o->ks[6 * i + 2] = (uint8_t)(o->x >> 16);
        o->ks[6 * i + 3] = (uint8_t)(o->y);
        o->ks[6 * i + 4] = (uint8_t)(o->y >> 8);
        o->ks[6 * i + 5] = (uint8_t)(o->y >> 16);
    }
}

static void obj_set_key_bytes(mdsr_obj *o, const uint8_t *key, uint32_t len)
{
    memset(o->K, 0, sizeof o->K);
    memcpy(o->K, key, len < 256 ? len : 256);
    o->klen = (int)len;
}

/* Key schedule: produces 16 words. */
static void obj_schedule(mdsr_obj *o, const uint8_t *key, uint32_t len, sf out[16])
{
    uint32_t sum = 0, i, n;
    obj_set_key_bytes(o, key, len);
    o->kidx = 0; o->kwrap = 0;
    for (i = 0; i < len; i++) sum += key[i];
    n = sum & 0xff;
    for (i = 0; i < n; i++) obj_step(o);
    for (i = 0; i < 8; i++) {
        obj_step(o);
        out[2 * i] = o->x;
        out[2 * i + 1] = o->y;
    }
}

static uint32_t lcg(uint32_t *s)
{
    *s = ((0x3039u - *s * 0x3e39b193u) >> 16) & 0x7fff;
    return *s;
}

static void obj_perm(mdsr_obj *o, uint32_t seed)
{
    int i;
    for (i = 0; i < 24; i++) o->P[i] = (uint8_t)i;
    for (i = 0; i < 24; i++) {
        uint32_t j = lcg(&seed) % 24;
        uint8_t t = o->P[i]; o->P[i] = o->P[j]; o->P[j] = t;
    }
}

static void obj_partial_perm(mdsr_obj *o, int n)
{
    int i, k = 0;
    for (i = 0; i < 24; i++)
        if ((int)o->P[i] < n) o->Q[k++] = o->P[i];
    o->nQ = k;
}

static sf c004(void) { return sf_from_double(0.004); }

static void add_scaled(sf *dst, uint32_t v, int subtract)
{
    sf t = sf_mul(sf_from_u32(v & 0xff), c004());
    *dst = subtract ? sf_sub(*dst, t) : sf_add(*dst, t);
}

/* Re-seed the map from the schedule and IV. */
static void obj_reseed(mdsr_obj *o)
{
    uint32_t S = 0, T = 0, u, v;
    int m, k;
    const uint8_t *K = o->K;

    for (k = 0; k < 16; k++) o->f[1 + k] = o->sched[k];   /* 0x04..0x40 */

    for (m = 0; m < o->klen; m++) {
        for (k = m; k < o->klen; k++) T += K[k];
        if (m == 0) S = T;
    }

    add_scaled(&F(0x24), K[0] ^ S, 0);
    add_scaled(&F(0x28), K[1] ^ S, 1);
    add_scaled(&F(0x2c), K[2] ^ S, 0);
    add_scaled(&F(0x30), S, 0);
    add_scaled(&F(0x34), K[3] ^ T, 0);
    add_scaled(&F(0x38), K[4] ^ T, 1);
    add_scaled(&F(0x3c), K[5] ^ T, 0);
    add_scaled(&F(0x40), T, 0);
    u = T + S;
    add_scaled(&F(0x04), (K[6] + K[0]) ^ u, 0);
    add_scaled(&F(0x08), (K[7] + K[1]) ^ u, 0);
    add_scaled(&F(0x0c), (K[8] + K[2]) ^ u, 0);
    add_scaled(&F(0x10), u, 0);
    v = T - S;
    add_scaled(&F(0x14), (K[9] + K[3]) ^ v, 0);
    add_scaled(&F(0x18), (K[10] + K[4]) ^ v, 0);
    add_scaled(&F(0x1c), (K[11] + K[5]) ^ v, 0);
    add_scaled(&F(0x20), v, 0);

    for (k = 0; k < 3; k++) {
        F(0x24 + 4 * k) = sf_add(F(0x24 + 4 * k), o->g[4 + k]);  /* +0x54 */
        F(0x34 + 4 * k) = sf_add(F(0x34 + 4 * k), o->g[k]);      /* +0x44 */
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void mdsr_init(mdsr_ctx *ctx, const uint8_t *key, uint32_t len)
{
    mdsr_obj o;
    uint32_t n = len < 16 ? len : 16;
    sf sched[16];
    int i;

    memset(ctx, 0, sizeof *ctx);
    memcpy(ctx->iv, key, n);
    ctx->seed = (uint32_t)ctx->iv[4] | ((uint32_t)ctx->iv[5] << 8) |
                ((uint32_t)ctx->iv[6] << 16) | ((uint32_t)ctx->iv[7] << 24);
    obj_init(&o);
    obj_schedule(&o, key, len, sched);
    for (i = 0; i < 16; i++) ctx->sched[i] = sched[i];
}

static void setup(mdsr_obj *o, const mdsr_ctx *ctx)
{
    int i;
    obj_init(o);
    obj_perm(o, ctx->seed);
    for (i = 0; i < 16; i++) o->sched[i] = ctx->sched[i];
    obj_set_key_bytes(o, ctx->iv, 16);
    obj_reseed(o);
    o->kidx = 0;
    o->kwrap = 0;
}

void mdsr_encrypt(const mdsr_ctx *ctx, const uint8_t *src, uint8_t *dst, size_t size)
{
    mdsr_obj o;
    uint8_t blk[24];
    setup(&o, ctx);
    while (size > 0) {
        size_t n = size >= 24 ? 24 : size, i;
        uint8_t acc = 0;
        obj_keystream(&o);
        memcpy(blk, src, n);
        for (i = 0; i + 1 < n; i++) { acc += blk[i]; blk[i + 1] ^= acc; }
        for (i = 0; i < n; i++) blk[i] ^= o.ks[i];
        if (n == 24) {
            for (i = 0; i < 24; i++) dst[o.P[i]] = blk[i];
        } else {
            obj_partial_perm(&o, (int)n);
            for (i = 0; i < n; i++) dst[o.Q[i]] = blk[i];
        }
        src += n; dst += n; size -= n;
    }
}

void mdsr_decrypt(const mdsr_ctx *ctx, const uint8_t *src, uint8_t *dst, size_t size)
{
    mdsr_obj o;
    uint8_t blk[24];
    setup(&o, ctx);
    while (size > 0) {
        size_t n = size >= 24 ? 24 : size, i;
        uint8_t acc = 0;
        obj_keystream(&o);
        if (n == 24) {
            for (i = 0; i < 24; i++) blk[i] = src[o.P[i]];
        } else {
            obj_partial_perm(&o, (int)n);
            for (i = 0; i < n; i++) blk[i] = src[o.Q[i]];
        }
        for (i = 0; i < n; i++) blk[i] ^= o.ks[i];
        for (i = 0; i + 1 < n; i++) acc += blk[i];
        for (i = n - 1; i >= 1; i--) { blk[i] ^= acc; acc -= blk[i - 1]; }
        memcpy(dst, blk, n);
        src += n; dst += n; size -= n;
    }
}
