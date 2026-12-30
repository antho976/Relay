// c/small by itself (check.sh): what others packed is read as they read it; pictures of every kind packed and read again, near enough to what they were, the
// same on one thread as on many; and files with bytes wrong.
//   test known          blocks of UASTC and ASTC and a Zstandard file that others made
//   test pictures <n>   n made up pictures in each of the three ways, with and without holes
//   test packed <n>     n runs of bytes of all kinds, packed and unpacked
//   test rows <n>       n meshes and tables of numbers packed, and unpacked by probe/unpack.c
//   test spoilt <n>     n pictures with bytes wrong: refused with a reason, or read
//   test models <n>     n made up models of all kinds as small files: within what they may have, drawn as often as they should be, and read again as they were
//   test cords          ropes become tubes, boards and rings do not
//   test faces          a head and its teeth, each with shapes and clips of its own, are one face
//   test dyed           of our own files a crowd's clothes keep the colour that is in their points, wear and dirt are no colour, and a coat's layers are left out; strips of hair are darker
//   test broken <n>     n models with bytes wrong: refused with a reason, or made small
//   test race <n>       pictures and models on n threads
// run: known
// run: pictures 3
// run: packed 60
// run: rows 60
// run: spoilt 400
// run: models 24
// run: cords
// run: faces
// run: dyed
// run: broken 200
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "small/in.h"
#include "small/known.h"
#include "file/png.h"
#include "probe/pack.h"
#include "small/model.h"
#include "small/small.h"
#include "probe/unpack.h"

static unsigned bad;
static void hold(bool is, const char *what) { if (!is) { bad++; printf("BAD  %s\n", what); } }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint32_t sum_on(uint32_t x, const void *p, size_t n) { for (size_t i = 0; i < n; i++) x = (x ^ ((const uint8_t *)p)[i]) * 0x01000193u; return x; }
static uint32_t sum(const void *p, size_t n) { return sum_on(0x811c9dc5u, p, n); }

static void known(void) {
    unsigned off = 0;
    for (int i = 0; i < 64; i++) {
        uint8_t px[16][4];
        // What is no block shows as purple.
        if (!slim_uastc_shown(KNOWN_UASTC[i], px)) for (int k = 0; k < 16; k++) memcpy(px[k], (const uint8_t[4]){255, 0, 255, 255}, 4);
        off += sum(px, sizeof px) != KNOWN_UASTC_SUM[i];
    }
    hold(!off, "blocks of UASTC are not what they should be");
    static const int SIDE[4] = {4, 5, 6, 8};
    size_t at = 0;
    for (int s = 0; s < 4; s++) {
        uint8_t all[24][24][4] = {0}, px[64][4];
        const int side = SIDE[s], many = (24 + side - 1) / side;
        for (int y = 0; y < many; y++) for (int x = 0; x < many; x++, at++) {
            hold(slim_astc_shown(KNOWN_ASTC[at], side, false, px), "a block of ASTC is refused");
            for (int i = 0; i < side * side; i++) { const int u = x * side + i % side, v = y * side + i / side; if (u < 24 && v < 24) memcpy(all[v][u], px[i], 4); }
        }
        hold(sum(all, sizeof all) == KNOWN_ASTC_SUM[s], "blocks of ASTC are not what they should be");
    }
    Mem m;
    mem_open(&m);
    Bytes out = {0};
    const char *why = slim_unsqueeze(&m, KNOWN_ZSTD, sizeof KNOWN_ZSTD, 1u << 20, &out);
    hold(!why && out.n == KNOWN_ZSTD_LONG && sum(out.p, out.n) == KNOWN_ZSTD_SUM, "a Zstandard file is not what it should be");
    mem_close(&m);
    printf("known: 64 blocks of UASTC, %zu of ASTC, one Zstandard file\n", at);
}

/// Something with slopes, edges, grain and a flat part: what a painted sheet has.
static SlimPic made(Mem *m, uint32_t wide_, uint32_t high, SlimIs is, bool clear, uint32_t seed) {
    SlimPic p = {.wide = wide_, .high = high};
    SIZED(m, p.px, (size_t)wide_ * high * 4);
    const float turn = (float)(next(&seed) % 100) * .01f + .3f, wide = 9.f + (float)(next(&seed) % 16);
    int tone[3];
    for (int k = 0; k < 3; k++) tone[k] = (int)(next(&seed) % 120) + 50;
    for (uint32_t y = 0; y < high; y++) for (uint32_t x = 0; x < wide_; x++) {
        uint8_t *to = SPAN(p.px, ((size_t)y * wide_ + x) * 4, 4);
        const float along = (float)x * cosf(turn) + (float)y * sinf(turn), wave = sinf(along / wide * 6.2831853f);
        const int grain = (int)(next(&seed) % 17) - 8;
        const bool flat = x < wide_ / 4 && y < high / 4;
        for (int k = 0; k < 3; k++) {
            float v = (float)tone[k] + (flat ? 0.f : wave * 30.f + (float)grain + (wave > .9f ? -40.f : 0.f));
            if (is == SLIM_NORMAL) v = k == 0 ? 128.f + (flat ? 0.f : 60.f * cosf(along / wide * 6.2831853f) * cosf(turn)) : k == 1 ? 128.f + (flat ? 0.f : 60.f * cosf(along / wide * 6.2831853f) * sinf(turn)) : 225.f;
            to[k] = (uint8_t)withinf(v, 0.f, 255.f);
        }
        to[3] = clear ? (uint8_t)withinf(128.f + wave * 300.f, 0.f, 255.f) : 255;
    }
    return p;
}
static double near_to(const SlimPic *a, const SlimPic *b, int from, int to) {
    double off = 0.;
    size_t n = 0;
    if (a->wide != b->wide || a->high != b->high || a->px.n != b->px.n) return 0.;
    for (size_t i = 0; i < a->px.n; i++) if ((int)(i % 4) >= from && (int)(i % 4) < to) { const double d = (double)a->px.p[i] - (double)b->px.p[i]; off += d * d; n++; }
    return off > 0. ? 10. * log10(65025. * (double)n / off) : 99.;
}
static void pictures(unsigned n) {
    static const char *const HOW[3] = {"ETC1S", "UASTC", "ASTC"};
    // The least each may come to, in dB, for the grain in them is the hardest there is.
    static const double LEAST[3] = {24., 34., 28.};
    static const int SIDES[4] = {4, 5, 6, 8};
    double worst[3] = {99., 99., 99.};
    size_t files = 0;
    for (unsigned i = 0; i < n; i++) for (int how = 0; how < 3; how++) for (int is = 0; is < 3; is++) for (int clear = 0; clear < (is ? 1 : 2); clear++) {
        Mem m;
        mem_open(&m);
        const SlimPic p = made(&m, 64u << i % 2, 32u << i % 3, (SlimIs)is, clear, i * 77 + 5);
        SlimPic back = {0}, low = {0};
        SlimTold told;
        Bytes one = {0}, many = {0};
        SlimAsk ask = {.how = (SlimHow)how, .is = (SlimIs)is, .fine = 60, .side = SIDES[i % 4], .clear = clear, .threads = 1};
        const char *why = slim_ktx(&m, &p, &ask, &one);
        ask.threads = 3;
        hold(!why && !slim_ktx(&m, &p, &ask, &many) && one.n == many.n && !memcmp(one.p, many.p, one.n), "a picture is another on more threads");
        why = slim_unktx(&m, one.p, one.n, 0, &back, &told);
        hold(!why, why ? why : "");
        const double db = near_to(&p, &back, 0, 3) , holes = near_to(&p, &back, 3, 4);
        worst[how] = least(worst[how], db);
        if (db < LEAST[how] || holes < 20.) { bad++; printf("BAD  %s of kind %d is %.1f dB from what it was, its holes %.1f\n", HOW[how], is, db, holes); }
        // An ASTC file does not say whether anything shows through it.
        hold(told.how == (SlimHow)how && (told.clear == (clear != 0) || how == SLIM_ASTC) && told.seen == (is == SLIM_COLOR) && told.levels == (uint32_t)(log2(mostf((float)p.wide, (float)p.high)) + 1.5), "what is told of a picture is not so");
        why = slim_unktx(&m, one.p, one.n, told.levels - 1, &low, NULL);
        hold(!why && low.wide == 1 && low.high == 1, "its smallest copy is not one pixel");
        hold(slim_unktx(&m, one.p, one.n, told.levels, &low, NULL) != NULL, "there is a copy after its smallest");
        files++;
        mem_close(&m);
    }
    Mem m;
    mem_open(&m);
    Bytes out = {0};
    SlimPic odd = made(&m, 30, 32, SLIM_COLOR, false, 1);
    hold(slim_ktx(&m, &odd, &(SlimAsk){.how = SLIM_ETC1S, .fine = 50, .threads = 1}, &out) != NULL, "a picture 30 wide is taken");
    mem_close(&m);
    printf("pictures: %zu; the worst %.0f, %.0f and %.0f dB or better: %s\n", files, LEAST[0], LEAST[1], LEAST[2], worst[0] >= LEAST[0] && worst[1] >= LEAST[1] && worst[2] >= LEAST[2] ? "yes" : "no");
}

