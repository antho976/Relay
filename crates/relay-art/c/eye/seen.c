// See in.h: the body from ten sides, what is read at each pixel, and its pieces.
#include "eye/in.h"

static const float SIDES[GLANCE_VIEWS][2] = {{0.f, 8.f}, {45.f, 14.f}, {90.f, 8.f}, {135.f, 14.f}, {180.f, 8.f}, {225.f, 14.f}, {270.f, 8.f}, {315.f, 14.f}, {25.f, 50.f}, {205.f, 50.f}};
static const Data *layer(const Mesh *s, const char *name, uint32_t kind) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == kind ? &l->data : NULL; }

const Material *glance_stuff(const Glance *e, size_t t) { const size_t k = e->slot && t < e->slot->n ? e->slot->p[t] : 0; return k < e->b->looks.n ? &e->b->looks.p[k] : NULL; }
bool glance_judged(const Material *a) {
    if (!a) return true;
    return !(a->glass > 0.f || a->alpha < 0.99f || a->holes != HOLES_NONE || a->hair || a->ink || a->water || (a->emit.c[0] + a->emit.c[1] + a->emit.c[2] > 0.05f && !a->emit_map.of));
}
static V3 mixed(const V3s *v, size_t k, V3 c) {
    V3 o = {{0.f, 0.f, 0.f}};
    for (size_t j = 0; j < 3; j++) o = add(o, mul(AT(*v, k + j), c.c[j]));
    return o;
}
static float root3(float x) { return x > 0.f ? powf(x, 1.f / 3.f) : 0.f; }
/// Of light as it is, not as a screen has it.
static V3 oklab(V3 c) {
    const float l = root3(.4122214708f * c.c[0] + .5363325363f * c.c[1] + .0514459929f * c.c[2]), a = root3(.2119034982f * c.c[0] + .6806995451f * c.c[1] + .1073969566f * c.c[2]),
        b = root3(.0883024619f * c.c[0] + .2817188376f * c.c[1] + .6299787005f * c.c[2]);
    return v3(.2104542553f * l + .793617785f * a - .0040720468f * b, 1.9779984951f * l - 2.428592205f * a + .4505937099f * b, .0259040371f * l + .7827717662f * a - .808675766f * b);
}
bool glance_read(const Glance *e, uint32_t t, V3 p, V3 *lab, V3 *smooth, V3 *way) {
    const Material *a = glance_stuff(e, t);
    const Tri3 q = review_tri(e->s, t);
    const V3 c = see_weights(p, q.p[0], q.p[1], q.p[2]), flat = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
    V3 n = e->normal ? unit(mixed(e->normal, (size_t)t * 3, c)) : flat;
    if (!(dot(n, flat) > -0.2f)) n = flat;
    *smooth = *way = n;
    *lab = v3(.6f, 0.f, 0.f);
    if (!glance_judged(a)) return false;
    if (!a) return true;
    V3 tint = v3(1.f, 1.f, 1.f);
    V2 uv = {{0.f, 0.f}};
    // As the pictures of c/review have it: a painted body's layer says what its pictures show already.
    if (e->color && !(a->tint && e->b->painted && !a->dyed)) for (size_t j = 0; j < 3; j++) {
        tint.c[j] = 0.f;
        for (size_t k = 0; k < 3; k++) tint.c[j] += (float)AT(*e->color, (size_t)t * 3 + k).c[j] * c.c[k] / 255.f;
    } else if (!a->tint) tint = v3(0.f, 0.f, 0.f);
    if (e->uv) for (int j = 0; j < 2; j++) for (size_t k = 0; k < 3; k++) uv.c[j] += AT(*e->uv, (size_t)t * 3 + k).c[j] * c.c[k];
    Read r;
    material_read(a, &e->line, uv, tint, a->ior, 0.02f, FLT_MAX, &r);
    *lab = oklab(r.surface.color);
    if (!r.bumped || !e->uv) return true;
    const V3 e1 = sub(q.p[1], q.p[0]), e2 = sub(q.p[2], q.p[0]);
    const V2 u0 = AT(*e->uv, (size_t)t * 3), u1 = AT(*e->uv, (size_t)t * 3 + 1), u2 = AT(*e->uv, (size_t)t * 3 + 2);
    const float d1[2] = {u1.c[0] - u0.c[0], u1.c[1] - u0.c[1]}, d2[2] = {u2.c[0] - u0.c[0], u2.c[1] - u0.c[1]}, det = d1[0] * d2[1] - d1[1] * d2[0];
    if (!(fabsf(det) > 1e-14f)) return true;
    V3 tan = mul(sub(mul(e1, d2[1]), mul(e2, d1[1])), 1.f / det);
    tan = unit(sub(tan, mul(n, dot(tan, n))));
    const V3 bit = mul(cross(n, tan), copysignf(1.f, det));
    *way = unit(add(add(mul(tan, r.bump.c[0]), mul(bit, r.bump.c[1])), mul(n, r.bump.c[2])));
    return true;
}

