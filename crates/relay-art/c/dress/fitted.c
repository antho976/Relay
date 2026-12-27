// What shoes and gloves share: src/rig/fitted/mod.rs in C. The figure's own two: `raised` is c/fig's, `lies_as` only shares memory, so there is none.
#include "dress/in.h"
#include "dress/fitted.h"

// solid/shape.c's (shapes::lay_box_uv); its header and the recipe's both have a word for a box, and cannot be read together.
void solid_box_uv(Mem *mem, Mesh *m, size_t grain, double uvscale, D2 off);

#define TURN 6.28318530717958647692f
uint32_t fitted_point(Mem *m, FittedBits *o, V3 p, V3 by, float low) {
    PUSH(m, o->at, p);
    PUSH(m, o->by, by);
    PUSH(m, o->low, low);
    return (uint32_t)o->at.n - 1;
}
void fitted_tri(Mem *m, FittedBits *o, Tri t, FittedOf of, bool inner) {
    PUSH(m, o->tris, t);
    PUSH(m, o->of, of);
    PUSH(m, o->inner, inner);
}
void fitted_facing(Mem *m, FittedBits *o, Tri t, V3 out, FittedOf of) {
    Tri3 c = tri_at(o->at, t);
    fitted_tri(m, o, dot(side_out(&c), out) < 0.f ? (Tri){{t.v[0], t.v[2], t.v[1]}} : t, of, false);
}

Mesh fitted_mesh(Mem *m, const FittedBits *o, V3s at, bool flip, const FittedMats *mats, FittedSlot slot) {
    Tris tris = SAME_OF(m, o->tris);
    if (flip) for (size_t i = 0; i < tris.n; i++) { uint32_t x = tris.p[i].v[1]; tris.p[i].v[1] = tris.p[i].v[2]; tris.p[i].v[2] = x; }
    Mesh out = mesh_of_tris(m, at, tris);
    const char *const of[] = {
        [FIT_UPPER] = NULL, [FIT_TRIM] = mats->trim, [FIT_WELT] = mats->trim, [FIT_LINING] = mats->lining, [FIT_SOLE] = mats->sole, [FIT_HEEL] = mats->heel,
        [FIT_LACE] = mats->lace, [FIT_ELASTIC] = mats->lace, [FIT_METAL] = mats->metal, [FIT_THREAD] = mats->thread,
    };
    uint32_t slots[sizeof of / sizeof *of] = {0};
    bool has[sizeof of / sizeof *of] = {0};
    // Asked for in the order they come up in, which is the order the slots are made in.
    Data own = {.kind = OF_U32}, worn = {.kind = OF_U32}, none = {.kind = OF_F32}, mark = {.kind = OF_F32};
    for (size_t t = 0; t < o->of.n; t++) {
        FittedOf k = o->of.p[t];
        if (!SPOT(has, k)) { has[k] = true; slots[k] = slot.slot(slot.of, of[k] ? of[k] : mats->own); }
        PUSH(m, own.u32, slots[k]);
        PUSH(m, worn.u32, AT(o->inner, t) || !(k == FIT_UPPER || k == FIT_TRIM || k == FIT_ELASTIC));
    }
    solid_box_uv(m, &out, 0, 1., (D2){{0., 0.}});
    ZEROES(m, none.f32, tris.n);
    for (size_t i = 0; i < at.n; i++) PUSH(m, mark.f32, (float)i);
    mesh_set(m, &out, "mat", BY_FACE, &own);
    mesh_set(m, &out, "wear", BY_FACE, &none);
    none.f32 = SAME_OF(m, none.f32);
    mesh_set(m, &out, "rand", BY_FACE, &none);
    // Its outer side, and what is behind that or stands on it: see poke.
    mesh_set(m, &out, "worn", BY_FACE, &worn);
    mesh_set(m, &out, FITTED_MARK, BY_POINT, &mark);
    return out;
}

