// Skin that a face shape would turn over. A jaw that comes down on a short thick neck has nowhere to put the skin between them: rows of it
// lie the wrong way up and shine through. There it gives way together with what is round it. The C of src/rig/human/unfold.rs.
#include "human/head.h"

/// How far a face may turn before it counts as turned over, as a cosine, and how often it is evened out at most.
#define OVER 0.10f
enum { TIMES = 90 };
static V3 facing(V3s at, Tri t, const V3s *by) {
    V3 p[3];
    for (int k = 0; k < 3; k++) { p[k] = AT(at, t.v[k]); if (by) p[k] = add(p[k], AT(*by, t.v[k])); }
    return cross(sub(p[1], p[0]), sub(p[2], p[0]));
}
static size_t turned_over(Ids near, V3s at, Tris tris, V3s by, Ids *bad) {
    bad->n = 0;
    for (size_t i = 0; i < near.n; i++) {
        V3 a = facing(at, AT(tris, AT(near, i)), 0), b = facing(at, AT(tris, AT(near, i)), &by);
        if (dot(a, b) < OVER * len(a) * len(b)) { bad->n++; AT(*bad, bad->n - 1) = AT(near, i); }
    }
    return bad->n;
}
void unfold_moves(V3s at, Tris tris, const uint8_t *on, V3s by) {
    if (by.n != at.n) give_up("a movement that is not one for each point");
    Mem own, *m = &own;
    mem_open(m);
    Ids near = {0}, bad = {0}, from = {0}, all = {0}, beside = {0}, begins = {0}, some = {0};
    for (uint32_t t = 0; t < tris.n; t++) {
        if (!on[t]) continue;
        bool goes = false;
        for (int k = 0; k < 3; k++) { V3 d = AT(by, AT(tris, t).v[k]); goes |= d.c[0] != 0.f || d.c[1] != 0.f || d.c[2] != 0.f; }
        if (goes) PUSH(m, near, t);
    }
    SIZED(m, bad, near.n);
    if (!turned_over(near, at, tris, by, &bad)) { mem_close(m); return; }
    // Who is beside whom, among the faces it may touch.
    SIZED(m, from, at.n + 1);
    FILL(from, 0);
    for (size_t t = 0; t < tris.n; t++) if (on[t]) for (int k = 0; k < 3; k++) AT(from, AT(tris, t).v[k] + 1) += 2;
    for (size_t v = 0; v < at.n; v++) AT(from, v + 1) += AT(from, v);
    SIZED(m, all, AT(from, at.n));
    SIZED(m, some, at.n);
    copy(some.p, from.p, at.n * sizeof *some.p);
    for (size_t t = 0; t < tris.n; t++) if (on[t]) for (int k = 0; k < 3; k++) { uint32_t a = AT(tris, t).v[k], b = AT(tris, t).v[(k + 1) % 3]; AT(all, AT(some, a)++) = b; AT(all, AT(some, b)++) = a; }
    PUSH(m, begins, 0);
    for (size_t v = 0; v < at.n; v++) {
        uint32_t a = AT(from, v), b = AT(from, v + 1);
        for (uint32_t i = a + 1; i < b; i++) { uint32_t x = AT(all, i), k = i; while (k > a && AT(all, k - 1) > x) { AT(all, k) = AT(all, k - 1); k--; } AT(all, k) = x; }
        for (uint32_t i = a; i < b; i++) if (i == a || AT(all, i) != AT(all, i - 1)) PUSH(m, beside, AT(all, i));
        PUSH(m, begins, (uint32_t)beside.n);
    }
#define BESIDE(v, i) for (uint32_t i = AT(begins, v); i < AT(begins, (v) + 1); i++)
    Flags held = {0}, give = {0}, next = {0};
    V3s was = {0};
    SIZED(m, held, at.n);
    SIZED(m, give, at.n);
    SIZED(m, next, at.n);
    SIZED(m, was, at.n);
    FILL(held, 0);
    for (int i = 0; i < TIMES; i++) {
        // All that ever was turned over, and two rows round it; more of them where that does not do.
        for (size_t t = 0; t < bad.n; t++) for (int k = 0; k < 3; k++) AT(held, AT(tris, AT(bad, t)).v[k]) = 1;
        copy(give.p, held.p, at.n);
        for (int j = 0; j < 2 + i / 15; j++) {
            for (size_t v = 0; v < at.n; v++) { bool x = AT(give, v); if (!x) BESIDE(v, b) if (AT(give, AT(beside, b))) { x = true; break; } AT(next, v) = x; }
            Flags x = give; give = next; next = x;
        }
        some.n = 0;
        for (size_t v = 0; v < at.n; v++) if (AT(give, v) && AT(begins, v) < AT(begins, v + 1)) PUSH(m, some, (uint32_t)v);
        // A deep fold, under an ogre's chin, takes many times what a man's neck does.
        for (int j = 0; j < 1 + i / 6; j++) {
            copy(was.p, by.p, at.n * sizeof *was.p);
            for (size_t s = 0; s < some.n; s++) {
                uint32_t v = AT(some, s);
                V3 sum = v3(0.f, 0.f, 0.f);
                BESIDE(v, b) sum = add(sum, AT(was, AT(beside, b)));
                AT(by, v) = add(mul(AT(was, v), 0.4f), mul(mul(sum, 1.f / (float)(AT(begins, v + 1) - AT(begins, v))), 0.6f));
            }
        }
        if (!turned_over(near, at, tris, by, &bad)) break;
    }
    mem_close(m);
}
