// The meshes of what is far away: a card, and a closed skin round a thing.
#include "far/in.h"
#include "solid/net.h"
#include <float.h>

static void layer(Mem *m, Mesh *to, const char *name, uint32_t by, const Data *d) { if (!mesh_set(m, to, name, by, d)) give_up("a layer of a far version that is not as long as it"); }
void afar_layers(Mem *m, Mesh *mesh, const V2s *uv, const V2s *uv2, const V3s *normal, const V4s *tangent) {
    Data d = {.kind = OF_V2};
    d.v2 = *uv;
    layer(m, mesh, "uv", BY_CORNER, &d);
    if (uv2) { d.v2 = *uv2; layer(m, mesh, "uv2", BY_CORNER, &d); }
    d = (Data){.kind = OF_V3};
    d.v3 = *normal;
    layer(m, mesh, "normal", BY_CORNER, &d);
    if (tangent) {
        V3s t = {0};
        Floats w = {0};
        for (size_t i = 0; i < tangent->n; i++) { const float *c = tangent->p[i].c; PUSH(m, t, v3(c[0], c[1], c[2])); PUSH(m, w, c[3]); }
        d.v3 = t;
        layer(m, mesh, "tangent", BY_CORNER, &d);
        d = (Data){.kind = OF_F32};
        d.f32 = w;
        layer(m, mesh, "tangent_w", BY_CORNER, &d);
    }
    Ids none = {0};
    SIZED(m, none, faces_of(mesh));
    FILL(none, 0);
    d = (Data){.kind = OF_U32};
    d.u32 = none;
    layer(m, mesh, "mat", BY_FACE, &d);
    layer(m, mesh, "part", BY_FACE, &d);
    Rgbas white = {0};
    SIZED(m, white, mesh->corners.n);
    memset(white.p, 255, white.n * sizeof *white.p);
    d = (Data){.kind = OF_RGBA8};
    d.rgba = white;
    layer(m, mesh, "color", BY_CORNER, &d);
}
Mesh afar_cards(Mem *m, const AfarCards *all) {
    V3s at = {0}, normal = {0};
    V2s uv = {0}, uv2 = {0};
    V4s tangent = {0};
    Tris tris = {0};
    for (size_t i = 0; i < all->n; i++) {
        const AfarCard *c = &all->p[i];
        const uint32_t first = (uint32_t)at.n;
        const float u[4] = {c->lo.c[0], c->hi.c[0], c->hi.c[0], c->lo.c[0]}, v[4] = {c->lo.c[1], c->lo.c[1], c->hi.c[1], c->hi.c[1]};
        for (int k = 0; k < 4; k++) PUSH(m, at, add(c->mid, add(mul(c->right, (u[k] * 2.f - 1.f) * c->half[0]), mul(c->up, (v[k] * 2.f - 1.f) * c->half[1]))));
        PUSH(m, tris, ((Tri){{first, first + 1, first + 2}}));
        PUSH(m, tris, ((Tri){{first, first + 2, first + 3}}));
        for (int k = 0; k < 6; k++) {
            const int q = "\0\1\2\0\2\3"[k];
            PUSH(m, uv, ((V2){{c->at.c[0] + u[q] * c->cell.c[0], c->at.c[1] + v[q] * c->cell.c[1]}}));
            PUSH(m, uv2, ((V2){{u[q] + c->shift, v[q]}}));
            PUSH(m, normal, cross(c->right, c->up));
            PUSH(m, tangent, ((V4){{c->right.c[0], c->right.c[1], c->right.c[2], 1.f}}));
        }
    }
    Mesh o = mesh_of_tris(m, at, tris);
    afar_layers(m, &o, &uv, &uv2, &normal, &tangent);
    return o;
}