typedef struct { FittedFeel feel; float from, to; Floats r; } Feeling;
static void feel_some(void *of, size_t from, size_t to) {
    Feeling *f = of;
    for (size_t i = from; i < to; i++) {
        float r;
        AT(f->r, i) = f->feel.far(f->feel.of, f->from + (f->to - f->from) * (float)(i / FITTED_ROUND) / (float)(FITTED_ROWS - 1), (float)(i % FITTED_ROUND) / (float)FITTED_ROUND * TURN, &r) ? r : NAN;
    }
}
/// The next that is there from `i` on, `step` by `step`, and how many steps off.
static float next_there(const float *own, size_t i, size_t step, float usual, size_t *off) {
    for (size_t k = 1; k < FITTED_ROUND; k++) { float x = own[(i + step * k) % FITTED_ROUND]; if (isfinite(x)) { *off = k; return x; } }
    *off = 1;
    return usual;
}
FittedLimb fitted_limb(Mem *m, float from, float to, float usual, size_t even, FittedFeel feel, unsigned threads) {
    enum { N = FITTED_ROUND };
    Feeling f = {feel, from, to, {0}};
    SIZED(m, f.r, FITTED_ROWS * N);
    share(f.r.n, 8, threads, feel_some, &f);
    float was[N], own[N];
    for (int k = 0; k < N; k++) was[k] = usual;
    for (size_t j = 0; j < FITTED_ROWS; j++) {
        float *row = f.r.p + j * N;
        int there = 0;
        for (int k = 0; k < N; k++) there += isfinite(row[k]) != 0;
        // Where most of it is open it is as it was before.
        if (there * 5 < N * 2) { copy(row, was, sizeof was); continue; }
        copy(own, row, sizeof own);
        for (size_t i = 0; i < N; i++) {
            if (isfinite(row[i])) continue;
            size_t a, b;
            float x = next_there(own, i, 1, usual, &a), y = next_there(own, i, N - 1, usual, &b);
            row[i] = (x * (float)b + y * (float)a) / (float)(a + b);
        }
        copy(was, row, sizeof was);
    }
    for (size_t n = 0; n < even; n++) {
        Floats w = SAME_OF(m, f.r);
        #define HAS(j, k) w.p[(j) * N + (k) % N]
        for (size_t j = 0; j < FITTED_ROWS; j++) for (size_t k = 0; k < N; k++) {
            float round = (HAS(j, k + N - 1) + 2.f * HAS(j, k) + HAS(j, k + 1)) / 4.f;
            f.r.p[j * N + k] = n % 2 == 0 ? round : (HAS(j ? j - 1 : 0, k) + 2.f * round + HAS(j + 1 < FITTED_ROWS ? j + 1 : FITTED_ROWS - 1, k)) / 4.f;
        }
        #undef HAS
    }
    return (FittedLimb){f.r, from, to};
}
static void blend(float f, float w[4]) {
    float g = 1.f - f;
    w[0] = g * g * g / 6.f;
    w[1] = (3.f * f * f * f - 6.f * f * f + 4.f) / 6.f;
    w[2] = (3.f * g * g * g - 6.f * g * g + 4.f) / 6.f;
    w[3] = f * f * f / 6.f;
}
float fitted_limb_at(const FittedLimb *l, float z, float a) {
    float y = withinf((z - l->from) / (l->to - l->from), 0.f, 1.f) * (float)(FITTED_ROWS - 1), x = remf(a / TURN, 1.f) * (float)FITTED_ROUND;
    float i = floorf(x), j = floorf(y), u[4], v[4], s = 0.f;
    blend(x - i, u);
    blend(y - j, v);
    size_t col = place((double)i);
    int row = (int)place((double)j);
    for (int m = 0; m < 4; m++) {
        int q = row + m - 1;
        q = q < 0 ? 0 : q > FITTED_ROWS - 1 ? FITTED_ROWS - 1 : q;
        for (size_t n = 0; n < 4; n++) s += AT(l->r, (size_t)q * FITTED_ROUND + (col + n + FITTED_ROUND - 1) % FITTED_ROUND) * u[n] * v[m];
    }
    return s;
}

