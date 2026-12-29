// Meshes as glTF packs them (EXT_meshopt_compression): rows of numbers as steps from the row before, triangles as what they share with those told lately, and
// numbers put so that both come out small. probe/unpack.c reads all of it.
#include <float.h>
#include <math.h>
#include "small/in.h"

// ---- rows
enum { GROUP = 16, BLOCK = 256 };
/// How many bytes sixteen steps take with so many bits each, all ones standing for one that is told whole behind them.
static size_t group_long(const uint8_t v[GROUP], unsigned bits) {
    if (bits == 8) return GROUP;
    size_t n = bits * 2;
    const uint8_t all = (uint8_t)((1u << bits) - 1);
    for (int i = 0; i < GROUP; i++) if (bits ? v[i] >= all : v[i]) n += bits ? 1 : 100;
    return n;
}
static void group(Mem *m, Bytes *out, const uint8_t v[GROUP], unsigned bits) {
    if (!bits) return;
    if (bits == 8) { bytes_put(m, out, v, GROUP); return; }
    const unsigned all = (1u << bits) - 1;
    for (unsigned i = 0; i < GROUP; i += 8 / bits) {
        unsigned x = 0;
        for (unsigned k = 0; k < 8 / bits; k++) x = x << bits | (v[i + k] >= all ? all : v[i + k]);
        PUSH(m, *out, (uint8_t)x);
    }
    for (int i = 0; i < GROUP; i++) if (v[i] >= all) PUSH(m, *out, v[i]);
}
void slim_rows(Mem *m, const uint8_t *p, size_t count, size_t wide_, Bytes *out) {
    static const unsigned BITS[4] = {0, 2, 4, 8};
    if (!wide_ || wide_ > BLOCK || wide_ % 4) give_up("rows to be packed of a width there is not");
    size_t block = 8192 / wide_ & ~(size_t)(GROUP - 1);
    if (block > BLOCK) block = BLOCK;
    uint8_t first[BLOCK] = {0}, last[BLOCK];
    if (count) memcpy(first, p, wide_);
    memcpy(last, first, sizeof last);
    PUSH(m, *out, 0xa0);
    for (size_t at = 0; at < count; at += block) {
        const size_t many = count - at < block ? count - at : block, groups = (many + GROUP - 1) / GROUP;
        for (size_t k = 0; k < wide_; k++) {
            uint8_t v[BLOCK] = {0}, how[BLOCK / GROUP], was = last[k];
            for (size_t i = 0; i < many; i++) { const uint8_t x = p[(at + i) * wide_ + k], d = (uint8_t)(x - was); v[i] = (uint8_t)(d << 1 ^ (d & 128 ? 255 : 0)); was = x; }
            for (size_t g = 0; g < groups; g++) { size_t best = SIZE_MAX; for (int b = 0; b < 4; b++) { const size_t n = group_long(v + g * GROUP, BITS[b]); if (n < best) { best = n; how[g] = (uint8_t)b; } } }
            for (size_t g = 0; g < groups; g += 4) { unsigned x = 0; for (size_t q = 0; q < 4 && g + q < groups; q++) x |= (unsigned)how[g + q] << 2 * q; PUSH(m, *out, (uint8_t)x); }
            for (size_t g = 0; g < groups; g++) group(m, out, v + g * GROUP, BITS[how[g]]);
        }
        memcpy(last, p + (at + many - 1) * wide_, wide_);
    }
    for (size_t i = wide_; i < 32; i++) PUSH(m, *out, 0);
    bytes_put(m, out, first, wide_);
}