static void packed(unsigned n) {
    uint32_t s = 9;
    size_t all = 0, less = 0;
    for (unsigned i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Bytes b = {0}, z = {0}, back = {0};
        const size_t long_ = i < 4 ? i : next(&s) % (i % 7 == 0 ? 300000 : 5000);
        const unsigned kind = i % 5;
        while (b.n < long_) {
            if (kind == 0) PUSH(&m, b, (uint8_t)next(&s));
            else if (kind == 1) PUSH(&m, b, 7);
            else if (kind == 2) PUSH(&m, b, (uint8_t)("abcab"[next(&s) % 5]));
            else {
                // Now and then what was there already.
                if (b.n > 40 && next(&s) % 3 == 0) { const size_t from = next(&s) % (b.n - 20), run = 3 + next(&s) % (kind == 3 ? 17 : 4000); for (size_t k = 0; k < run && b.n < long_; k++) { const uint8_t x = AT(b, from + k); PUSH(&m, b, x); } }
                else PUSH(&m, b, (uint8_t)(next(&s) % 40 + 60));
            }
        }
        slim_squeeze(&m, b.p, b.n, &z);
        const char *why = slim_unsqueeze(&m, z.p, z.n, b.n, &back);
        hold(!why && back.n == b.n && (!b.n || !memcmp(back.p, b.p, b.n)), why ? why : "what was packed is not what comes of it");
        if (b.n) { Bytes no = {0}; hold(slim_unsqueeze(&m, z.p, z.n, b.n - 1, &no) != NULL, "more comes of it than was allowed"); }
        all += b.n; less += z.n;
        mem_close(&m);
    }
    printf("packed: %u, %zu bytes in %zu\n", n, all, less);
}