static uint32_t root(Ids up, uint32_t x) { while (AT(up, x) != x) { up.p[x] = AT(up, up.p[x]); x = up.p[x]; } return x; }
Floats fitted_sides(Mem *m, const Mesh *mesh, Ids part, uint32_t which, float high) {
    size_t points = mesh->at.n;
    Ids up = {0};
    Flags own = {0};
    Edges n = {0};                                           // of each piece, how many points it has to the right and to the left
    Floats out = {0};
    SIZED(m, up, points);
    for (size_t i = 0; i < points; i++) up.p[i] = (uint32_t)i;
    ZEROES(m, own, points);
    ZEROES(m, n, points);
    SIZED(m, out, points);
    for (size_t t = 0; t < faces_of(mesh); t++) {
        if (AT(part, t) != which) continue;
        uint32_t from = AT(mesh->from, t), to = AT(mesh->from, t + 1);
        bool over = false;
        for (uint32_t c = from; c < to; c++) over |= AT(mesh->at, AT(mesh->corners, c)).c[2] > high;
        if (over) continue;
        for (uint32_t c = from; c < to; c++) {
            uint32_t w = AT(mesh->corners, c), a = root(up, AT(mesh->corners, from)), b = root(up, w);
            AT(own, w) = 1;
            AT(up, a > b ? a : b) = a < b ? a : b;
        }
    }
    for (size_t v = 0; v < points; v++) if (own.p[v]) AT(n, root(up, (uint32_t)v)).v[mesh->at.p[v].c[0] > 0.f]++;
    for (size_t v = 0; v < points; v++) { Edge e = AT(n, root(up, (uint32_t)v)); out.p[v] = e.v[1] > 4 * e.v[0] ? 1.f : e.v[0] > 4 * e.v[1] ? -1.f : 0.f; }
    return out;
}

static V3s ways_of(Mem *m, const Mesh *mesh, Ids own, V3s at) {
    V3s n = {0};
    ZEROES(m, n, at.n);
    for (size_t i = 0; i < own.n; i++) {
        uint32_t from = AT(mesh->from, own.p[i]), to = AT(mesh->from, own.p[i] + 1);
        Tri3 c = tri_at(at, (Tri){{AT(mesh->corners, from), AT(mesh->corners, from + 1), AT(mesh->corners, from + 2)}});
        V3 d = side_out(&c);
        for (uint32_t k = from; k < to; k++) { V3 *x = &AT(n, AT(mesh->corners, k)); *x = add(*x, d); }
    }
    for (size_t v = 0; v < n.n; v++) n.p[v] = unit(n.p[v]);
    return n;
}
void fitted_moved(Mem *m, Mesh *mesh, Ids part, uint32_t which, float t, FittedMove to) {
    Ids own = {0};
    for (size_t f = 0; f < faces_of(mesh); f++) if (AT(part, f) == which) PUSH(m, own, (uint32_t)f);
    V3s at = SAME_OF(m, mesh->at), was = ways_of(m, mesh, own, mesh->at);
    for (size_t v = 0; v < at.n; v++) {
        V3 n = was.p[v];
        if (len(n) > 0.5f) at.p[v] = add(to.to(to.of, v, sub(at.p[v], mul(n, t / 2.f))), mul(n, t / 2.f));
    }
    V3s now = ways_of(m, mesh, own, at);
    Layer *l = mesh_layer(mesh, "normal");
    if (l && l->data.kind == OF_V3) {
        for (size_t i = 0; i < own.n; i++) for (uint32_t c = 0, f = own.p[i], many = AT(mesh->from, f + 1) - AT(mesh->from, f); c < many; c++) {
            uint32_t v = AT(mesh->corners, AT(mesh->from, f) + c);
            V3 a = AT(was, v), b = AT(now, v), *n;
            // Its place as if every face before it had three corners, as the garments' have.
            if (dot(a, b) < 0.99999f && len(a) > 0.5f && len(b) > 0.5f) { n = &AT(l->data.v3, (size_t)f * 3 + c); *n = unit(quat_turn(quat_between(a, b), *n)); }
        }
    }
    mesh->at = at;
}