typedef struct { const Glance *e; GlanceView *v; } Reads;
static void read_some(void *of, size_t from, size_t to) {
    const Reads *r = of;
    const Glance *e = r->e;
    GlanceView *v = r->v;
    for (size_t i = from; i < to; i++) {
        const uint32_t t = v->seen.tri.p[i];
        v->stuff.p[i] = 0;
        v->relief.p[i] = 0.f;
        v->at.p[i] = v->flat.p[i] = v->way.p[i] = v->lab.p[i] = v3(0.f, 0.f, 0.f);
        if (t == SEE_NONE) continue;
        V3 o, d, smooth;
        see_ray(&v->cam, ((float)(i % GLANCE_SIDE) + 0.5f) / (float)GLANCE_SIDE, ((float)(i / GLANCE_SIDE) + 0.5f) / (float)GLANCE_SIDE, &o, &d);
        const V3 p = add(o, mul(d, v->cam.eye.flat ? v->seen.z.p[i] : v->seen.z.p[i] / mostf(-dot(d, v->cam.eye.back), 1e-6f)));
        v->at.p[i] = p;
        v->flat.p[i] = unit(glance_out(e->s, t));
        v->stuff.p[i] = glance_read(e, t, p, &v->lab.p[i], &smooth, &v->way.p[i]);
        v->relief.p[i] = glance_turn(smooth, v->way.p[i]);
        // The far side of a thin thing is looked at as what is seen.
        if (dot(v->flat.p[i], d) > 0.f) { v->flat.p[i] = mul(v->flat.p[i], -1.f); v->way.p[i] = mul(v->way.p[i], -1.f); }
    }
}

/// A number of a point: alike for those in one place.
static uint64_t placed(V3 p) {
    uint64_t h = 0x9e3779b97f4a7c15u;
    for (int k = 0; k < 3; k++) { uint32_t b; const float x = p.c[k] + 0.f; memcpy(&b, &x, 4); h = (h ^ b) * 0xbf58476d1ce4e5b9u; h ^= h >> 29; }
    return h;
}
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { up.p[v] = AT(up, up.p[v]); v = up.p[v]; } return v; }
static void pieces_of(Glance *e) {
    Mem *m = e->m;
    const size_t n = e->s->at.n, faces = faces_of(e->s);
    Keyeds by = {0}, spare = {0};
    Ids to = {0}, up = {0}, of = {0};
    V3s at = {0};
    Tris tris = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, by, ((Keyed){placed(e->s->at.p[i]), (uint32_t)i}));
    if (n) sort_keyed(m, &by, &spare, e->threads);
    SIZED(m, to, n);
    for (size_t i = 0; i < n; i++) {
        const V3 p = e->s->at.p[by.p[i].v];
        // Two places of one number are told apart by where they are.
        bool new_ = !i || by.p[i].key != by.p[i - 1].key;
        for (int k = 0; k < 3 && !new_; k++) new_ = !(p.c[k] == at.p[at.n - 1].c[k]);
        if (new_) PUSH(m, at, p);
        to.p[by.p[i].v] = (uint32_t)(at.n - 1);
    }
    SIZED(m, up, at.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    for (size_t t = 0; t < faces; t++) {
        Tri x;
        for (size_t k = 0; k < 3; k++) x.v[k] = AT(to, AT(e->s->corners, t * 3 + k));
        PUSH(m, tris, x);
        for (size_t k = 1; k < 3; k++) { const uint32_t a = top(up, x.v[0]), b = top(up, x.v[k]); if (a != b) up.p[a < b ? b : a] = a < b ? a : b; }
    }
    SIZED(m, of, at.n);
    FILL(of, SEE_NONE);
    for (size_t t = 0; t < faces; t++) {
        const uint32_t r = top(up, tris.p[t].v[0]);
        if (of.p[r] == SEE_NONE) { of.p[r] = (uint32_t)e->pieces.n; PUSH(m, e->pieces, ((GlancePiece){.lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), .hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), .first = (uint32_t)t, .mat = e->slot && t < e->slot->n ? e->slot->p[t] : 0})); }
        PUSH(m, e->piece, of.p[r]);
        GlancePiece *q = &e->pieces.p[of.p[r]];
        const Tri3 x = review_tri(e->s, t);
        const float area = len(glance_out(e->s, t)) / 2.f;
        q->tris++;
        q->area += (double)area;
        q->mid = add(q->mid, mul(glance_middle(e->s, t), area));
        q->px += AT(e->px, t);
        for (int k = 0; k < 3; k++) { q->lo = lower(q->lo, x.p[k]); q->hi = upper(q->hi, x.p[k]); }
    }
    for (size_t i = 0; i < e->pieces.n; i++) { GlancePiece *q = &e->pieces.p[i]; q->mid = q->area > 1e-20 ? mul(q->mid, (float)(1. / q->area)) : mul(add(q->lo, q->hi), .5f); }
    // Of one stuff for the eye: one material, and much the same colour. Many models have one material for all they are of.
    V3s sum = {0};
    Ids seen = {0};
    SIZED(m, sum, e->pieces.n);
    FILL(sum, v3(0.f, 0.f, 0.f));
    SIZED(m, seen, e->pieces.n);
    FILL(seen, 0);
    for (size_t w = 0; w < GLANCE_VIEWS; w++) for (size_t i = 0; i < e->view[w].at.n; i++) if (e->view[w].stuff.p[i]) { const uint32_t p = AT(e->piece, e->view[w].seen.tri.p[i]); sum.p[p] = add(sum.p[p], e->view[w].lab.p[i]); seen.p[p]++; }
    V3s dyes = {0};
    Ids of_ = {0};
    for (size_t i = 0; i < e->pieces.n; i++) {
        GlancePiece *q = &e->pieces.p[i];
        const V3 dye = mul(sum.p[i], 1.f / (float)or1(seen.p[i]));
        size_t k = 0;
        while (k < dyes.n && !(of_.p[k] == q->mat && glance_far(dyes.p[k], dye) < 0.09f)) k++;
        if (k == dyes.n) { if (dyes.n < 64) { PUSH(m, dyes, dye); PUSH(m, of_, q->mat); } else k = 0; }
        q->dye = (uint32_t)k;
    }
    e->dyes = dyes.n;
    e->whole = mesh_of_tris(m, at, tris);
    e->edges = edges_of(m, &e->whole, e->threads);
}

