// c/small by itself (check.sh): what others packed is read as they read it; pictures of every kind packed and read again, near enough to what they were, the
// same on one thread as on many; and files with bytes wrong.
//   test known          blocks of UASTC and ASTC and a Zstandard file that others made
//   test pictures <n>   n made up pictures in each of the three ways, with and without holes
//   test packed <n>     n runs of bytes of all kinds, packed and unpacked
//   test rows <n>       n meshes and tables of numbers packed, and unpacked by probe/unpack.c
//   test spoilt <n>     n pictures with bytes wrong: refused with a reason, or read
//   test race <n>       the same on n threads
// run: known
// run: pictures 3
// run: packed 60
// run: rows 60
// run: spoilt 400
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "small/in.h"
#include "small/known.h"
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
static void race(unsigned n) {
    Mem m;
    mem_open(&m);
    for (int how = 0; how < 3; how++) {
        const SlimPic p = made(&m, 64, 64, SLIM_COLOR, true, 3);
        Bytes out = {0};
        hold(!slim_ktx(&m, &p, &(SlimAsk){.how = (SlimHow)how, .fine = 60, .side = 5, .clear = true, .threads = n}, &out), "a picture is refused");
    }
    mem_close(&m);
    puts("race: 3 pictures");
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "known";
    const unsigned n = argc > 2 ? (unsigned)atoi(argv[2]) : 2;
    if (!strcmp(what, "known")) known();
    else if (!strcmp(what, "pictures")) pictures(n);
    else if (!strcmp(what, "packed")) packed(n);
    else if (!strcmp(what, "rows")) rows(n);
    else if (!strcmp(what, "spoilt")) spoilt(n);
    else if (!strcmp(what, "race")) race(n);
    else { puts("test known | pictures <n> | packed <n> | rows <n> | spoilt <n> | race <n>"); return 2; }
    return bad != 0;
}