// ---- what is known of it, in a layer of its own
enum { TOLD = 18 };
static void told_row(const AfarFacts *f, float to[TOLD]) {
    const float is[TOLD] = {f->metres, f->glow, (float)f->tris, (float)f->draws, (float)f->last, f->seconds, f->leafy, f->mid.c[0], f->mid.c[1], f->mid.c[2], f->reach, f->high, f->cell.c[0], f->cell.c[1], (float)f->wide, f->tilt, f->outline, f->color};
    memcpy(to, is, sizeof is);
}
void afar_told(Mem *m, Mesh *mesh, const AfarFacts *f) {
    float is[TOLD];
    told_row(f, is);
    V2s all = {0};
    SIZED(m, all, mesh->corners.n);
    FILL(all, ((V2){{0.f, 0.f}}));
    for (size_t i = 0; i < TOLD && i / 2 < all.n; i++) all.p[i / 2].c[i % 2] = SPOT(is, i);
    Data d = {.kind = OF_V2};
    d.v2 = all;
    layer(m, mesh, "far", BY_CORNER, &d);
}
static uint32_t whole_of(float x) { return x > 0.f && x < 4e9f ? (uint32_t)x : 0; }
bool afar_facts(const RAssetRecipe *a, const Mesh *mesh, AfarFacts *out) {
    const Layer *l = a && a->stand ? mesh_layer(mesh, "far") : NULL;
    *out = (AfarFacts){0};
    if (!l || l->data.kind != OF_V2 || l->data.v2.n < (TOLD + 1) / 2) return false;
    float is[TOLD] = {0.f};
    for (size_t i = 0; i < TOLD && i / 2 < l->data.v2.n; i++) SPOT(is, i) = l->data.v2.p[i / 2].c[i % 2];
    const RStand *s = a->stand;
    *out = (AfarFacts){.is = s->is, .views = s->views, .frames = s->frames, .all = s->all, .metres = is[0], .glow = is[1], .tris = whole_of(is[2]), .draws = whole_of(is[3]), .last = whole_of(is[4]), .seconds = is[5], .leafy = is[6],
        .mid = v3(is[7], is[8], is[9]), .reach = is[10], .high = is[11], .cell = {{is[12], is[13]}}, .wide = whole_of(is[14]), .tilt = is[15], .outline = is[16], .color = is[17]};
    return true;
}