// ---- triangles
typedef struct { uint32_t edge[16][2], point[16]; unsigned e, v; } Lately;
static void point(Lately *l, uint32_t x, bool on) { l->point[l->v] = x; l->v = (l->v + on) & 15; }
static void edge(Lately *l, uint32_t a, uint32_t b) { l->edge[l->e][0] = a; l->edge[l->e][1] = b; l->e = (l->e + 1) & 15; }
/// How many points ago it was told, 0 the last; -1: too long ago.
static int ago(const Lately *l, uint32_t x) { for (unsigned i = 0; i < 16; i++) if (l->point[(l->v - 1u - i) & 15] == x) return (int)i; return -1; }
static void number(Mem *m, Bytes *to, uint32_t x, uint32_t *last) {
    const uint32_t d = x - *last;
    uint32_t z = d << 1 ^ (d >> 31 ? UINT32_MAX : 0);
    for (; z > 127; z >>= 7) PUSH(m, *to, (uint8_t)(z | 128));
    PUSH(m, *to, (uint8_t)z);
    *last = x;
}
void slim_corners(Mem *m, const uint32_t *p, size_t count, Bytes *out) {
    static const uint8_t TABLE[16] = {0x00, 0x76, 0x87, 0x56, 0x67, 0x78, 0xa9, 0x86, 0x65, 0x89, 0x68, 0x98, 0x01, 0x69, 0, 0};
    Lately l;
    memset(&l, 255, sizeof l);
    l.e = l.v = 0;
    uint32_t next = 0, last = 0;
    Mem own;
    mem_open(&own);
    Bytes said = {0};
    PUSH(m, *out, 0xe1);
    for (size_t t = 0; t + 2 < count; t += 3) {
        uint32_t a = p[t], b = p[t + 1], c = p[t + 2];
        int on = -1;
        // An edge told lately, but for the oldest: its number says something else.
        for (int i = 0; i < 15 && on < 0; i++) {
            const uint32_t *e = l.edge[(l.e - 1u - (unsigned)i) & 15];
            for (int r = 0; r < 3; r++) { if (e[0] == a && e[1] == b) { on = i; break; } const uint32_t x = a; a = b; b = c; c = x; }
        }
        if (on >= 0) {
            const int k = ago(&l, c);
            int what = c == next ? 0 : k >= 1 && k < 13 ? k : 15;
            if (what == 15 && last && c == last - 1) what = 13;
            else if (what == 15 && c == last + 1) what = 14;
            if (!what) next++;
            PUSH(m, *out, (uint8_t)(on << 4 | what));
            if (what == 15) number(&own, &said, c, &last);
            else if (what > 12) last = c;
            point(&l, c, !what || what > 12);
            edge(&l, c, b);
            edge(&l, a, c);
            continue;
        }
        // The new one first, where there is one.
        if (b == next) { const uint32_t x = a; a = b; b = c; c = x; } else if (c == next) { const uint32_t x = c; c = b; b = a; a = x; }
        const uint32_t v[3] = {a, b, c};
        unsigned k[3];
        for (int i = 0; i < 3; i++) { const int q = i ? ago(&l, v[i]) : -1; k[i] = v[i] == next ? 0 : q >= 0 && q < 14 ? (unsigned)q + 1 : 15; if (!k[i]) next++; }
        const uint8_t two = (uint8_t)(k[1] << 4 | k[2]);
        int known = -1;
        for (int i = 0; i < 14 && !k[0] && known < 0; i++) if (TABLE[i] == two) known = i;
        PUSH(m, *out, (uint8_t)(known >= 0 ? 0xf0 | known : k[0] ? 0xff : 0xfe));
        if (known < 0) {
            // Two that are new behind one that is not would begin the count anew.
            if (!two) give_up("two new points after an old one, which stands first where there are any");
            PUSH(&own, said, two);
            for (int i = 0; i < 3; i++) if (k[i] == 15) number(&own, &said, v[i], &last);
        }
        for (int i = 0; i < 3; i++) point(&l, v[i], !i || !k[i] || k[i] == 15);
        edge(&l, b, a); edge(&l, c, b); edge(&l, a, c);
    }
    bytes_put(m, out, said.p, said.n);
    bytes_put(m, out, TABLE, sizeof TABLE);
    mem_close(&own);
}