void glance_open(Mem *m, const BodyOf *b, unsigned threads, Glance *e) {
    static const size_t SIZE[2] = {GLANCE_SIDE, GLANCE_SIDE};
    const Data *l;
    *e = (Glance){.m = m, .b = b, .s = b->mesh, .threads = threads, .size = mostf(review_size(b->mesh), 1e-9f)};
    material_linear(&e->line);
    if ((l = layer(e->s, "mat", OF_U32))) e->slot = &l->u32;
    if ((l = layer(e->s, "uv", OF_V2))) e->uv = &l->v2;
    if ((l = layer(e->s, "normal", OF_V3))) e->normal = &l->v3;
    if ((l = layer(e->s, "color", OF_RGBA8))) e->color = &l->rgba;
    SIZED(m, e->px, faces_of(e->s));
    FILL(e->px, 0);
    for (size_t i = 0; i < GLANCE_VIEWS; i++) {
        GlanceView *v = &e->view[i];
        v->turn = SIDES[i][0];
        v->tilt = SIDES[i][1];
        v->cam = see_eye(m, e->s, v->turn, v->tilt, SIZE, 0.94f);
        v->seen = see_seen(m, e->s, &v->cam, SIZE, NULL, threads);
        const size_t n = v->seen.tri.n;
        SIZED(m, v->at, n);
        SIZED(m, v->flat, n);
        SIZED(m, v->way, n);
        SIZED(m, v->lab, n);
        SIZED(m, v->stuff, n);
        SIZED(m, v->relief, n);
        share(n, 2048, threads, read_some, &(Reads){e, v});
        for (size_t k = 0; k < n; k++) if (v->seen.tri.p[k] != SEE_NONE) { AT(e->px, v->seen.tri.p[k])++; v->n++; }
        e->all += v->n;
    }
    pieces_of(e);
    e->tree = bvh_new(m, mesh_tri3s(m, e->s->at, e->s->corners), threads);
}
const char *glance_part(const Glance *e, uint32_t tri) { const uint32_t p = AT(e->b->part, tri); return p < e->b->parts.n ? e->b->parts.p[p].name : ""; }
const char *glance_long(Mem *m, float x) { return x >= 1.f ? ask_say(m, "%.2g m", (double)x) : x >= .1f ? ask_say(m, "%.0f cm", (double)(x * 100.f)) : x >= .01f ? ask_say(m, "%.1f cm", (double)(x * 100.f)) : ask_say(m, "%.2g mm", (double)(x * 1000.f)); }
size_t glance_side(const Glance *e, uint32_t tri) {
    size_t best = GLANCE_VIEWS, most_ = 0;
    for (size_t i = 0; i < GLANCE_VIEWS; i++) {
        size_t n = 0;
        for (size_t k = 0; k < e->view[i].seen.tri.n; k++) n += e->view[i].seen.tri.p[k] == tri;
        if (n > most_) { most_ = n; best = i; }
    }
    return best;
}
