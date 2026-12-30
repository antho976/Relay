// One skin (onebody/): two to four boxes whose points and corners the bytes put anywhere, open or whole, with or without a picture, and what is said of
// each two of them: a skin that is closed and whose points are numbers, or a reason.
#include "fuzz/fuzz.h"
#include "onebody/onebody.h"
typedef struct { const uint8_t *p; size_t n, at; } In;
static uint8_t one(In *i) { return i->at < i->n ? i->p[i->at++] : 0; }
static float far_(In *i) { const uint8_t x = one(i); static const float ODD[4] = {NAN, INFINITY, -1e30f, 1e-30f}; return x < 4 ? ODD[x] : (float)x / 100.f; }
static Mesh part(Mem *m, In *i) {
    static const uint32_t F[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    const uint8_t how = one(i);
    float at[3], big[3];
    for (int k = 0; k < 3; k++) { at[k] = (float)(int8_t)one(i) / 200.f; big[k] = (float)(1 + one(i) % 64) / 100.f; }
    V3s p = {0}; Tris f = {0}; V2s uv = {0}; Ids mat = {0};
    for (int q = 0; q < 8; q++) { V3 x; for (int k = 0; k < 3; k++) x.c[k] = at[k] + ((q >> k & 1) ? big[k] : -big[k]) + (how & 1 ? (float)(int8_t)one(i) / 400.f : 0.f); PUSH(m, p, x); }
    if (how & 2) { const uint8_t w = one(i); AT(p, w % 8).c[w / 8 % 3] = far_(i); }
    for (int t = 0; t < 12; t++) PUSH(m, f, ((Tri){{F[t * 3], F[t * 3 + 1], F[t * 3 + 2]}}));
    if (how & 4) { const uint8_t w = one(i); AT(f, w % 12).v[w / 12 % 3] = one(i) % 8; }
    if (how & 8) f.n -= 1 + one(i) % 3;
    for (size_t t = 0; t < f.n * 3; t++) { if (how & 16) PUSH(m, uv, ((V2){{far_(i), far_(i)}})); if (t % 3 == 0) PUSH(m, mat, one(i) % 3); }
    Mesh o = mesh_of_tris(m, p, f);
    if (uv.n) (void)mesh_give(m, &o, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
    if (how & 32) (void)mesh_give(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    return o;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const NAME[4] = {"trunk", "arm", "leg", "ear"};
    if (n < 8) return 0;
    Mem m;
    mem_open(&m);
    In i = {p, n, 1};
    const uint32_t many = 2 + p[0] % 3;
    Mesh of[4];
    OneAsk ask = {.detail = p[0] & 64 ? far_(&i) : .5f};
    for (uint32_t k = 0; k < many; k++) { of[k] = part(&m, &i); PUSH(&m, ask.of, ((OnePart){NAME[k], &of[k]})); }
    if (p[0] & 16) for (uint32_t k = 0; k < many * many; k++) PUSH(&m, ask.r, far_(&i));
    if (p[0] & 32) for (uint32_t k = 0; k < many * many; k++) PUSH(&m, ask.fold, far_(&i));
    if (p[0] & 128) { for (uint32_t k = 0; k < many * many; k++) PUSH(&m, ask.r_by, (int32_t)(one(&i) % 4) - 1); for (uint32_t k = 0; k < many * 8; k++) PUSH(&m, ask.by, far_(&i)); }
    OneSkin s;
    const Why why = onebody_made(&m, &ask, 1, &s);
    if (why && !*why) give_up("refused without a reason");
    if (!why) {
        for (size_t v = 0; v < s.mesh.at.n; v++) for (int k = 0; k < 3; k++) if (!isfinite(s.mesh.at.p[v].c[k])) give_up("a point is no number");
        const Report r = mesh_report(&s.mesh, 1);
        if (s.mesh.at.n && (r.open || r.flipped)) give_up("the skin is open");
        LOOK(s.part); LOOK(s.rows); LOOK(s.nears); LOOK(s.seams); LOOK(s.joints);
    }
    mem_close(&m);
    return 0;
}
