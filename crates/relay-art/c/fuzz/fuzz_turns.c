// Parts led past one another (door/turned.c, turns/): two or three boxes whose points and corners the bytes put anywhere, where each is at every step, sound turns or any numbers,
// and which pairs are asked about: refused with a reason, or steps that were asked for and distances that are numbers.
#include "door/door.h"
#include "fuzz/fuzz.h"
#include <stdio.h>
typedef struct { const uint8_t *p; size_t n, at; } In;
static uint8_t one(In *i) { return i->at < i->n ? i->p[i->at++] : 0; }
static float far_(In *i) { const uint8_t x = one(i); static const float ODD[6] = {NAN, INFINITY, -1e30f, 1e-30f, 9e5f, -4e4f}; return x < 6 ? ODD[x] : (float)(x - 128) / 100.f; }
static void lay(Mem *m, ImportArrays *all, const char *name, const void *p, size_t rows, size_t deep, size_t each, char kind, size_t size) {
    ImportArray a = {.rows = rows, .deep = deep, .each = each, .kind = kind, .size = (uint8_t)size, .p = p};
    snprintf(a.name, sizeof a.name, "%s", name);
    PUSH(m, *all, a);
}
static Bytes part(Mem *m, In *i) {
    static const uint32_t F[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    const uint8_t how = one(i);
    V3s v = {0}; Ids f = {0};
    float at[3], big[3];
    for (int k = 0; k < 3; k++) { at[k] = (float)(int8_t)one(i) / 200.f; big[k] = (float)(1 + one(i) % 64) / 200.f; }
    for (int q = 0; q < 8; q++) { V3 x; for (int k = 0; k < 3; k++) x.c[k] = at[k] + ((q >> k & 1) ? big[k] : -big[k]); PUSH(m, v, x); }
    for (int k = 0; k < 36; k++) PUSH(m, f, F[k]);
    for (int k = how & 3; k--;) { const uint8_t w = one(i); AT(v, w % 8).c[w / 8 % 3] = far_(i); }
    if (how & 4) { const uint8_t w = one(i); AT(f, w % 36) = one(i) % 9; }
    ImportArrays all = {0};
    lay(m, &all, "v", v.p, how & 64 ? 0 : 8, 1, 3, 'f', 4);
    lay(m, &all, "f", f.p, how & 8 ? one(i) % 13 : 12, 1, 3, 'u', 4);
    return import_npz_of(m, all.p, all.n);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const ASKS[4] = {"{\"do\": \"turns\", \"fine\": 0.05}", "{\"do\": \"turns\", \"hair\": 0.001, \"fine\": 0.02}", "{\"do\": \"turns\", \"hair\": 0.2, \"fine\": 100}", "{\"do\": \"turns\", \"hair\": 0, \"fine\": -1}"};
    if (n < 8) return 0;
    Mem m;
    JsonWrong w;
    mem_open(&m);
    In i = {p, n, 1};
    const size_t many = 2 + (p[0] >> 2 & 1);
    Bytes files[4] = {{0}}, glb = {0};
    DoorNames names = {0};
    for (size_t k = 0; k < many; k++) { files[k] = part(&m, &i); PUSH(&m, names, "part.npz"); }
    const size_t steps = 1 + one(&i) % 40, pairs = 1 + one(&i) % 3;
    Floats pose = {0}, pair = {0};
    for (size_t s = 0; s < steps; s++) for (size_t k = 0; k < many; k++) {
        // A turn about x, y or z and a way, each byte a step of it; with one bit, any numbers.
        const uint8_t how = one(&i);
        const int axis = how % 3, a = (axis + 1) % 3, b = (axis + 2) % 3;
        const double by = (double)(int8_t)one(&i) * .05;
        float x[12] = {0.f};
        x[axis * 4 + axis] = 1.f; x[a * 4 + a] = x[b * 4 + b] = (float)cos(by); x[a * 4 + b] = -(float)sin(by); x[b * 4 + a] = (float)sin(by);
        for (int q = 0; q < 3; q++) x[q * 4 + 3] = (float)(int8_t)one(&i) / 100.f;
        if (how > 250) x[how % 12] = far_(&i);
        for (int q = 0; q < 12; q++) PUSH(&m, pose, x[q]);
    }
    for (size_t k = 0; k < pairs; k++) { const uint8_t x = one(&i); PUSH(&m, pair, x == 255 ? far_(&i) : (float)(x % 4)); PUSH(&m, pair, (float)(x / 4 % 4)); PUSH(&m, pair, (float)(x / 16 % 5)); }
    ImportArrays last = {0};
    const uint8_t spoilt = one(&i);
    if (spoilt != 1) lay(&m, &last, "pose", pose.p, spoilt == 2 ? steps * many : steps, spoilt == 2 ? 1 : many, 12, 'f', 4);
    if (spoilt != 3) lay(&m, &last, "pair", pair.p, spoilt == 4 ? 0 : pairs, 1, 3, 'f', 4);
    files[many] = import_npz_of(&m, last.p, last.n);
    PUSH(&m, names, "way.npz");
    Door d = {.m = &m, .req = jot_read(&m, jot_t(ASKS[p[0] & 3]), &w), .threads = 1, .say = jot_object(&m)};
    const char *why = door_do(&d, "turns", &names, files, &glb);
    if (why && !*why) give_up("refused without a reason");
    if (!why) {
        if (d.out.n != 2) give_up("not two arrays");
        for (size_t r = 0; r < pairs * 4; r++) {
            const float *x = (const float *)(const void *)d.out.p[0].p + r * 8;
            for (int k = 0; k < 8; k++) if (!isfinite(x[k])) give_up("what is no number");
            if (x[0] >= (float)steps || x[0] < -1.f || x[1] < 0.f) give_up("a step nobody asked for, or less than no distance");
        }
        fuzz_look(d.out.p[1].p, pairs * steps);
    }
    mem_close(&m);
    return 0;
}