// ---- the order triangles come in: those whose points were just worked out first, so that a card works out few twice (Tom Forsyth's way)
enum { CACHE = 16 };
static float worth(int place_, uint32_t left) {
    if (!left) return -1.f;
    const float here = place_ < 0 ? 0.f : place_ < 3 ? .75f : powf(1.f - (float)(place_ - 3) / (float)(CACHE - 3), 1.5f);
    return here + 2.f / sqrtf((float)left);
}
void slim_order(Ids *corners, size_t points) {
    const size_t n = corners->n / 3;
    if (n < 2) return;
    Mem own;
    mem_open(&own);
    Ids first = {0}, of = {0}, left = {0}, out = {0};
    Floats is = {0};
    Flags done = {0};
    SIZED(&own, first, points + 1); FILL(first, 0);
    SIZED(&own, left, points); FILL(left, 0);
    for (size_t i = 0; i < n * 3; i++) AT(left, AT(*corners, i))++;
    for (size_t i = 0; i < points; i++) AT(first, i + 1) = AT(first, i) + left.p[i];
    SIZED(&own, of, n * 3);
    FILL(left, 0);
    for (size_t i = 0; i < n * 3; i++) { const uint32_t v = corners->p[i]; AT(of, first.p[v] + left.p[v]++) = (uint32_t)(i / 3); }
    SIZED(&own, is, points);
    for (size_t i = 0; i < points; i++) is.p[i] = worth(-1, left.p[i]);
    SIZED(&own, done, n); FILL(done, 0);
    SIZED(&own, out, n * 3);
    uint32_t cache[CACHE + 3];
    int had = 0;
    size_t from = 0;
    uint32_t best = 0;
    bool any = false;
    for (size_t t = 0; t < n; t++) {
        // With none near, the next that is left in the order they came in, which lies near too.
        if (!any) { while (AT(done, from)) from++; best = (uint32_t)from; }
        AT(done, best) = 1;
        uint32_t now[CACHE + 3];
        int many = 0;
        for (int k = 0; k < 3; k++) {
            const uint32_t v = AT(*corners, best * 3 + (size_t)k);
            out.p[t * 3 + (size_t)k] = v;
            uint32_t *l = SPAN(of, first.p[v], left.p[v]);
            for (uint32_t i = 0; i < left.p[v]; i++) if (l[i] == best) { l[i] = l[left.p[v] - 1]; break; }
            left.p[v]--;
            bool there = false;
            for (int i = 0; i < many; i++) there |= now[i] == v;
            if (!there) now[many++] = v;
        }
        const int new = many;
        for (int i = 0; i < had; i++) { bool there = false; for (int k = 0; k < new; k++) there |= now[k] == cache[i]; if (!there) SPOT(now, many++) = cache[i]; }
        for (int i = 0; i < many; i++) is.p[now[i]] = worth(i < CACHE ? i : -1, left.p[now[i]]);
        had = many < CACHE ? many : CACHE;
        memcpy(cache, now, (size_t)had * sizeof *cache);
        float most_ = -1.f;
        any = false;
        for (int i = 0; i < had; i++) {
            const uint32_t v = cache[i];
            const uint32_t *l = SPAN(of, first.p[v], left.p[v]);
            for (uint32_t q = 0; q < left.p[v]; q++) {
                const size_t f = (size_t)l[q] * 3;
                const float x = is.p[corners->p[f]] + is.p[corners->p[f + 1]] + is.p[corners->p[f + 2]];
                if (x > most_) { most_ = x; best = l[q]; any = true; }
            }
        }
    }
    copy(corners->p, out.p, n * 3 * sizeof *out.p);
    mem_close(&own);
}
/// How many points a card with room for sixteen works out for each triangle.
double slim_worked(const Ids *corners) {
    uint32_t cache[16];
    unsigned at = 0;
    size_t all = 0;
    memset(cache, 255, sizeof cache);
    for (size_t i = 0; i < corners->n; i++) {
        bool there = false;
        for (int k = 0; k < 16; k++) there |= cache[k] == corners->p[i];
        if (!there) { all++; cache[at++ & 15] = corners->p[i]; }
    }
    return corners->n ? (double)all * 3. / (double)corners->n : 0.;
}

// ---- numbers put another way before they are packed
static int8_t eighth(float x) { return (int8_t)lrintf(withinf(x, -1.f, 1.f) * 127.f); }
/// A direction on the eight faces of a die, folded flat; `w` goes along.
void slim_way(V3 n, float w, uint8_t out[4]) {
    const float all = fabsf(n.c[0]) + fabsf(n.c[1]) + fabsf(n.c[2]);
    float x = all > 0.f ? n.c[0] / all : 0.f, y = all > 0.f ? n.c[1] / all : 0.f;
    if (n.c[2] < 0.f) { const float u = (1.f - fabsf(y)) * (x >= 0.f ? 1.f : -1.f), v = (1.f - fabsf(x)) * (y >= 0.f ? 1.f : -1.f); x = u; y = v; }
    out[0] = (uint8_t)eighth(x); out[1] = (uint8_t)eighth(y); out[2] = 127; out[3] = (uint8_t)eighth(w);
}
/// A turn by its three smaller numbers, in `bits` each; which one is left out is told in the lowest two bits of the fourth.
void slim_turn(const float q[4], int bits, int16_t out[4]) {
    int which = 0;
    for (int k = 1; k < 4; k++) if (fabsf(q[k]) > fabsf(q[which])) which = k;
    const float all = (float)((1 << (bits - 1)) - 1), by = sqrtf(2.f) * all * (q[which] < 0.f ? -1.f : 1.f);
    for (int k = 0; k < 3; k++) out[k] = (int16_t)lrintf(withinf(q[(which + 1 + k) & 3] * by, -all, all));
    out[3] = (int16_t)((((1 << (bits - 1)) - 1) & ~3) | which);
}
/// Numbers as whole ones of one size, `bits` for the largest of them, each with that size told in its top byte.
void slim_even(const float *p, size_t n, int bits, uint32_t *out) {
    float most_ = 0.f;
    for (size_t i = 0; i < n; i++) most_ = mostf(most_, fabsf(p[i]));
    int by = most_ > 0.f ? 0 : -100;
    if (most_ > 0.f) { float x = most_; for (; x >= 1.f; x *= .5f) by++; for (; x < .5f; x *= 2.f) by--; by += 1 - bits; }
    if (by < -100) by = -100;
    for (size_t i = 0; i < n; i++) { const int32_t x = (int32_t)lrintf(ldexpf(p[i], -by)); out[i] = ((uint32_t)x & 0xffffff) | (uint32_t)by << 24; }
}