// ---- a skin
typedef struct { size_t n[3]; V3 lo; float cell; } Cells;
static size_t at_(const Cells *r, size_t x, size_t y, size_t z) { return x + r->n[0] * (y + r->n[1] * z); }
/// How far each place is from the nearest that is `none` far, squared, along one line (Felzenszwalb and Huttenlocher).
static void line(const float *f, float *d, size_t *v, float *z, size_t n) {
    size_t k = 0;
    v[0] = 0; z[0] = -FLT_MAX; z[1] = FLT_MAX;
    for (size_t q = 1; q < n; q++) {
        float s;
        for (;;) {
            const float a = (float)q, b = (float)v[k];
            s = ((f[q] + a * a) - (f[v[k]] + b * b)) / (2.f * a - 2.f * b);
            if (s > z[k] || !k) break;
            k--;
        }
        if (s > z[k]) k++;
        v[k] = q; z[k] = s; z[k + 1] = FLT_MAX;
        if (!k) z[0] = -FLT_MAX;
    }
    k = 0;
    for (size_t q = 0; q < n; q++) { while (z[k + 1] < (float)q) k++; const float a = (float)q - (float)v[k]; d[q] = a * a + f[v[k]]; }
}
typedef struct { const Cells *r; Floats *d; int axis; } Measuring;
static void lines(void *of, size_t from, size_t to) {
    const Measuring *w = of;
    const Cells *r = w->r;
    const int a = w->axis, b = (a + 1) % 3, c = (a + 2) % 3;
    const size_t n = r->n[a], step = a == 0 ? 1 : a == 1 ? r->n[0] : r->n[0] * r->n[1];
    Mem own;
    mem_open(&own);
    Floats in = {0}, out = {0}, z = {0};
    LIST(size_t, Places);
    Places v = {0};
    SIZED(&own, in, n); SIZED(&own, out, n); SIZED(&own, z, n + 1); SIZED(&own, v, n);
    for (size_t i = from; i < to; i++) {
        size_t p[3];
        p[a] = 0; p[b] = i % r->n[b]; p[c] = i / r->n[b];
        const size_t first = at_(r, p[0], p[1], p[2]);
        for (size_t k = 0; k < n; k++) in.p[k] = AT(*w->d, first + k * step);
        line(in.p, out.p, v.p, z.p, n);
        for (size_t k = 0; k < n; k++) AT(*w->d, first + k * step) = out.p[k];
    }
    mem_close(&own);
}
#define AWAY 1e8f
static void measured(const Cells *r, Floats *d, unsigned threads) {
    for (int a = 0; a < 3; a++) { Measuring w = {r, d, a}; share(r->n[(a + 1) % 3] * r->n[(a + 2) % 3], 256, threads, lines, &w); }
}
typedef struct { const Bvh *tree; V3s *p; float most_; } Snapping;
static void snap(void *of, size_t from, size_t to) { const Snapping *w = of; for (size_t i = from; i < to; i++) { Near n; if (bvh_nearest(w->tree, AT(*w->p, i), w->most_, &n)) AT(*w->p, i) = n.at; } }
Why afar_skin(Mem *m, const Mesh *of, Flags solid, float cell, float shut, uint32_t tris, float off, bool onto, unsigned threads, Mesh *out) {
    Mem own;
    mem_open(&own);
    Box3 box;
    Tri3s all = {0};
    for (size_t f = 0; f < faces_of(of); f++) if (AT(solid, f)) { Tri3 t; for (size_t k = 0; k < 3; k++) t.p[k] = AT(of->at, AT(of->corners, f * 3 + k)); PUSH(&own, all, t); }
    if (!all.n) { mem_close(&own); return "nothing of it is solid"; }
    box = (Box3){all.p[0].p[0], all.p[0].p[0]};
    for (size_t i = 0; i < all.n; i++) for (int k = 0; k < 3; k++) { box.lo = lower(box.lo, all.p[i].p[k]); box.hi = upper(box.hi, all.p[i].p[k]); }
    const float r = mostf(shut / 2.f / cell, 1.f), pad = r + 3.f;
    Cells room = {.lo = sub(box.lo, v3(pad * cell, pad * cell, pad * cell)), .cell = cell};
    size_t cells = 1;
    for (int k = 0; k < 3; k++) { room.n[k] = place((double)((box.hi.c[k] - box.lo.c[k]) / cell + 2.f * pad)) + 2; cells *= room.n[k]; }
    if (cells > (size_t)1 << 27) { mem_close(&own); return "it is too large for so fine a skin"; }
    // Where anything is, then how far each place is from that.
    Floats d = {0};
    SIZED(&own, d, cells);
    FILL(d, AWAY);
    for (size_t i = 0; i < all.n; i++) {
        const V3 *p = all.p[i].p, e = sub(p[1], p[0]), g = sub(p[2], p[0]);
        const size_t nu = place((double)(mostf(len(e), mostf(len(g), len(sub(g, e)))) / cell * 2.f)) + 1;
        for (size_t u = 0; u <= nu; u++) for (size_t v = 0; u + v <= nu; v++) {
            const V3 q = add(p[0], add(mul(e, (float)u / (float)nu), mul(g, (float)v / (float)nu)));
            size_t c[3];
            for (int k = 0; k < 3; k++) c[k] = place((double)((q.c[k] - room.lo.c[k]) / cell + .5f));
            AT(d, at_(&room, c[0], c[1], c[2])) = 0.f;
        }
    }
    measured(&room, &d, threads);
    // What of the open can be come to from outside by a ball as large as the openings that are to be shut; then all that such a ball covers.
    Floats out_ = {0};
    Ids todo = {0};
    SIZED(&own, out_, cells);
    FILL(out_, AWAY);
    out_.p[0] = 0.f;
    PUSH(&own, todo, 0);
    while (todo.n) {
        const size_t i = todo.p[--todo.n], c[3] = {i % room.n[0], i / room.n[0] % room.n[1], i / (room.n[0] * room.n[1])}, step[3] = {1, room.n[0], room.n[0] * room.n[1]};
        for (int k = 0; k < 3; k++) for (int way = 0; way < 2; way++) {
            if (way ? c[k] + 1 >= room.n[k] : !c[k]) continue;
            const size_t to = way ? i + step[k] : i - step[k];
            if (AT(out_, to) == 0.f || AT(d, to) <= r * r) continue;
            AT(out_, to) = 0.f;
            PUSH(&own, todo, (uint32_t)to);
        }
    }
    measured(&room, &out_, threads);
    for (size_t i = 0; i < cells; i++) d.p[i] = (r - sqrtf(out_.p[i])) * cell;
    Grid g = grid_filled(room.n, room.lo, cell, d);
    Net net = grid_net(&own, &g, true, threads);
    if (!net.tris.n) { mem_close(&own); return "no skin goes round it"; }
    // Back onto the thing itself, as far as it is there.
    const Bvh tree = bvh_new(&own, all, threads);
    Snapping w = {&tree, &net.p, cell * 1.5f};
    if (onto) share(net.p.n, 512, threads, snap, &w);
    Mesh fine = net_mesh(&own, &net), fewer;
    fine.layers = (Layers){0};
    Why why = solid_fewer(&own, &fine, tris ? tris : 4, tris ? 0.f : off, &fewer);
    if (!why) {
        // What lies on the ground nobody sees from below.
        Flags keep = {0};
        for (size_t f = 0; f < faces_of(&fewer); f++) {
            const V3 n = face_way(&fewer, f);
            float top = -FLT_MAX;
            for (size_t k = 0; k < 3; k++) top = mostf(top, AT(fewer.at, AT(fewer.corners, f * 3 + k)).c[2]);
            const float area = len(n);
            PUSH(&own, keep, area > 1e-9f && !(n.c[2] < -.9f * area && top < box.lo.c[2] + cell * 2.f));
        }
        const Mesh kept = mesh_keep(&own, &fewer, keep);
        *out = mesh_copy(m, &kept);
    }
    if (why) why = make_say(m, "%s", why);
    mem_close(&own);
    return why;
}
