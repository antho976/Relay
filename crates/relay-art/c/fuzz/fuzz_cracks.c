// How a layer on a mesh cracks (door/cracks.c, craze/): a small sheet or a box whose points and corners the bytes put anywhere, places on it with sound numbers or any, and what the ask
// says of the layer: refused with a reason, or cracks that are numbers and plates that are there.
#include "door/door.h"
#include "fuzz/fuzz.h"
#include <stdio.h>
typedef struct { const uint8_t *p; size_t n, at; } In;
static uint8_t one(In *i) { return i->at < i->n ? i->p[i->at++] : 0; }
static float odd(In *i) { const uint8_t x = one(i); static const float ODD[8] = {NAN, INFINITY, -1e30f, 1e-30f, 9e5f, -4e4f, 0.f, 1e3f}; return x < 8 ? ODD[x] : (float)(x - 128) / 2000.f; }
static void lay(Mem *m, ImportArrays *all, const char *name, const void *p, size_t rows, size_t each, char kind) {
    ImportArray a = {.rows = rows, .deep = 1, .each = each, .kind = kind, .size = 4, .p = p};
    snprintf(a.name, sizeof a.name, "%s", name);
    PUSH(m, *all, a);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const ASKS[6] = {"{\"do\": \"cracks\"}", "{\"do\": \"cracks\", \"across\": 2.5, \"far\": 1.5, \"rough\": 0}", "{\"do\": \"cracks\", \"far\": 12, \"rough\": 4, \"sharp\": -1, \"seed\": 9}", "{\"do\": \"cracks\", \"across\": 0.05, \"sharp\": 1}",
        "{\"do\": \"cracks\", \"far\": 0}", "{\"do\": \"cracks\", \"across\": 20, \"far\": 20, \"seed\": -3.5}"};
    if (n < 6) return 0;
    Mem m;
    JsonWrong w;
    mem_open(&m);
    In i = {p, n, 1};
    // A sheet of 4 by 4 squares, 4 cm wide; the first byte bends it, and spoils places and corners of it.
    V3s v = {0}; Ids f = {0};
    const uint8_t how = one(&i);
    for (int q = 0; q < 25; q++) PUSH(&m, v, v3((float)(q % 5) * .01f, (float)(q / 5) * .01f, how & 16 ? (float)(q % 5 > 2) * .01f * (float)(q % 5 - 2) : 0.f));
    for (uint32_t q = 0; q < 16; q++) { const uint32_t a = q / 4 * 5 + q % 4; const uint32_t c[6] = {a, a + 1, a + 6, a, a + 6, a + 5}; for (int k = 0; k < 6; k++) PUSH(&m, f, c[k]); }
    for (int k = how & 3; k--;) { const uint8_t at = one(&i); AT(v, at % 25).c[at / 25 % 3] = odd(&i); }
    for (int k = how >> 2 & 3; k--;) { const uint8_t at = one(&i); AT(f, at % 96) = one(&i) % 26; }
    ImportArrays all = {0}, last = {0};
    lay(&m, &all, "v", v.p, 25, 3, 'f');
    lay(&m, &all, "f", f.p, how & 32 ? one(&i) % 33 : 32, 3, 'u');
    // Places on the triangles, a few bytes for many of them; then single numbers of theirs spoilt.
    const size_t many = 1 + (size_t)one(&i) * 4;
    const float deep = .0008f + (float)one(&i) * 1e-4f;
    uint32_t dice = one(&i) * 2654435761u + 1;
    V3s at = {0}, grain = {0}; Ids tri = {0}; Floats x[3] = {{0}, {0}, {0}};
    for (size_t k = 0; k < many; k++) {
        float s[2];
        for (int q = 0; q < 2; q++) { dice = dice * 1664525u + 1013904223u; s[q] = (float)(dice >> 8) / 16777216.f; }
        const uint32_t t = dice % 32;
        if (s[0] + s[1] > 1.f) { s[0] = 1.f - s[0]; s[1] = 1.f - s[1]; }
        const V3 a = AT(v, AT(f, t * 3) % 25), b = AT(v, AT(f, t * 3 + 1) % 25), c = AT(v, AT(f, t * 3 + 2) % 25);
        PUSH(&m, at, add(a, add(mul(sub(b, a), s[0]), mul(sub(c, a), s[1])))); PUSH(&m, tri, t);
        PUSH(&m, x[0], 1.f); PUSH(&m, x[1], 1.f + .3f * s[0]); PUSH(&m, x[2], deep);
        PUSH(&m, grain, v3(1.f, s[1] * .2f, 0.f));
    }
    const uint8_t spoilt = one(&i);
    for (int k = spoilt & 7; k--;) { const size_t r = (size_t)(one(&i) * 4 + one(&i) % 4) % many; const uint8_t which = one(&i) % 6; const float to = odd(&i); if (which < 3) AT(x[which], r) = which == 2 ? fabsf(to) : to; else if (which == 3) AT(at, r).c[r % 3] = to; else if (which == 4) AT(grain, r).c[r % 3] = to; else AT(tri, r) = (uint32_t)one(&i); }
    if (spoilt >> 3 != 1) lay(&m, &last, "at", at.p, spoilt >> 3 == 2 ? 0 : many, 3, 'f');
    lay(&m, &last, "tri", tri.p, spoilt >> 3 == 3 ? many / 2 : many, 1, 'u');
    lay(&m, &last, "pull", x[0].p, many, 1, 'f'); lay(&m, &last, "bear", x[1].p, many, 1, 'f');
    if (spoilt >> 3 != 4) lay(&m, &last, "deep", x[2].p, many, 1, 'f');
    if (p[0] & 8) lay(&m, &last, "grain", grain.p, many, spoilt >> 3 == 5 ? 2 : 3, 'f');
    Bytes files[2] = {import_npz_of(&m, all.p, all.n), import_npz_of(&m, last.p, last.n)}, glb = {0};
    DoorNames names = {0};
    PUSH(&m, names, "skin.npz"); PUSH(&m, names, "layer.npz");
    Door d = {.m = &m, .req = jot_read(&m, jot_t(ASKS[p[0] % 6]), &w), .threads = 1, .say = jot_object(&m)};
    const char *why = door_do(&d, "cracks", &names, files, &glb);
    if (why && !*why) give_up("refused without a reason");
    if (!why) {
        if (d.out.n != 4 || d.out.p[3].rows != many) give_up("not its four arrays");
        const float *b = (const float *)(const void *)d.out.p[0].p;
        for (size_t k = 0; k < d.out.p[0].rows * 11; k++) if (!isfinite(b[k])) give_up("a crack that is no number");
        fuzz_look(d.out.p[1].p, d.out.p[1].rows * 12);
        fuzz_look(d.out.p[2].p, d.out.p[2].rows * 20);
        fuzz_look(d.out.p[3].p, many * 4);
    }
    mem_close(&m);
    return 0;
}