static bool same_ring(const uint32_t *a, const uint32_t *b) { for (int r = 0; r < 3; r++) if (a[0] == b[r] && a[1] == b[(r + 1) % 3] && a[2] == b[(r + 2) % 3]) return true; return false; }
static void rows(unsigned n) {
    uint32_t s = 21;
    size_t corners = 0, in_ = 0;
    double worked = 0.;
    for (unsigned i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const char *why;
        Bytes table = {0}, z = {0}, back = {0};
        const size_t wide_ = 4 * (1 + next(&s) % (i % 9 ? 6 : 64)), many = i < 3 ? i : next(&s) % 900;
        for (size_t k = 0; k < many * wide_; k++) PUSH(&m, table, (uint8_t)(k < wide_ || next(&s) % 4 == 0 ? next(&s) : table.p[k - wide_] + (k % 3 ? next(&s) % 5 : 0)));
        slim_rows(&m, table.p, many, wide_, &z);
        why = probe_unpack(&m, z.p, z.n, "ATTRIBUTES", "NONE", many, wide_, &back);
        hold(!why && back.n == table.n && (!table.n || !memcmp(back.p, table.p, table.n)), why ? why : "packed rows are not what they were");
        // A sheet with holes, its triangles in some order, and a few of no sense at all.
        Ids mesh = {0}, was = {0};
        const uint32_t side = 2 + next(&s) % 40;
        for (uint32_t y = 0; y + 1 < side; y++) for (uint32_t x = 0; x + 1 < side; x++) {
            const uint32_t a = y * side + x;
            if (next(&s) % 11) { PUSH(&m, mesh, a); PUSH(&m, mesh, a + 1); PUSH(&m, mesh, a + side); }
            if (next(&s) % 11) { PUSH(&m, mesh, a + side); PUSH(&m, mesh, a + 1); PUSH(&m, mesh, a + side + 1); }
            if (i % 4 == 0 && next(&s) % 9 == 0) for (int k = 0; k < 3; k++) PUSH(&m, mesh, next(&s) % (i % 8 ? side * side : 3000000));
        }
        const uint32_t points = i % 8 ? side * side : 3000000;
        for (size_t f = mesh.n / 3; f-- > 1;) { const size_t g = next(&s) % (f + 1); for (size_t k = 0; k < 3; k++) { const uint32_t x = mesh.p[f * 3 + k]; mesh.p[f * 3 + k] = mesh.p[g * 3 + k]; mesh.p[g * 3 + k] = x; } }
        SIZED(&m, was, mesh.n);
        copy(was.p, mesh.p, mesh.n * sizeof *mesh.p);
        if (i % 3) {
            uint64_t before = 0, after = 0;
            slim_order(&mesh, points);
            for (size_t f = 0; f < mesh.n; f += 3) { uint64_t a = 1, b = 1; for (size_t k = 0; k < 3; k++) { a *= mesh.p[f + k] + 7u; b *= was.p[f + k] + 7u; } before += b; after += a; }
            hold(before == after, "other triangles than before they were put in order");
            if (i % 8 && side > 12) worked = most(worked, slim_worked(&mesh));
            // As they are met.
            Ids to = {0};
            uint32_t count = 0;
            SIZED(&m, to, points);
            FILL(to, UINT32_MAX);
            for (size_t k = 0; k < mesh.n; k++) { uint32_t *t = &AT(to, mesh.p[k]); if (*t == UINT32_MAX) *t = count++; mesh.p[k] = *t; }
        }
        z.n = back.n = 0;
        slim_corners(&m, mesh.p, mesh.n, &z);
        why = probe_unpack(&m, z.p, z.n, "TRIANGLES", "NONE", mesh.n, 4, &back);
        bool same = !why && back.n == mesh.n * 4;
        for (size_t f = 0; same && f < mesh.n; f += 3) { uint32_t t[3]; memcpy(t, back.p + f * 4, sizeof t); same = same_ring(t, mesh.p + f); }
        hold(same, why ? why : "packed triangles are not what they were");
        if (i % 3 && i % 4) { corners += mesh.n; in_ += z.n; }
        mem_close(&m);
    }
    hold((double)in_ * 24. / (double)corners < 12., "a triangle takes more than 12 bits");
    hold(worked < 1.2, "a card works out more than 1.2 points for each triangle");
    // Directions and turns come back as they were.
    float off = 0.f, turned = 0.f;
    for (int i = 0; i < 2000; i++) {
        Mem m;
        mem_open(&m);
        V3 v = unit(v3((float)(next(&s) % 2001) - 1000.f, (float)(next(&s) % 2001) - 1000.f, i % 5 ? (float)(next(&s) % 2001) - 1000.5f : .01f));
        uint8_t way[4];
        int8_t w[4];
        int16_t t[4];
        float q[4] = {v.c[0] * .8f, v.c[1] * .8f, v.c[2] * .8f, i % 2 ? .6f : -.6f};
        Bytes z = {0}, back = {0};
        slim_way(v, i % 2 ? 1.f : -1.f, way);
        slim_rows(&m, way, 1, 4, &z);
        hold(!probe_unpack(&m, z.p, z.n, "ATTRIBUTES", "OCTAHEDRAL", 1, 4, &back), "a direction is refused");
        memcpy(w, back.p, 4);
        off = mostf(off, len(sub(v3((float)w[0] / 127.f, (float)w[1] / 127.f, (float)w[2] / 127.f), v)));
        hold(w[3] == (i % 2 ? 127 : -127), "a tangent's hand is lost");
        z.n = back.n = 0;
        slim_turn(q, 12, t);
        slim_rows(&m, (const uint8_t *)memcpy((uint8_t[8]){0}, t, 8), 1, 8, &z);
        hold(!probe_unpack(&m, z.p, z.n, "ATTRIBUTES", "QUATERNION", 1, 8, &back), "a turn is refused");
        memcpy(t, back.p, 8);
        double d = 0., long_ = 0., was = 0.;
        for (int k = 0; k < 4; k++) { d += (double)t[k] * (double)q[k]; long_ += (double)t[k] * t[k]; was += (double)q[k] * (double)q[k]; }
        turned = mostf(turned, (float)(1. - fabs(d) / sqrt(long_ * was)));
        mem_close(&m);
    }
    hold(off < .02f && turned < 3e-7f, "directions or turns come back as others");
    printf("rows: %u, a triangle in less than 12 bits\n", n);
}

static void spoilt(unsigned n) {
    uint32_t s = 3;
    unsigned read_ = 0;
    Mem m;
    mem_open(&m);
    Bytes file[4] = {0};
    for (int how = 0; how < 4; how++) {
        const SlimPic p = made(&m, 32, 32, SLIM_COLOR, how == 3, 40);
        const char *why = slim_ktx(&m, &p, &(SlimAsk){.how = how == 3 ? SLIM_ETC1S : (SlimHow)how, .fine = 40, .side = 6, .clear = how == 3, .threads = 1}, &file[how]);
        hold(!why, "a picture to be spoilt is refused");
    }
    for (unsigned i = 0; i < n; i++) {
        Mem own;
        mem_open(&own);
        const Bytes *of = &file[i % 4];
        Bytes b = {0};
        bytes_put(&own, &b, of->p, i % 5 == 4 ? next(&s) % of->n : of->n);
        for (unsigned k = next(&s) % 4 + (i % 5 != 4); k-- && b.n;) { const size_t at = next(&s) % (i % 3 ? b.n : b.n < 300 ? b.n : 300); AT(b, at) = (uint8_t)next(&s); }
        SlimPic out = {0};
        SlimTold told;
        read_ += !slim_unktx(&own, b.p, b.n, next(&s) % 3, &out, &told);
        mem_close(&own);
    }
    mem_close(&m);
    printf("spoilt: %u, %s read all the same\n", n, read_ ? "some" : "none");
}

// ---- whole models: one written here by hand, as another tool would
enum { PAINTED = 1, SECOND = 2, GLASS = 4, TILED = 8, BONED = 16, SHAPED = 32, HULL = 64, ROPED = 128, KINDS = 256 };
typedef struct { Mem *m; Bytes bin; const char *views, *says; int many; } Writing;
static int put(Writing *w, const void *p, size_t bytes, unsigned type, size_t count, const char *kind, const char *more) {
    while (w->bin.n % 4) PUSH(w->m, w->bin, 0);
    w->views = jot_fmt(w->m, "%s%s{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", w->views, w->many ? "," : "", w->bin.n, bytes);
    w->says = jot_fmt(w->m, "%s%s{\"bufferView\":%d,\"componentType\":%u,\"count\":%zu,\"type\":\"%s\"%s}", w->says, w->many ? "," : "", w->many, type, count, kind, more);
    bytes_put(w->m, &w->bin, p, bytes);
    return w->many++;
}
typedef struct { V3s at, way; Floats uv; Ids corners; } Net;
/// A tube along x, bent, `wide` thick, that turns about its middle at `off`.
static void tube(Mem *m, Net *o, int along, int round_, float length, float wide, float off, float turns, float phase, V3 from) {
    const uint32_t base = (uint32_t)o->at.n;
    for (int i = 0; i <= along; i++) for (int k = 0; k <= round_; k++) {
        const float x = (float)i / (float)along, a = 6.2831853f * (float)k / (float)round_, t = 6.2831853f * turns * x + phase;
        const float thin = off > 0.f ? 1.f : .6f + .4f * sinf(3.1416f * x) + .05f * sinf(40.f * x);
        const V3 n = v3(0.f, k == round_ ? 1.f : cosf(a), k == round_ ? 0.f : sinf(a));
        PUSH(m, o->at, add(from, v3((x - .5f) * length, off * cosf(t) + n.c[1] * wide * thin + .1f * length * x * x, off * sinf(t) + n.c[2] * wide * thin)));
        PUSH(m, o->way, n);
        PUSH(m, o->uv, x); PUSH(m, o->uv, (float)k / (float)round_);
    }
    for (int i = 0; i < along; i++) for (int k = 0; k < round_; k++) {
        const uint32_t p = base + (uint32_t)(i * (round_ + 1) + k), q = p + (uint32_t)round_ + 1, c[6] = {p, p + 1, q, p + 1, q + 1, q};
        for (int j = 0; j < 6; j++) PUSH(m, o->corners, c[j]);
    }
    for (int e = 0; e < 2; e++) for (int k = 1; k + 1 < round_; k++) {
        const uint32_t p = base + (uint32_t)(e ? along * (round_ + 1) : 0), c[3] = {p, p + (uint32_t)(e ? k : k + 1), p + (uint32_t)(e ? k + 1 : k)};
        for (int j = 0; j < 3; j++) PUSH(m, o->corners, c[j]);
    }
}
static const char *part(Writing *w, const Net *n, int mat, bool boned, const char *targets) {
    Mem *m = w->m;
    V3 lo = n->at.p[0], hi = lo;
    for (size_t i = 0; i < n->at.n; i++) { lo = lower(lo, n->at.p[i]); hi = upper(hi, n->at.p[i]); }
    const int at = put(w, n->at.p, n->at.n * 12, 5126, n->at.n, "VEC3", jot_fmt(m, ",\"min\":[%.9g,%.9g,%.9g],\"max\":[%.9g,%.9g,%.9g]", (double)lo.c[0], (double)lo.c[1], (double)lo.c[2], (double)hi.c[0], (double)hi.c[1], (double)hi.c[2]));
    const int way = put(w, n->way.p, n->way.n * 12, 5126, n->way.n, "VEC3", ""), uv = put(w, n->uv.p, n->uv.n * 4, 5126, n->uv.n / 2, "VEC2", ""), corners = put(w, n->corners.p, n->corners.n * 4, 5125, n->corners.n, "SCALAR", "");
    const char *bones = "";
    if (boned) {
        Bytes j = {0};
        Floats x = {0};
        for (size_t i = 0; i < n->at.n; i++) {
            const float b = withinf(n->at.p[i].c[0] + .5f, 0.f, 1.f);
            for (int k = 0; k < 4; k++) PUSH(m, j, (uint8_t)(k == 1));
            PUSH(m, x, 1.f - b); PUSH(m, x, b); PUSH(m, x, 0.f); PUSH(m, x, 0.f);
        }
        const int a = put(w, j.p, j.n, 5121, j.n / 4, "VEC4", ""), b = put(w, x.p, x.n * 4, 5126, x.n / 4, "VEC4", "");
        bones = jot_fmt(m, ",\"JOINTS_0\":%d,\"WEIGHTS_0\":%d", a, b);
    }
    return jot_fmt(m, "{\"attributes\":{\"POSITION\":%d,\"NORMAL\":%d,\"TEXCOORD_0\":%d%s},\"indices\":%d,\"material\":%d%s}", at, way, uv, bones, corners, mat, targets);
}
static Bytes model_made(Mem *m, int kinds, uint32_t seed) {
    Writing w = {.m = m, .views = "", .says = ""};
    const bool boned = kinds & BONED;
    Net body = {0};
    tube(m, &body, 90, 24, 1.f, .16f, 0.f, 0.f, 0.f, v3(0.f, 0.f, 0.f));
    const char *targets = "", *prims, *images = "", *weights = "", *nodes, *more = "", *meshes;
    if (kinds & SHAPED) {
        V3s by = {0};
        for (size_t i = 0; i < body.at.n; i++) PUSH(m, by, v3(0.f, body.at.p[i].c[0] > .3f ? .05f : 0.f, 0.f));
        targets = jot_fmt(m, ",\"targets\":[{\"POSITION\":%d}]", put(&w, by.p, by.n * 12, 5126, by.n, "VEC3", ",\"min\":[0,0,0],\"max\":[0,0.05,0]"));
        weights = ",\"weights\":[0],\"extras\":{\"targetNames\":[\"smile\"]}";
    }
    prims = part(&w, &body, 0, boned, targets);
    const char *mats = kinds & PAINTED ? "{\"name\":\"Skin\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"roughnessFactor\":0.7,\"metallicFactor\":0},\"normalTexture\":{\"index\":1}}"
        : "{\"name\":\"Skin\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.8,0.2,0.1,1],\"metallicFactor\":0}}";
    int mat = 1;
    for (int k = 0; k < 3; k++) if (kinds & (SECOND << k)) {
        Net n = {0};
        tube(m, &n, 20, 16, .5f, .05f, 0.f, 0.f, 0.f, v3(0.f, .4f + .2f * (float)k, 0.f));
        if (k == 2) for (size_t i = 0; i < n.uv.n; i++) n.uv.p[i] *= 5.f;
        prims = jot_fmt(m, "%s,%s", prims, part(&w, &n, mat, boned, kinds & SHAPED ? jot_fmt(m, ",\"targets\":[{\"POSITION\":%d}]", put(&w, n.at.p, n.at.n * 12, 5126, n.at.n, "VEC3", ",\"min\":[-9,-9,-9],\"max\":[9,9,9]")) : ""));
        mats = jot_fmt(m, "%s,%s", mats, k == 0 ? "{\"name\":\"Iron\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.1,0.1,0.12,1],\"metallicFactor\":1,\"roughnessFactor\":0.4}}"
            : k == 1 ? "{\"name\":\"Pane\",\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.7,0.9,1,0.3],\"metallicFactor\":0,\"roughnessFactor\":0.1}}"
            : kinds & PAINTED ? "{\"name\":\"Bricks\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0}}" : "{\"name\":\"Bricks\",\"pbrMetallicRoughness\":{\"metallicFactor\":0}}");
        mat++;
    }
    if (kinds & ROPED) {
        Net n = {0};
        for (int k = 0; k < 3; k++) tube(m, &n, 400, 6, 2.f, .006f, .007f, 30.f, 2.0944f * (float)k, v3(0.f, -.3f, 0.f));
        prims = jot_fmt(m, "%s,%s", prims, part(&w, &n, 0, boned, kinds & SHAPED ? jot_fmt(m, ",\"targets\":[{\"POSITION\":%d}]", put(&w, n.at.p, n.at.n * 12, 5126, n.at.n, "VEC3", ",\"min\":[-9,-9,-9],\"max\":[9,9,9]")) : ""));
    }
    meshes = jot_fmt(m, "{\"name\":\"Body\",\"primitives\":[%s]%s}", prims, weights);
    if (kinds & PAINTED) for (int k = 0; k < 2; k++) {
        const SlimPic p = made(m, 256, 256, k ? SLIM_NORMAL : SLIM_COLOR, false, seed + 7);
        Bytes png = {0};
        Wrong wrong = {0};
        if (!png_write(m, &(PngAsk){.wide = p.wide, .high = p.high, .kind = PNG_RGBA, .bits = 8}, p.px.p, p.px.n, &png, &wrong)) hold(false, "a picture for a model");
        while (w.bin.n % 4) PUSH(m, w.bin, 0);
        // Its view has no number of its own, so one is told that nobody asks for.
        const int at = put(&w, png.p, png.n, 5121, png.n, "SCALAR", "");
        images = jot_fmt(m, "%s%s{\"bufferView\":%d,\"mimeType\":\"image/png\"}", images, k ? "," : "", at);
    }
    nodes = jot_fmt(m, "{\"name\":\"SM_Made\",\"mesh\":0%s}", boned ? ",\"skin\":0" : "");
    const char *scene = "0";
    int node = 1;
    if (kinds & HULL) {
        static const V3 AT[4] = {{{-.5f, -.2f, -.2f}}, {{.5f, -.2f, -.2f}}, {{0.f, .3f, 0.f}}, {{0.f, -.2f, .3f}}};
        static const uint32_t C[12] = {0, 2, 1, 0, 1, 3, 1, 2, 3, 2, 0, 3};
        const int at = put(&w, AT, sizeof AT, 5126, 4, "VEC3", ",\"min\":[-0.5,-0.2,-0.2],\"max\":[0.5,0.3,0.3]"), c = put(&w, C, sizeof C, 5125, 12, "SCALAR", "");
        meshes = jot_fmt(m, "%s,{\"name\":\"UCX_SM_Made_00\",\"primitives\":[{\"attributes\":{\"POSITION\":%d},\"indices\":%d}]}", meshes, at, c);
        nodes = jot_fmt(m, "%s,{\"name\":\"UCX_SM_Made_00\",\"mesh\":1}", nodes);
        scene = "0,1";
        node = 2;
    }
    if (boned) {
        nodes = jot_fmt(m, "%s,{\"name\":\"root\",\"translation\":[-0.5,0,0],\"children\":[%d]},{\"name\":\"tip\",\"translation\":[0.5,0,0]}", nodes, node + 1);
        scene = jot_fmt(m, "%s,%d", scene, node);
        static const float BACK[32] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, .5f, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        Floats when = {0}, turns = {0};
        for (int i = 0; i <= 30; i++) { const float a = .4f * sinf((float)i / 30.f * 3.1416f); PUSH(m, when, (float)i / 30.f); PUSH(m, turns, 0.f); PUSH(m, turns, 0.f); PUSH(m, turns, sinf(a)); PUSH(m, turns, cosf(a)); }
        const int back = put(&w, BACK, sizeof BACK, 5126, 2, "MAT4", ""), t = put(&w, when.p, when.n * 4, 5126, when.n, "SCALAR", ",\"min\":[0],\"max\":[1]"), q = put(&w, turns.p, turns.n * 4, 5126, turns.n / 4, "VEC4", "");
        more = jot_fmt(m, ",\"skins\":[{\"joints\":[%d,%d],\"inverseBindMatrices\":%d}],\"animations\":[{\"name\":\"bend\",\"channels\":[{\"sampler\":0,\"target\":{\"node\":%d,\"path\":\"rotation\"}}],\"samplers\":[{\"input\":%d,\"output\":%d}]}]", node, node + 1, back, node + 1, t, q);
    }
    const char *doc = jot_fmt(m, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[%s]}],\"nodes\":[%s],\"meshes\":[%s],\"materials\":[%s]%s%s,\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}",
        scene, nodes, meshes, mats, *images ? jot_fmt(m, ",\"textures\":[{\"source\":0},{\"source\":1}],\"images\":[%s]", images) : "", more, w.says, w.views, w.bin.n);
    JsonWrong wrong = {0};
    const Tree *t = jot_read(m, jot_t(doc), &wrong);
    Bytes out = {0};
    hold(t && !probe_bound(m, t, &w.bin, &out), "a model for a test is none");
    return out;
}
static double skin_of(const V3s *at, const Ids *corners) { double s = 0.; for (size_t c = 0; c + 2 < corners->n; c += 3) { const V3 a = AT(*at, corners->p[c]), n = cross(sub(AT(*at, corners->p[c + 1]), a), sub(AT(*at, corners->p[c + 2]), a)); s += (double)sqrtf(dot(n, n)) * .5; } return s; }
static V3s places_in(Mem *m, const SlimModel *t) { V3s o = {0}; if (t->joints.n && t->clips.n) return slim_posed(m, t, &t->clips.p[0], .5f * (t->clips.p[0].from + t->clips.p[0].to)); for (size_t i = 0; i < t->points.n; i++) PUSH(m, o, t->points.p[i].at); return o; }
static bool says(const Bytes *b, const char *word) { const size_t n = strlen(word); for (size_t i = 0; i + n <= b->n; i++) if (!memcmp(b->p + i, word, n)) return true; return false; }
static void models(unsigned n) {
    size_t before = 0, after = 0;
    for (unsigned i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        // Each kind alone, then together as it comes.
        const int kinds = i == 0 ? 0 : i <= 8 ? 1 << (i - 1) : (int)((i * 73u + 41u) % KINDS);
        const bool plain = i % 3 == 2, two = i % 4 == 3 && !plain;
        const Bytes file = model_made(&m, kinds, i);
        const SlimFile of[2] = {{"SM_Made", file.p, file.n}, {"SM_Twin", file.p, file.n}};
        SlimModel was = {0}, is = {0};
        const char *why = slim_model(&m, "SM_Made", file.p, file.n, &was);
        if (why) { printf("BAD  %s (kinds %d)\n", why, kinds); bad++; mem_close(&m); continue; }
        const SlimWant want = {.class = i % 5 == 4 ? SLIM_FAR : SLIM_AUTO, .plain = plain, .threads = 1, .side = kinds & PAINTED ? 256 : 0, .kb = kinds & PAINTED && !plain ? 90 : 0};
        SlimWant many = want;
        many.threads = 3;
        Bytes out = {0}, again = {0}, far[2] = {0}, far2[2] = {0};
        SlimReport told, told2;
        why = slim_glb(&m, of, two ? 2 : 1, &want, &out, far, &told);
        if (why) { printf("BAD  %s (kinds %d)\n", why, kinds); bad++; mem_close(&m); continue; }
        hold(!slim_glb(&m, of, two ? 2 : 1, &many, &again, far2, &told2) && again.n == out.n && !memcmp(again.p, out.p, out.n), "a model is another one on more threads");
        const bool alone = told.class == SLIM_FAR;                         // nothing is seen through far away
        const size_t draws = (two ? 2 : 1) * (size_t)(1 + (!alone && kinds & GLASS) + (kinds & TILED && kinds & PAINTED));
        if (told.draws != draws) { printf("BAD  kinds %d are %zu draws, not %zu\n", kinds, told.draws, draws); bad++; }
        hold(told.bytes == out.n && told.things.n == (two ? 2u : 1u) && told.before == file.n * (two ? 2u : 1u), "what is told of a model is not so");
        if (!plain && out.n > told.kb * 1024) { printf("BAD  kinds %d take %zu bytes of %zu KB\n", kinds, out.n, told.kb); bad++; }
        for (size_t k = 0; k < told.things.n; k++) if (told.things.p[k].tris > slim_BUDGETS[told.class].tris * 17 / 10) { printf("BAD  kinds %d keep %zu triangles\n", kinds, told.things.p[k].tris); bad++; }
        hold(says(&out, "UCX_") == !!(kinds & HULL), "a hull is lost");
        hold(plain ? !says(&out, "EXT_") && !says(&out, "KHR_") && !says(&out, "ktx2") : says(&out, "EXT_meshopt_compression"), "a file is not packed as it was asked");
        hold(says(&out, "smile") == !!(kinds & SHAPED), "a shape of a face is lost");
        // Read again it is what it was, but for how fine it is.
        Bytes back = {0};
        bytes_put(&m, &back, out.p, out.n);
        why = probe_plain(&m, &back, false);
        if (!why) why = slim_model(&m, "SM_Made", back.p, back.n, &is);
        if (why) { printf("BAD  it cannot be read again: %s (kinds %d)\n", why, kinds); bad++; mem_close(&m); continue; }
        hold(is.joints.n == was.joints.n * (two ? 2u : 1u) || (two && is.joints.n == was.joints.n), "bones are lost");
        hold(two || is.clips.n == was.clips.n, "clips are lost");
        if (!two) {
            const V3s a = places_in(&m, &was), b = places_in(&m, &is);
            V3 lo[2], hi[2];
            for (int s = 0; s < 2; s++) { const V3s *x = s ? &b : &a; const Ids *c = s ? &is.corners : &was.corners; lo[s] = hi[s] = AT(*x, c->p[0]); for (size_t k = 0; k < c->n; k++) { lo[s] = lower(lo[s], AT(*x, c->p[k])); hi[s] = upper(hi[s], AT(*x, c->p[k])); } }
            float off = 0.f;
            for (int k = 0; k < 3; k++) off = mostf(off, mostf(fabsf(lo[0].c[k] - lo[1].c[k]), fabsf(hi[0].c[k] - hi[1].c[k])));
            const double skin = skin_of(&b, &is.corners) / skin_of(&a, &was.corners);
            if (off > (alone ? .03f : .012f)) { printf("BAD  kinds %d are off by %g\n", kinds, (double)off); bad++; }
            // A rope has more skin than the tube it becomes.
            if (!(kinds & ROPED) && (skin < (alone ? .8 : .93) || skin > 1.04)) { printf("BAD  kinds %d have %g of their skin\n", kinds, skin); bad++; }
        }
        for (int l = 0; plain && l < 2; l++) if (far[l].n) {
            SlimModel x = {0};
            hold(!slim_model(&m, "SM_Made", far[l].p, far[l].n, &x) && x.corners.n / 3 == told.things.p[0].far[l], "a sparser version is not what is told");
        }
        before += file.n; after += out.n;
        mem_close(&m);
    }
    printf("models: %u, %zu KB are %zu KB\n", n, before / 1024, after / 1024);
}
static void net_points(Mem *m, const Net *n, SlimPoints *points, Ids *corners) {
    SlimMorphs none = {0};
    for (size_t i = 0; i < n->at.n; i++) PUSH(m, *points, ((SlimPoint){.at = n->at.p[i], .way = n->way.p[i], .weight = {1.f, 0.f, 0.f, 0.f}}));
    for (size_t i = 0; i < n->corners.n; i++) PUSH(m, *corners, n->corners.p[i]);
    slim_met(m, points, corners, &none);
}
static void cords(void) {
    Mem m;
    mem_open(&m);
    Net big = {0}, rope = {0}, board = {0}, ring = {0};
    tube(&m, &big, 40, 20, 2.f, .2f, 0.f, 0.f, 0.f, v3(0.f, 1.f, 0.f));
    rope = board = ring = (Net){0};
    for (int k = 0; k < 3; k++) tube(&m, &rope, 500, 6, 2.f, .005f, .006f, 40.f, 2.0944f * (float)k, v3(0.f, 0.f, 0.f));
    tube(&m, &board, 200, 12, 2.f, .012f, 0.f, 0.f, 0.f, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < board.at.n; i++) board.at.p[i].c[2] *= .15f;
    tube(&m, &ring, 200, 8, 1.f, .006f, 0.f, 0.f, 0.f, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < ring.at.n; i++) {
        const float a = (ring.at.p[i].c[0] + .5f) * 6.2831853f, r = .16f + ring.way.p[i].c[1] * .006f;
        ring.at.p[i] = v3(r * cosf(a), r * sinf(a), ring.way.p[i].c[2] * .006f);
    }
    const Net *const each[3] = {&rope, &board, &ring};
    for (int k = 0; k < 3; k++) {
        SlimPoints points = {0};
        Ids corners = {0};
        Net both = {0};
        for (int s = 0; s < 2; s++) {
            const Net *x = s ? each[k] : &big;
            const uint32_t base = (uint32_t)both.at.n;
            for (size_t i = 0; i < x->at.n; i++) { PUSH(&m, both.at, x->at.p[i]); PUSH(&m, both.way, x->way.p[i]); }
            for (size_t i = 0; i < x->corners.n; i++) PUSH(&m, both.corners, x->corners.p[i] + base);
        }
        net_points(&m, &both, &points, &corners);
        const size_t before = corners.n / 3, others = big.corners.n / 3;
        const bool is = slim_corded(&m, &points, &corners);
        const size_t after = corners.n / 3;
        if (k == 0) hold(is && after > others && (after - others) * 4 < before - others, "a rope is no tube");
        else hold(!is && after == before, k == 1 ? "a board is a rope" : "a ring is a rope");
        if (!is) continue;
        // All of the tube is about where the rope was: its middle is y = .2 at the far end, as tube() bends it.
        float off = 0.f, wide = 0.f;
        for (size_t c = others * 3; c < corners.n; c++) {
            const V3 p = AT(points, corners.p[c]).at;
            const float x = p.c[0] / 2.f + .5f, r = sqrtf((p.c[1] - .2f * x * x) * (p.c[1] - .2f * x * x) + p.c[2] * p.c[2]);
            off = mostf(off, r); wide += r;
        }
        wide /= (float)(corners.n - others * 3);
        if (off > .016f || wide < .008f) { printf("BAD  the tube of a rope .011 thick is %g thick and %g at most\n", (double)wide, (double)off); bad++; }
    }
    mem_close(&m);
    puts("cords: a rope, a board, a ring");
}
static void faces(void) {
    Mem m;
    mem_open(&m);
    Writing w = {.m = &m, .views = "", .says = ""};
    static const float WHEN[2][3] = {{0.f, .5f, 1.f}, {0.f, .25f, 1.f}}, HOW[2][6] = {{0.f, 0.f, 1.f, .5f, 0.f, 0.f}, {0.f, 0.f, .8f, .4f, 0.f, 0.f}};
    const char *meshes = "", *channels = "", *samplers = "";
    for (int k = 0; k < 2; k++) {
        Net n = {0};
        V3s by[2] = {0};
        tube(&m, &n, 24, 16, k ? .3f : 1.f, k ? .05f : .2f, 0.f, 0.f, 0.f, v3(0.f, k ? .5f : 0.f, 0.f));
        for (size_t i = 0; i < n.at.n; i++) { PUSH(&m, by[0], v3(0.f, .1f * n.at.p[i].c[0], 0.f)); PUSH(&m, by[1], v3(0.f, 0.f, .05f * n.at.p[i].c[0])); }
        const char *more = ",\"min\":[-9,-9,-9],\"max\":[9,9,9]";
        const int a = put(&w, by[0].p, by[0].n * 12, 5126, by[0].n, "VEC3", more), b = put(&w, by[1].p, by[1].n * 12, 5126, by[1].n, "VEC3", more);
        meshes = jot_fmt(&m, "%s%s{\"primitives\":[%s],\"extras\":{\"targetNames\":[%s]}}", meshes, k ? "," : "", part(&w, &n, 0, false, jot_fmt(&m, ",\"targets\":[{\"POSITION\":%d},{\"POSITION\":%d}]", a, b)), k ? "\"open\",\"smile\"" : "\"smile\",\"blink\"");
        const int t = put(&w, WHEN[k], 12, 5126, 3, "SCALAR", ",\"min\":[0],\"max\":[1]"), v = put(&w, HOW[k], 24, 5126, 6, "SCALAR", "");
        channels = jot_fmt(&m, "%s%s{\"sampler\":%d,\"target\":{\"node\":%d,\"path\":\"weights\"}}", channels, k ? "," : "", k, k);
        samplers = jot_fmt(&m, "%s%s{\"input\":%d,\"output\":%d}", samplers, k ? "," : "", t, v);
    }
    const char *doc = jot_fmt(&m, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],\"nodes\":[{\"mesh\":0},{\"mesh\":1}],\"meshes\":[%s],\"materials\":[{\"name\":\"Skin\"}],\"animations\":[{\"name\":\"Say\",\"channels\":[%s],\"samplers\":[%s]}],\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}",
        meshes, channels, samplers, w.says, w.views, w.bin.n);
    JsonWrong wrong = {0};
    const Tree *t = jot_read(&m, jot_t(doc), &wrong);
    Bytes file = {0}, out = {0};
    SlimReport told;
    hold(t && !probe_bound(&m, t, &w.bin, &file), "a face for a test is none");
    const SlimFile of = {"SK_Face", file.p, file.n};
    const char *why = slim_glb(&m, &of, 1, &(SlimWant){.threads = 1}, &out, NULL, &told);
    SlimModel is = {0};
    if (!why) why = probe_plain(&m, &out, false);
    if (!why) why = slim_model(&m, "SK_Face", out.p, out.n, &is);
    if (why) { printf("BAD  a face: %s\n", why); bad++; mem_close(&m); return; }
    static const char *const NAME[3] = {"smile", "blink", "open"};
    // At a quarter: the head's smile is half on, and the teeth say .4, who come last; blink a quarter; open .8.
    static const float AT_[3] = {.4f, .25f, .8f};
    bool one = is.morphs.n == 3 && is.clips.n == 1;
    const SlimTrack *face = NULL;
    for (size_t k = 0; one && k < is.clips.p[0].tracks.n; k++) if (is.clips.p[0].tracks.p[k].what == 3) { one &= !face; face = &is.clips.p[0].tracks.p[k]; }
    hold(one && face && face->each == 3, "a head and its teeth are not one face");
    if (one && face && face->each == 3) {
        float got[3];
        slim_at(face, .25f, got);
        // Thirty moments a second may cut a peak between two of them a little lower.
        for (int k = 0; k < 3; k++) { hold(!strcmp(is.morphs.p[k].name, NAME[k]), "a shape has another name"); if (fabsf(got[k] - AT_[k]) > .05f) { printf("BAD  %s is %g on, not %g\n", NAME[k], (double)got[k], (double)AT_[k]); bad++; } }
        // The smile moves both: points of the teeth, above, and of the head.
        bool up_ = false, low = false;
        for (size_t k = 0; k < is.morphs.p[0].at.n; k++) { const float y = AT(is.points, is.morphs.p[0].at.p[k]).at.c[1]; up_ |= y > .4f; low |= y < .1f; }
        hold(up_ && low, "a smile moves only one of the two");
    }
    mem_close(&m);
    puts("faces: two meshes, three shapes, one clip");
}
static void dyed(void) {
    static const char *const MATS = "{\"name\":\"Clothes\",\"pbrMetallicRoughness\":{\"metallicFactor\":0},\"extras\":{\"relay\":{\"tint\":true}}},{\"name\":\"Coat\",\"alphaMode\":\"MASK\",\"pbrMetallicRoughness\":{\"metallicFactor\":0},\"extras\":{\"relay\":{\"fur\":{\"layers\":12}}}},"
        "{\"name\":\"Worn\",\"pbrMetallicRoughness\":{\"metallicFactor\":0}}";
    // By us, and by somebody else: there a colour in a point is one, whatever is said besides.
    for (int ours = 1; ours >= 0; ours--) {
        Mem m;
        mem_open(&m);
        Writing w = {.m = &m, .views = "", .says = ""};
        const char *prims = "";
        size_t each = 0;
        for (int k = 0; k < 3; k++) {
            Net n = {0};
            tube(&m, &n, 20, 16, .5f, .05f, 0.f, 0.f, 0.f, v3(0.f, .2f * (float)k, 0.f));
            each = n.corners.n / 3;
            Bytes c = {0};
            for (size_t i = 0; i < n.at.n; i++) { PUSH(&m, c, 200); PUSH(&m, c, 40); PUSH(&m, c, 10); PUSH(&m, c, 255); }
            const int color = put(&w, c.p, c.n, 5121, c.n / 4, "VEC4", ",\"normalized\":true");
            const char *s = part(&w, &n, k, false, ""), *at = strstr(s, "\"NORMAL\"");
            prims = jot_fmt(&m, "%s%s%.*s\"COLOR_0\":%d,%s", prims, k ? "," : "", (int)(at - s), s, color, at);
        }
        JsonWrong wrong = {0};
        const Tree *t = jot_read(&m, jot_t(jot_fmt(&m, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"%s\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"name\":\"SM_Dyed\",\"mesh\":0}],\"meshes\":[{\"primitives\":[%s]}],\"materials\":[%s],\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}",
            ours ? "relay-art 1" : "Blender", prims, MATS, w.says, w.views, w.bin.n)), &wrong);
        Bytes file = {0}, out = {0}, far[2] = {0};
        SlimReport told;
        SlimModel is = {0};
        hold(t && !probe_bound(&m, t, &w.bin, &file), "a model with colours is none");
        const SlimFile of = {"SM_Dyed", file.p, file.n};
        const char *why = slim_glb(&m, &of, 1, &(SlimWant){.class = SLIM_PROP, .plain = true, .threads = 1, .tris = 100000}, &out, far, &told);
        if (!why) why = slim_model(&m, "SM_Dyed", out.p, out.n, &is);
        if (why) { printf("BAD  %s\n", why); bad++; mem_close(&m); return; }
        size_t red = 0, white = 0;
        for (size_t i = 0; i < is.points.n; i++) { const uint8_t *c = is.points.p[i].color; red += c[0] == 200 && c[1] == 40 && c[2] == 10; white += c[0] == 255 && c[1] == 255 && c[2] == 255; }
        hold(red + white == is.points.n && red && !white == !ours, "a colour in a point is lost, or wear is one");
        hold(told.things.p[0].tris <= each * (ours ? 2 : 3) && told.things.p[0].tris > each * (ours ? 2 : 3) * 9 / 10, "the layers of a coat are there, or more is gone");
        hold(says(&out, "\"tint\":true") == !!ours, "an engine is not told of colours in the points");
        mem_close(&m);
    }
    // Hair by itself, and the same as something else.
    for (int hair = 1; hair >= 0; hair--) {
        Mem m;
        mem_open(&m);
        Writing w = {.m = &m, .views = "", .says = ""};
        Net n = {0};
        tube(&m, &n, 20, 16, .5f, .05f, 0.f, 0.f, 0.f, v3(0.f, 0.f, 0.f));
        const char *s = part(&w, &n, 0, false, "");
        JsonWrong wrong = {0};
        const Tree *t = jot_read(&m, jot_t(jot_fmt(&m, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"relay-art 1\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"name\":\"SM_Mane\",\"mesh\":0}],\"meshes\":[{\"primitives\":[%s]}],\"materials\":[{\"name\":\"Mane\",\"pbrMetallicRoughness\":{\"metallicFactor\":0},\"extras\":{\"relay\":{\"%s\":{\"coat\":true}}}}],"
            "\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}", s, hair ? "hair" : "other", w.says, w.views, w.bin.n)), &wrong);
        Bytes file = {0}, out = {0}, far[2] = {0};
        SlimReport told;
        hold(t && !probe_bound(&m, t, &w.bin, &file), "a model with hair is none");
        const SlimFile of = {"SM_Mane", file.p, file.n};
        const char *why = slim_glb(&m, &of, 1, &(SlimWant){.class = SLIM_PROP, .plain = true, .threads = 1, .tris = 100000}, &out, far, &told);
        if (why) { printf("BAD  %s\n", why); bad++; }
        else hold(says(&out, "\"baseColorFactor\":[0.65") == !!hair, "hair is as light as it was, or all is darker");
        mem_close(&m);
    }
    printf("dyed: a crowd's clothes alone\n");
}
static void broken(unsigned n) {
    uint32_t s = 11;
    unsigned read_ = 0;
    Mem m;
    mem_open(&m);
    Bytes file[3] = {model_made(&m, SECOND | GLASS | HULL, 1), model_made(&m, BONED | SHAPED | SECOND, 2), model_made(&m, 0, 3)};
    for (unsigned i = 0; i < n; i++) {
        Mem own;
        mem_open(&own);
        const Bytes *of = &file[i % 3];
        Bytes b = {0}, out = {0};
        bytes_put(&own, &b, of->p, of->n);
        const size_t words = 20 + slim_u32(b.p + 12);
        // Mostly what it says of itself, a digit for a digit, so that it is still read as JSON.
        for (unsigned k = 1 + next(&s) % 3; k--;) {
            size_t at = i % 4 == 3 ? words + next(&s) % (b.n - words) : 20 + next(&s) % (words - 20);
            if (i % 4 != 3) for (size_t t = 0; t < 400 && at < words && !(b.p[at] >= '0' && b.p[at] <= '9'); t++) at++;
            if (at < b.n) b.p[at] = i % 4 == 3 ? (uint8_t)next(&s) : (uint8_t)('0' + next(&s) % 10);
        }
        SlimReport told;
        const SlimFile one = {"SM_Broken", b.p, b.n};
        Bytes plain = {0};
        bytes_put(&own, &plain, b.p, b.n);
        if (!probe_plain(&own, &plain, false)) { const SlimFile o = {"SM_Broken", plain.p, plain.n}; read_ += !slim_glb(&own, &o, 1, &(SlimWant){.threads = 1, .tris = 300}, &out, NULL, &told); }
        else (void)slim_glb(&own, &one, 1, &(SlimWant){.threads = 1, .tris = 300}, &out, NULL, &told);
        mem_close(&own);
    }
    mem_close(&m);
    printf("broken: %u, %u read all the same\n", n, read_);
}
static void race(unsigned n) {
    Mem m;
    mem_open(&m);
    for (int how = 0; how < 3; how++) {
        const SlimPic p = made(&m, 64, 64, SLIM_COLOR, true, 3);
        Bytes out = {0};
        hold(!slim_ktx(&m, &p, &(SlimAsk){.how = (SlimHow)how, .fine = 60, .side = 5, .clear = true, .threads = n}, &out), "a picture is refused");
    }
    const Bytes file = model_made(&m, PAINTED | SECOND | GLASS | BONED, 4);
    const SlimFile of[2] = {{"SM_A", file.p, file.n}, {"SM_B", file.p, file.n}};
    Bytes out = {0};
    SlimReport told;
    hold(!slim_glb(&m, of, 2, &(SlimWant){.threads = n, .side = 128, .kb = 100}, &out, NULL, &told), "a model is refused");
    mem_close(&m);
    puts("race: 3 pictures and a file of two models");
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "known";
    const unsigned n = argc > 2 ? (unsigned)atoi(argv[2]) : 2;
    if (!strcmp(what, "known")) known();
    else if (!strcmp(what, "pictures")) pictures(n);
    else if (!strcmp(what, "packed")) packed(n);
    else if (!strcmp(what, "rows")) rows(n);
    else if (!strcmp(what, "spoilt")) spoilt(n);
    else if (!strcmp(what, "models")) models(n);
    else if (!strcmp(what, "cords")) cords();
    else if (!strcmp(what, "faces")) faces();
    else if (!strcmp(what, "dyed")) dyed();
    else if (!strcmp(what, "broken")) broken(n);
    else if (!strcmp(what, "race")) race(n);
    else { puts("test known | pictures <n> | packed <n> | rows <n> | spoilt <n> | models <n> | cords | faces | dyed | broken <n> | race <n>"); return 2; }
    return bad != 0;
}
