// See lit.h. The studio of paint/shot.c: a ray a quarter of a pixel, what it meets shaded by the pictures there, and a ray to the light. Each sum
// here is one of its sums, in its order: whoever changes the one changes the other.
#include <float.h>
#include <stdio.h>
#include "file/png.h"
#include "mesh/bvh.h"
#include "paint/paint.h"
#include "view/lit.h"

typedef struct { uint8_t c[3]; } Pix;
static const uint8_t GROUND[4] = {46, 48, 52, 255}, RULE[4] = {90, 94, 100, 255};
#define PI 3.14159274101257324219f
static inline uint8_t byte_of(float x) { return x >= 255.f ? 255 : x > 0.f ? (uint8_t)x : 0; }

// ---- pictures read
/// A square picture of `by` bytes a pixel, the first three its colours.
typedef struct { size_t n, by; Bytes p; } Square;
/// A picture and its smaller copies.
typedef struct { Square of[9]; size_t n; } Mips;
/// Square, with all three colours; false for what is none.
static bool square(Mem *m, const Bytes *file, Square *out) {
    Png p;
    Wrong w;
    if (!file || !png_read(m, file->p, file->n, true, &p, &w) || p.wide != p.high || !p.wide) return false;
    const size_t n = p.wide, by = png_channels(p.kind);
    *out = (Square){n, by, p.px};
    if (by >= 3) { (void)SPAN(p.px, 0, n * n * by); return true; }
    const uint8_t *px = SPAN(p.px, 0, n * n * by);
    *out = (Square){.n = n, .by = 3};
    SIZED(m, out->p, n * n * 3);
    for (size_t i = 0; i < n * n; i++) memset(out->p.p + i * 3, px[i * by], 3);
    return true;
}
typedef struct { const Square *from; uint8_t *to; } Halving;
static inline __attribute__((always_inline)) void halve_by(const Halving *h, size_t by, size_t a, size_t b) {
    const size_t n = h->from->n, half = n / 2;
    for (size_t y = a; y < b; y++) {
        const uint8_t *restrict p = h->from->p.p + y * 2 * n * by, *restrict q = p + n * by;
        uint8_t *restrict to = h->to + y * half * 3;
        for (size_t x = 0; x < half; x++) for (size_t k = 0; k < 3; k++) to[x * 3 + k] = (uint8_t)((p[x * 2 * by + k] + p[(x * 2 + 1) * by + k] + q[x * 2 * by + k] + q[(x * 2 + 1) * by + k] + 2) / 4);
    }
}
static void halve(void *of, size_t a, size_t b) { const Halving *h = of; if (h->from->by == 3) halve_by(h, 3, a, b); else halve_by(h, h->from->by, a, b); }
static Mips mips_read(Mem *m, const Bytes *file, size_t most_, unsigned threads) {
    Mips all = {0};
    if (!square(m, file, &all.of[0])) return all;
    for (all.n = 1; SPOT(all.of, all.n - 1).n > 1 && all.n < 9 && all.n <= most_; all.n++) {
        const Square *was = &SPOT(all.of, all.n - 1);
        Square *next = &SPOT(all.of, all.n);
        *next = (Square){.n = was->n / 2, .by = 3};
        SIZED(m, next->p, next->n * next->n * 3);
        share(next->n, 64, threads, halve, &(Halving){was, next->p.p});
    }
    return all;
}
/// The two places beside each other in a picture that goes on over its sides: never below 0 nor `n`.
static inline void two_places(float at, size_t n, size_t out[2]) {
    if (at >= 0.f && at < 16777216.f && (size_t)at + 1 < n) { out[0] = (size_t)at; out[1] = out[0] + 1; return; }
    for (uint64_t more = 0; more < 2; more++) {
        const int64_t x = (int64_t)((uint64_t)whole((double)at) + more) % (int64_t)n;
        out[more] = (size_t)(x < 0 ? x + (int64_t)n : x);
    }
}
/// Where a place lies among a picture's pixels: the four round it and how near it is to each. The pictures of a set are of one size: it is found once.
typedef struct { size_t n, col[2], row[2]; float fx, fy; } Among;
static V3 mips_at(const Mips *all, V2 uv, size_t level, Among *at) {
    const Square *s = &SPOT(all->of, level < all->n ? level : all->n - 1);
    const size_t n = s->n, by = s->by;
    if (at->n != n) {
        const float x = uv.c[0] * (float)n - 0.5f, y = (1.f - uv.c[1]) * (float)n - 0.5f, i = floorf(x), j = floorf(y);
        *at = (Among){.n = n, .fx = x - i, .fy = y - j};
        two_places(i, n, at->col);
        two_places(j, n, at->row);
    }
    const float fx = at->fx, fy = at->fy;
    const uint8_t *a = SPAN(s->p, (at->row[0] * n + at->col[0]) * by, 3), *b = SPAN(s->p, (at->row[0] * n + at->col[1]) * by, 3);
    const uint8_t *c = SPAN(s->p, (at->row[1] * n + at->col[0]) * by, 3), *d = SPAN(s->p, (at->row[1] * n + at->col[1]) * by, 3);
    V3 out;
    for (int k = 0; k < 3; k++) out.c[k] = (((float)a[k] * (1.f - fx) + (float)b[k] * fx) * (1.f - fy) + ((float)c[k] * (1.f - fx) + (float)d[k] * fx) * fy) / 255.f;
    return out;
}

// ---- two curves quicker
// `pow` is a tenth of a picture. Both curves are read off a table instead, near enough to tell in all but a few cases which number `pow` gives; there
// it is asked. So the bits are its own.
enum { LIGHTS = 512, SEENS = 4096 };
/// `light`: of `paint_light`, its height and its slope at each step; `seen`: of the bent part of `paint_seen`, by the root of what is asked.
typedef struct { double light[LIGHTS + 1][2]; float seen[SEENS + 2]; } Curves;
static void curves_new(Curves *c) {
    for (int i = 0; i <= LIGHTS; i++) { const double u = ((double)i / (double)LIGHTS + 0.055) / 1.055, p = pow(u, 1.4); c->light[i][0] = p * u; c->light[i][1] = p * 2.4 / 1.055 / (double)LIGHTS; }
    for (int i = 0; i < SEENS + 2; i++) { const float t = (float)i / (float)SEENS; c->seen[i] = 1.055f * powf(t * t, 1.f / 2.4f) - 0.055f; }
}
/// `(float)paint_light((double)x)`
static inline float to_light(const Curves *c, float x) {
    if (!(x > 0.04045f && x < 1.f)) return (float)paint_light((double)x);
    const double at = (double)x * (double)LIGHTS;
    const size_t i = (size_t)at;
    const double *a = SPOT(c->light, i), *b = SPOT(c->light, i + 1), t = at - (double)i, rise = b[0] - a[0];
    // A cubic by both ends and both slopes: within 1 part in 2 000 000 000.
    const double y = a[0] + t * (a[1] + t * (3. * rise - 2. * a[1] - b[1] + t * (a[1] + b[1] - 2. * rise)));
    const float low = (float)(y * (1. - 1e-9)), high = (float)(y * (1. + 1e-9));
    return low == high ? low : (float)paint_light((double)x);
}

// ---- the studio
/// The pictures of a set, for all the materials that wear it; `holes`: how much of it is there, where its colour picture says so.
typedef struct { const Maps *of; Mips color, normal, orm, glow, clear; size_t holes_n; Bytes holes; size_t level; } Worn;
LIST(Worn, Worns);
/// One of its materials. `stuff`: what it is beyond its pictures, where that is asked for; `odd`: a ray may go on through it.
typedef struct { const Worn *worn; const ShotStuff *stuff; V3 base; bool odd; } Wearer;
LIST(Wearer, Wearers);
/// A soft light: which way it is, and by the cosine of the angle from that, from where on it is all there, and for the roughest of things past where
/// there is none.
typedef struct { V3 way; float size, power, whole, none; } Soft;
typedef struct {
    const ShotOf *f;
    Wide tree;
    Worns worn;
    Wearers mats;
    Wearer none;                                 // what a face of no material is
    Floats dense;                                // pixels a metre on each face
    const V3 *normal, *tangent;                  // by corner; NULL where the mesh has none, as the next three
    const V2 *uv;
    const float *side;
    const uint32_t *mat;
    ShotShow show;
    const Curves *curves;
    bool cut;                                    // some of it has holes
    float lift, reach;                           // no ray from it to the light goes farther than `reach`
    V3 sun;
    Soft key[3], behind;                         // `behind`: behind the eye, whose way each ray gives
} Stage;
static const V3 KEY = {{-0.46f, -0.62f, 0.64f}};

static inline float smooth(float t) { t = withinf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static Soft soft_of(V3 at, float size, float power) { return (Soft){unit(at), size, power, cosf(size) + 1e-4f, cosf(size + 0.06f + 1.1f) - 1e-4f}; }
static float boxed(V3 d, float rough, const Soft *s) {
    const float at = withinf(dot(d, s->way), -1.f, 1.f), size = s->size, soft = 0.06f + rough * 1.1f, end = size + soft;
    // Most ways are well past its end: a cosine is never less than these four terms of it.
    const float x = end * end, past = rough == 1.f ? s->none : 1.f - x * (0.5f - x * (1.f / 24.f - x * (1.f / 720.f))) - 1e-4f;
    if (at < past) return 0.f;
    const float on = at > s->whole ? 1.f : smooth(1.f - (acosf(at) - size) / soft);
    return s->power * on * (size * size) / (size * size + rough * rough * 0.6f);
}
/// The studio's light from a direction, as a surface so rough sees it: a pale room, a large soft box above on the left, a tall one behind on
/// the right, a wide weak one behind the eye, `own`.
static V3 room(const Stage *s, V3 d, float rough, const Soft *own) {
    static const float LOW[3] = {0.15f, 0.145f, 0.14f}, HIGH[3] = {0.4f, 0.43f, 0.48f};
    float up = smooth((d.c[2] / (0.35f + rough) + 1.f) / 2.f), base[3];
    for (int k = 0; k < 3; k++) base[k] = LOW[k] + (HIGH[k] - LOW[k]) * up;
    float a = boxed(d, rough, &s->key[0]) + boxed(d, rough, &s->key[1]) + boxed(d, rough, &s->key[2]) + boxed(d, rough, own);
    return v3(base[0] + a, base[1] + a * 0.985f, base[2] + a * 0.96f);
}
/// A colour of its own for each number, at one saturation and value, so every one reads on grey.
static V3 palette(uint64_t seed) {
    float h = (float)(seed * 0x9E3779B97F4A7C15u >> 40) / 16777216.f, s = 0.45f, v = 0.85f, i = floorf(h * 6.f), f = h * 6.f - i;
    float p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    switch ((int)i % 6) {
        case 0: return v3(v, t, p);
        case 1: return v3(q, v, p);
        case 2: return v3(p, v, t);
        case 3: return v3(p, q, v);
        case 4: return v3(t, p, v);
        default: return v3(v, p, q);
    }
}
static V3 base_of(const char *name) {
    uint64_t h = 0xcbf29ce484222325u;
    for (; *name; name++) h = (h ^ (uint8_t)*name) * 0x100000001b3u;
    V3 base = palette(h);
    for (int k = 0; k < 3; k++) base.c[k] = (float)paint_light((double)base.c[k] * 0.8);
    return base;
}
static const uint32_t *whole_layer(const Mesh *m, const char *name, uint32_t by) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == OF_U32 && l->by == by && l->data.u32.n == mesh_len(m, by) ? l->data.u32.p : NULL;
}
static const V3 *way_layer(const Mesh *m, const char *name) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == OF_V3 && l->by == BY_CORNER && l->data.v3.n == m->corners.n ? l->data.v3.p : NULL;
}
static const char *not_ours(const ShotOf *f) {
    const char *why = mesh_wrong(f->mesh);
    if (why) return why;
    if (f->mesh->corners.n != faces_of(f->mesh) * 3) return "a mesh that is not of triangles";
    for (size_t t = 0; t < faces_of(f->mesh); t++) if (f->mesh->from.p[t] != t * 3) return "a mesh that is not of triangles";
    return NULL;
}
/// Which of a picture's copies a place is looked up in, whose pixels lie so dense, where one of the view is `px` metres.
static inline size_t level_of(float px, float dense) {
    const float x = mostf(px * dense / 1.4f, 1.f);
    // Mostly the first two: up to the root of two, and up to that of eight.
    return x < 1.4142f ? 0 : x > 1.4143f && x < 2.8284f ? 1 : place((double)roundf(log2f(x)));
}

/// Its pictures and its tree, which are made side by side.
typedef struct { Mem *m; Stage *s; unsigned threads; } Making;
static void make_some(void *of, size_t from, size_t to) {
    const Making *w = of;
    Stage *s = w->s;
    for (size_t i = from; i < to; i++) {
        // The tree last: a picture is one thread's work, and takes longer.
        if (i == s->worn.n * 5) { s->tree = bvh_wide_over(w->m, mesh_tri3s(w->m, s->f->mesh->at, s->f->mesh->corners), w->threads); continue; }
        Worn *o = &AT(s->worn, i / 5);
        // Clay and squares have no colours of it.
        const bool colors = s->show == SHOT_TEXTURED;
        if (i % 5 == 0 && colors) o->color = mips_read(w->m, sheet_pic(o->of, PIC_COLOR), o->level, w->threads);
        if (i % 5 == 1) o->normal = mips_read(w->m, sheet_pic(o->of, PIC_NORMAL), o->level, w->threads);
        if (i % 5 == 2) o->orm = mips_read(w->m, sheet_pic(o->of, PIC_ORM), o->level, w->threads);
        if (i % 5 == 3) { o->glow = mips_read(w->m, sheet_pic(o->of, PIC_GLOW), o->level, w->threads); o->clear = mips_read(w->m, sheet_pic(o->of, PIC_CLEAR), o->level, w->threads); }
        if (i % 5 != 4) continue;
        const Bytes *file = sheet_holes(o->of) ? sheet_pic(o->of, PIC_COLOR) : NULL;
        Png p;
        Wrong why;
        if (!file || !png_read(w->m, file->p, file->n, false, &p, &why) || p.kind != PNG_RGBA || !p.wide || p.wide != p.high) continue;
        // Every fourth byte, whether they are of 8 bits or of 16.
        o->holes_n = p.wide;
        SIZED(w->m, o->holes, p.px.n / 4);
        for (size_t k = 0; k < o->holes.n; k++) o->holes.p[k] = p.px.p[k * 4 + 3];
    }
}
/// `px`: how many metres a pixel is where the view is widest.
static void stage_of(Mem *m, const ShotOf *f, ShotShow show, float px, unsigned threads, Stage *s) {
    const Mesh *mesh = f->mesh;
    size_t cap = 0;
    Curves *curves = mem_grow(m, NULL, &cap, 1, sizeof *curves);
    curves_new(curves);
    *s = (Stage){.f = f, .show = show, .curves = curves, .normal = way_layer(mesh, "normal"), .tangent = way_layer(mesh, "tangent"), .mat = whole_layer(mesh, "mat", BY_FACE), .sun = unit(KEY),
        .key = {soft_of(KEY, 0.42f, 3.4f), soft_of(v3(0.85f, 0.3f, 0.32f), 0.24f, 2.6f), soft_of(v3(0.1f, 0.9f, 0.5f), 0.3f, 0.9f)}, .behind = soft_of(KEY, 0.55f, 0.42f), .none = {.base = base_of("")}};
    const Layer *side = mesh_layer(mesh, "tangent_w"), *uv = mesh_layer(mesh, "uv");
    if (side && side->data.kind == OF_F32 && side->by == BY_CORNER && side->data.f32.n == mesh->corners.n) s->side = side->data.f32.p;
    if (uv && uv->data.kind == OF_V2 && uv->by == BY_CORNER && uv->data.v2.n == mesh->corners.n) s->uv = uv->data.v2.p;
    // Several materials wear one set: it is read once.
    Ids which = {0};
    SIZED(m, which, f->mats.n);
    for (size_t i = 0; i < f->mats.n; i++) {
        const Maps *maps = f->maps ? sheet_of(f->maps, f->mats.p[i]) : NULL;
        size_t k = 0;
        while (k < s->worn.n && s->worn.p[k].of != maps) k++;
        which.p[i] = maps ? (uint32_t)k : UINT32_MAX;
        if (maps && k == s->worn.n) PUSH(m, s->worn, (Worn){.of = maps});
    }
    const size_t faces = faces_of(mesh);
    SIZED(m, s->dense, faces);
    for (size_t t = 0; t < faces; t++) {
        const size_t at = s->mat ? s->mat[t] : 0;
        Worn *worn = at < which.n && which.p[at] != UINT32_MAX ? &AT(s->worn, which.p[at]) : NULL;
        if (!s->uv) s->dense.p[t] = 1000.f;
        else {
            V2 a = s->uv[t * 3], b = s->uv[t * 3 + 1], c = s->uv[t * 3 + 2];
            float flat = fabsf((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0])) / 2.f;
            s->dense.p[t] = sqrtf(flat / mostf(len(face_way(mesh, t)), 1e-12f)) * (worn ? (float)worn->of->size : 1024.f);
        }
        if (worn) { const size_t level = level_of(px, s->dense.p[t]); if (level > worn->level) worn->level = level; }
    }
    share(s->worn.n * 5 + 1, 1, threads, make_some, &(Making){m, s, threads});
    SIZED(m, s->mats, f->mats.n);
    for (size_t i = 0; i < f->mats.n; i++) {
        const ShotStuff *stuff = show == SHOT_TEXTURED && i < f->stuffs.n && f->stuffs.p[i].is ? &f->stuffs.p[i] : NULL;
        const Worn *worn = which.p[i] != UINT32_MAX ? &AT(s->worn, which.p[i]) : NULL;
        s->mats.p[i] = (Wearer){worn, stuff, base_of(f->mats.p[i]), (worn && worn->holes_n) || (stuff && (stuff->sheer > 0. || (float)stuff->glass > 0.f))};
        s->cut |= worn && worn->holes_n;
    }
    Box3 box = {0};
    if (!mesh_box(mesh, &box)) box = (Box3){0};
    const float across = len(sub(box.hi, box.lo));
    s->lift = across * 2e-5f + 1e-5f;
    s->reach = across * 2.f + 1e-3f;
}

static inline V3 blend(const V3 *x, size_t t, const float q[3]) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = x[t * 3].c[k] * q[0] + x[t * 3 + 1].c[k] * q[1] + x[t * 3 + 2].c[k] * q[2];
    return o;
}
static inline float part_of(float x) { float r = fmodf(x, 1.f); return r < 0.f ? r + 1.f : r; }
static inline float to_fifth(float x) { float s = x * x; return x * (s * s); }

enum { PAST = 32, TOGETHER = 16 };
/// Where a ray met it, up to what the light's shadow is asked of: `start`, from where; `nl`: how much it faces the light.
typedef struct { const Wearer *is; V3 p, on, base, lit, eye, n, start; float rough, metal, ao, nv, nl, clear; } Struck;
static inline const Wearer *wearer_of(const Stage *s, size_t t) { const size_t slot = s->mat ? s->mat[t] : 0; return slot < s->mats.n ? &s->mats.p[slot] : &s->none; }
/// Whether a place of its picture is cut away.
static bool cut_away(const Worn *worn, const ShotStuff *stuff, V2 uv) {
    size_t w = worn->holes_n, y = place((double)(part_of(1.f - uv.c[1]) * (float)w)), x = place((double)(part_of(uv.c[0]) * (float)w));
    if (y > w - 1) y = w - 1;
    if (x > w - 1) x = w - 1;
    return (double)AT(worn->holes, y * w + x) < (stuff ? stuff->cut : 0.5) * 255.;
}
/// Where a face lets the light through: a leaf card throws the shadow of its leaf.
static bool lets_light(void *of, const Met *h) {
    const Stage *s = of;
    const size_t t = h->tri;
    const Wearer *is = wearer_of(s, t);
    const Worn *worn = is->worn;
    const ShotStuff *stuff = is->stuff;
    if (!worn || !worn->holes_n) return false;
    V2 uv = {{0.f, 0.f}};
    if (s->uv) for (int k = 0; k < 2; k++) uv.c[k] = s->uv[t * 3].c[k] * (1.f - h->u - h->v) + s->uv[t * 3 + 1].c[k] * h->u + s->uv[t * 3 + 2].c[k] * h->v;
    return cut_away(worn, stuff, uv);
}
/// Whether something lies between a place and the light, of which a ray has met a face already.
static bool in_shade(const Stage *s, V3 from, V3 way) { return !s->cut || !wide_passes(&s->tree, 0, from, way, FLT_MAX, lets_light, (void *)(uintptr_t)s); }
/// `px`: how many metres a pixel is there; `through`: it may have holes. False: there is one.
static bool spot_at(const Stage *s, const Hit *h, V3 from, V3 way, float px, bool through, Struck *o) {
    const Mesh *m = s->f->mesh;
    const size_t t = h->tri;
    V3 p = add(from, mul(way, h->t)), pt[3];
    for (size_t k = 0; k < 3; k++) pt[k] = AT(m->at, AT(m->corners, t * 3 + k));
    V3 a = pt[0], g = cross(sub(pt[1], a), sub(pt[2], a));
    float l = mostf(dot(g, g), 1e-30f), u = dot(cross(sub(p, a), sub(pt[2], a)), g) / l, r_ = dot(cross(sub(pt[1], a), sub(p, a)), g) / l;
    const float q[3] = {1.f - u - r_, u, r_};
    V3 n = s->normal ? blend(s->normal, t, q) : unit(g);
    V2 uv = {{0.f, 0.f}};
    if (s->uv) for (int k = 0; k < 2; k++) uv.c[k] = s->uv[t * 3].c[k] * q[0] + s->uv[t * 3 + 1].c[k] * q[1] + s->uv[t * 3 + 2].c[k] * q[2];
    const Wearer *is = wearer_of(s, t);
    const Worn *worn = is->worn;
    const ShotStuff *stuff = is->stuff;
    V3 base = is->base, lit = {{0.f, 0.f, 0.f}};
    o->on = add(p, mul(way, s->lift));
    float rough = 0.75f, metal = 0.f, ao = 1.f, clear = 1.f;
    if (worn && worn->holes_n && through && cut_away(worn, stuff, uv)) return false;
    if (stuff && !worn) {
        base = v3((float)stuff->color.c[0], (float)stuff->color.c[1], (float)stuff->color.c[2]);
        rough = (float)most(stuff->rough, 0.05);
        metal = (float)stuff->metal;
        // No brighter than keeps its colour.
        const double *e = stuff->glow.c;
        double top = most(most(most(e[0], e[1]), e[2]), 1e-6);
        for (int k = 0; k < 3; k++) lit.c[k] = (float)(e[k] / top * least(top * stuff->power, 1.1));
    }
    if (worn) {
        const size_t level = level_of(px, AT(s->dense, t));
        Among at = {0};
        if (worn->color.n) {
            base = mips_at(&worn->color, uv, level, &at);
            for (int k = 0; k < 3; k++) base.c[k] = to_light(s->curves, base.c[k]);
        }
        if (worn->orm.n) {
            V3 x = mips_at(&worn->orm, uv, level, &at);
            ao = x.c[0];
            rough = mostf(x.c[1], 0.05f);
            metal = x.c[2];
        }
        if (worn->glow.n) {
            V3 x = mips_at(&worn->glow, uv, level, &at);
            for (int k = 0; k < 3; k++) lit.c[k] = to_light(s->curves, x.c[k]) * 2.f;
        }
        if (worn->clear.n) clear = mips_at(&worn->clear, uv, level, &at).c[0];
        if (worn->normal.n && s->tangent && s->side) {
            V3 x = mips_at(&worn->normal, uv, level, &at), tan = blend(s->tangent, t, q), bit = mul(cross(n, tan), s->side[t * 3]);
            for (int k = 0; k < 3; k++) x.c[k] = x.c[k] * 2.f - 1.f;
            n = add(add(mul(tan, x.c[0]), mul(bit, x.c[1])), mul(n, x.c[2]));
        }
    }
    if (s->show == SHOT_CLAY) { base = v3(0.35f, 0.35f, 0.35f); metal = 0.f; }
    if (s->show == SHOT_CHECKER) {
        float k = (worn ? (float)worn->of->size : 1024.f) / 64.f, two = fmodf(floorf(uv.c[0] * k) + floorf(uv.c[1] * k), 2.f);
        if (two < 0.f) two += 2.f;
        // Colour runs across the picture, so pieces can be told from each other.
        base = two > 0.5f ? v3(0.7f * uv.c[0] + 0.1f, 0.35f, 0.7f * uv.c[1] + 0.1f) : v3(0.62f, 0.62f, 0.62f);
        metal = 0.f;
        rough = 0.8f;
    }
    n = unit(n);
    g = unit(g);
    V3 eye = mul(way, -1.f);
    // Seen from behind, as an engine's two-sided material shows it.
    bool behind_it = dot(g, eye) < 0.f;
    if (behind_it && dot(n, eye) < 0.f) n = mul(n, -1.f);
    const float side = behind_it ? -1.f : 1.f;
    // From the round surface the normals tell of, not the flat face: else a face that turns from the light a little before its neighbour would
    // throw its edge on it (Hanika 2021).
    V3 start = p;
    if (s->normal) for (size_t k = 0; k < 3; k++) {
        V3 w = mul(s->normal[t * 3 + k], side);
        start = add(start, mul(w, -leastf(dot(sub(p, pt[k]), w), 0.f) * q[k]));
    }
    o->is = is; o->p = p; o->base = base; o->lit = lit; o->eye = eye; o->n = n; o->rough = rough; o->metal = metal; o->ao = ao; o->clear = clear;
    o->nv = mostf(dot(n, eye), 0.04f);
    o->nl = dot(n, s->sun);
    o->start = add(start, mul(g, side * s->lift));
    return true;
}
/// The light it gives back; `shade`: how much of the key's reaches it. `gleams`: what of the room is seen in it, for glass.
static V3 light_of(const Stage *s, const Struck *o, float shade, V3 *gleams) {
    const V3 n = o->n, eye = o->eye, base = o->base, sun = s->sun;
    const float rough = o->rough, metal = o->metal, ao = o->ao, nv = o->nv, nl = o->nl;
    // Never a mirror that looks into the thing itself.
    V3 r = unit(sub(mul(n, 2.f * dot(n, eye)), eye)), f0;
    for (int k = 0; k < 3; k++) f0.c[k] = 0.04f + (base.c[k] - 0.04f) * metal;
    // How much of the room a rough thing gives back (Karis's fit).
    const float fit[4] = {1.f - rough, rough * -0.0275f + 0.0425f, rough * -0.572f + 1.04f, rough * 0.022f - 0.04f};
    float a004 = leastf(fit[0] * fit[0], exp2f(-9.28f * nv)) * fit[0] + fit[1], sa = -1.04f * a004 + fit[2], sb = 1.04f * a004 + fit[3];
    Soft own_ = s->behind;
    own_.way = unit(add(eye, v3(0.f, 0.f, -0.25f)));
    // A whole metal gives nothing of what falls on it all round.
    V3 spec = room(s, r, rough, &own_), above = metal == 1.f ? v3(0.f, 0.f, 0.f) : room(s, n, 1.f, &own_);
    float seen_ao = withinf(ao + (ao - 1.f) * (1.f - rough) * 0.3f, 0.f, 1.f);
    // The key's own glint (GGX).
    V3 half = unit(add(sun, eye));
    float nh = mostf(dot(n, half), 0.f), rr = rough * rough, a2 = mostf(rr * rr, 2e-4f), under = (nh * nh) * (a2 - 1.f) + 1.f, d = a2 / (PI * (under * under)), lit_ = mostf(nl, 0.f);
    float vis = 0.5f / mostf(mostf(nl, 0.01f) * sqrtf(nv * nv * (1.f - a2) + a2) + nv * sqrtf(lit_ * lit_ * (1.f - a2) + a2), 1e-3f);
    float glint = leastf(d * vis * shade * 1.7f, 12.f), fr = to_fifth(1.f - mostf(dot(eye, half), 0.f));
    static const float SUN[3] = {1.5f, 1.46f, 1.38f};
    V3 own;
    for (int k = 0; k < 3; k++) {
        float diffuse = base.c[k] * (1.f - metal) * (above.c[k] * 0.55f * ao + shade * SUN[k]);
        float shine = spec.c[k] * (f0.c[k] * sa + sb) * seen_ao + glint * (f0.c[k] + (1.f - f0.c[k]) * fr);
        own.c[k] = diffuse + shine + o->lit.c[k];
    }
    *gleams = spec;
    return own;
}
/// The light a ray brings back that has met `h`, one of those that may go on: through a hole, or what is clear. `soft`: which part of the key's
/// face its shadow is asked of; `past`: how many clear or cut away faces it has come through. False where it meets nothing after all.
static bool light_past(const Stage *s, Hit h, V3 from, V3 way, float px, V3 soft, uint32_t past, V3 *out) {
    Struck o;
    while (!spot_at(s, &h, from, way, px, past < PAST, &o)) {
        from = o.on;
        past++;
        if (!wide_ray(&s->tree, from, way, FLT_MAX, &h)) return false;
    }
    Hit any;
    V3 spec;
    const float shade = o.nl > 0.f && !(wide_ray(&s->tree, o.start, soft, FLT_MAX, &any) && in_shade(s, o.start, soft)) ? o.nl : 0.f;
    const V3 own = light_of(s, &o, shade, &spec);
    // Cloth hides more from the side; glass hides its rim, and tints what is behind it.
    const ShotStuff *stuff = o.is->stuff;
    float clear = 0.f, rim = 1.f - o.nv;
    const bool glass = stuff && stuff->sheer <= 0.;
    if (stuff) clear = stuff->sheer > 0. ? powf((float)stuff->sheer, 1.f / mostf(o.nv, 0.1f)) : (float)stuff->glass * (1.f - rim * (rim * rim)) * o.clear;
    *out = own;
    if (clear <= 0.f || past >= PAST) return true;
    // The grey the picture is drawn on, where nothing is behind.
    V3 behind;
    if (!wide_ray(&s->tree, o.on, way, FLT_MAX, &h) || !light_past(s, h, o.on, way, px, soft, past + 1, &behind)) behind = v3(0.028f, 0.03f, 0.034f);
    for (int k = 0; k < 3; k++) out->c[k] = glass ? own.c[k] * (1.f - clear) + spec.c[k] * 0.12f + behind.c[k] * o.base.c[k] * clear : own.c[k] * (1.f - clear) + behind.c[k] * clear;
    return true;
}
/// Straight for what is dark and middling, bent over for what is bright.
static inline float bent(float x) { x = x * 0.92f; return x < 0.6f ? x : 0.6f + 0.4f * (1.f - expf(-(x - 0.6f) / 0.4f)); }
static float film(float x) { return paint_seen(bent(x)); }
/// The same within a millionth.
static inline float film_near(const Curves *c, float x) {
    x = bent(x);
    if (!(x > 0.0031308f && x < 1.f)) return paint_seen(x);
    const float at = sqrtf(x) * (float)SEENS;
    const size_t i = (size_t)at;
    const float a = SPOT(c->seen, i), b = SPOT(c->seen, i + 1);
    return a + (b - a) * (at - (float)i);
}
/// A pixel of the light its four rays bring back. By the nearly right numbers where those are clear of the next byte, by the right ones elsewhere:
/// one pixel in two hundred.
static void pixel(const Curves *c, const V3 *light, const bool *is, uint8_t *to) {
    float hits = 0.f;
    for (int i = 0; i < 4; i++) if (is[i]) hits += 1.f;
    if (!(hits > 0.f)) return;
    for (int k = 0; k < 3; k++) {
        float sum = 0.f;
        for (int i = 0; i < 4; i++) if (is[i]) sum = sum + film_near(c, light[i].c[k]);
        float x = (sum * 255.f + (float)GROUND[k] * (4.f - hits)) / 4.f + 0.5f;
        const float over = x - floorf(x);
        if (!(over > 1e-3f && over < 1.f - 1e-3f)) {
            sum = 0.f;
            for (int i = 0; i < 4; i++) if (is[i]) sum = sum + film(light[i].c[k]);
            x = (sum * 255.f + (float)GROUND[k] * (4.f - hits)) / 4.f + 0.5f;
        }
        to[k] = byte_of(x);
    }
}

// ---- the eye
/// `half`: metres across half the picture, at the middle; `back`: how far back the eye is, 0 for none, every ray the same way; `far`: far
/// enough out to be clear of all of it, and no farther: a long way costs exactness.
typedef struct { V3 right, up, ahead, mid; float half, back, far; } Camera;
typedef struct { float lo[2], hi[2]; } Flat;
static void flat_to(Flat *f, float x, float y) {
    f->lo[0] = leastf(f->lo[0], x); f->hi[0] = mostf(f->hi[0], x);
    f->lo[1] = leastf(f->lo[1], y); f->hi[1] = mostf(f->hi[1], y);
}
static const Flat NOWHERE = {{FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX}};
static float flat_span(const Flat *f) { return mostf(mostf(f->hi[0] - f->lo[0], f->hi[1] - f->lo[1]) / 2.f, 1e-4f); }
static V3 flat_middle(const Camera *c, V3 at, const Flat *f) { return add(at, add(mul(c->right, (f->lo[0] + f->hi[0]) / 2.f), mul(c->up, (f->lo[1] + f->hi[1]) / 2.f))); }
static Camera camera_of(const Mesh *m, ShotViews view, const ShotEye *eye) {
    float turn = view == SHOT_FRONT || view == SHOT_TOP ? 0.f : view == SHOT_SIDE ? 90.f : eye->turn;
    float tilt = view == SHOT_FRONT || view == SHOT_SIDE ? 0.f : view == SHOT_TOP ? 90.f : withinf(eye->tilt, -89.f, 89.f);
    bool deep = view == SHOT_SHEET || view == SHOT_SOLID;
    float st = sinf(turn * PI / 180.f), ct = cosf(turn * PI / 180.f), sl = sinf(tilt * PI / 180.f), cl = cosf(tilt * PI / 180.f);
    Camera c = {.ahead = v3(-st * cl, ct * cl, -sl), .right = v3(ct, st, 0.f)};
    c.up = cross(c.right, c.ahead);
    Box3 box = {0};
    if (!mesh_box(m, &box)) box = (Box3){0};
    V3 at = eye->is_at ? eye->at : mul(add(box.lo, box.hi), 0.5f);
    Flat f = NOWHERE;
    for (size_t i = 0; i < m->at.n; i++) { V3 d = sub(m->at.p[i], at); flat_to(&f, dot(d, c.right), dot(d, c.up)); }
    c.far = len(sub(box.hi, box.lo)) + 1e-3f;
    c.half = flat_span(&f);
    c.back = deep ? mostf(c.half, c.far * 0.35f) * 5.f : 0.f;
    c.mid = flat_middle(&c, at, &f);
    // What is near looks larger: measured again as the eye sees it, twice, which settles it.
    if (deep) for (int k = 0; k < 2; k++) {
        f = NOWHERE;
        for (size_t i = 0; i < m->at.n; i++) {
            V3 d = sub(m->at.p[i], c.mid);
            float by = c.back / mostf(c.back + dot(d, c.ahead), c.back * 0.1f);
            flat_to(&f, dot(d, c.right) * by, dot(d, c.up) * by);
        }
        c.mid = flat_middle(&c, c.mid, &f);
        c.half = flat_span(&f);
    }
    if (eye->is_at) c.mid = eye->at;
    c.half = c.half * 1.06f / mostf(eye->zoom, 0.05f);
    return c;
}
/// Farther than any ray of it goes to what there is.
static float reach_of(const Stage *s, const Camera *c) {
    Box3 b;
    if (!wide_box(&s->tree, &b)) return 1.f;
    const V3 from = sub(c->mid, mul(c->ahead, c->back != 0.f ? c->back : c->far));
    return (len(sub(mul(add(b.lo, b.hi), 0.5f), from)) + len(sub(b.hi, b.lo)) + c->half * 2.f) * 2.f + 1e-3f;
}

/// `reach`: as `reach_of` has it, or 0 where that is no good number and each ray goes by itself.
typedef struct { const Stage *stage; Camera cam; uint32_t cell, side, cx, cy; float px, reach; V3 across, along; uint8_t *rgba; } Rows;
static void rays(const Rows *w, const V3 *from, const V3 *way, size_t n, float reach, BunchHow how, Hit out[TOGETHER]) {
    if (w->reach > 0.f) { wide_near(&w->stage->tree, from, way, n, reach, how, out); return; }
    for (size_t i = 0; i < n; i++) if (!wide_ray(&w->stage->tree, from[i], way[i], FLT_MAX, &out[i])) out[i] = (Hit){FLT_MAX, 0};
}
/// Which way to the light the shadow of a pixel's ray `i` is asked: round its face, and otherwise at each pixel.
static V3 soft_at(const Rows *w, uint32_t x, size_t y, uint32_t i) {
    float in = 0.06711056f * (float)x + 0.00583715f * (float)y;
    in = 52.982918f * (in - truncf(in));
    const float a = (in - truncf(in)) * 6.28318548202514648438f, turn = a + (float)i * 1.57079637050628662109f, s = sinf(turn), c = cosf(turn), r = 0.02f + 0.012f * (float)i;
    return unit(add(w->stage->sun, add(mul(w->across, c * r), mul(w->along, s * r))));
}
static void rows(void *of, size_t from, size_t to) {
    const Rows *w = of;
    static const float SUB[4][2] = {{0.375f, 0.125f}, {0.875f, 0.375f}, {0.625f, 0.875f}, {0.125f, 0.625f}};
    const Camera *cam = &w->cam;
    const Stage *s = w->stage;
    const V3 eye = cam->back != 0.f ? sub(cam->mid, mul(cam->ahead, cam->back)) : cam->mid;
    // Four rays a pixel, four pixels at a time.
    for (size_t y = from; y < to; y++) for (uint32_t left = 0; left < w->cell; left += TOGETHER / 4) {
        const uint32_t pixels = w->cell - left < TOGETHER / 4 ? w->cell - left : TOGETHER / 4;
        V3 start[TOGETHER], way[TOGETHER], light[TOGETHER], dark_at[TOGETHER], dark_way[TOGETHER];
        Hit hit[TOGETHER], dark[TOGETHER];
        bool is[TOGETHER];
        Struck spot[TOGETHER];
        uint32_t whose[TOGETHER];
        size_t darks = 0;
        for (uint32_t i = 0; i < pixels * 4; i++) {
            const uint32_t x = left + i / 4;
            const float *sub_ = SUB[i % 4];
            float px = ((float)x + sub_[0]) / (float)w->cell * 2.f - 1.f, py = 1.f - ((float)y + sub_[1]) / (float)w->cell * 2.f;
            V3 on = add(cam->mid, add(mul(cam->right, px * cam->half), mul(cam->up, py * cam->half)));
            if (cam->back != 0.f) { start[i] = eye; way[i] = unit(sub(on, eye)); } else { start[i] = sub(on, mul(cam->ahead, cam->far)); way[i] = cam->ahead; }
        }
        rays(w, start, way, pixels * 4, w->reach, BUNCH_WHICH, hit);
        for (uint32_t i = 0; i < pixels * 4; i++) {
            is[i] = hit[i].t < FLT_MAX;
            if (!is[i]) continue;
            spot[i].nl = 0.f;
            if (wearer_of(s, hit[i].tri)->odd) { is[i] = light_past(s, hit[i], start[i], way[i], w->px, soft_at(w, left + i / 4, y, i % 4), 0, &light[i]); spot[i].is = NULL; continue; }
            spot_at(s, &hit[i], start[i], way[i], w->px, false, &spot[i]);
            if (!(spot[i].nl > 0.f)) continue;
            dark_at[darks] = spot[i].start;
            dark_way[darks] = soft_at(w, left + i / 4, y, i % 4);
            whose[darks++] = i;
        }
        rays(w, dark_at, dark_way, darks, s->reach, BUNCH_ANY, dark);
        // Where something is in the way no light is left.
        float shade[TOGETHER];
        for (uint32_t i = 0; i < pixels * 4; i++) shade[i] = 0.f;
        for (size_t k = 0; k < darks; k++) if (!(dark[k].t < FLT_MAX && in_shade(s, dark_at[k], dark_way[k]))) SPOT(shade, whose[k]) = SPOT(spot, whose[k]).nl;
        V3 spec;
        for (uint32_t i = 0; i < pixels * 4; i++) if (is[i] && spot[i].is) light[i] = light_of(s, &spot[i], shade[i], &spec);
        for (uint32_t i = 0; i < pixels; i++) pixel(s->curves, light + i * 4, is + i * 4, w->rgba + ((w->cy * w->cell + y) * w->side + w->cx * w->cell + left + i) * 4);
    }
}
static ShotPicture empty(Mem *m, size_t wide, size_t high) {
    ShotPicture p = {.wide = (uint32_t)wide, .high = (uint32_t)high};
    SIZED(m, p.rgba, wide * high * 4);
    for (size_t i = 0; i < wide * high; i++) memcpy(p.rgba.p + i * 4, GROUND, 4);
    return p;
}
static float tidy(float x) { return roundf(x * 1e4f) / 1e4f; }
const char *view_lit(Mem *m, const ShotOf *f, ShotShow show, ShotViews views, uint32_t size, ShotEye eye, unsigned threads, ShotPicture *out) {
    const char *why = not_ours(f);
    if (why) return why;
    if (f->stuffs.n && f->stuffs.n != f->mats.n) return "not one stuff for each material";
    static const char *const NAMES[5] = {"three-quarter", "front", "side", "top", "three-quarter"};
    static const struct { ShotViews of; uint32_t x, y; } FOUR[4] = {{SHOT_FRONT, 0, 0}, {SHOT_SIDE, 1, 0}, {SHOT_TOP, 0, 1}, {SHOT_SOLID, 1, 1}};
    size = size < 64 ? 64 : size > 4096 ? 4096 : size;
    const uint32_t cells = views == SHOT_SHEET ? 2 : 1, cell = size / cells, side = cell * cells;
    Mem own;
    mem_open(&own);
    Rows of[4];
    float widest = 0.f;
    for (uint32_t i = 0; i < cells * cells; i++) {
        const ShotViews view = cells == 2 ? SPOT(FOUR, i).of : views;
        Rows *w = &SPOT(of, i);
        *w = (Rows){.cam = camera_of(f->mesh, view, &eye), .cell = cell, .side = side, .cx = cells == 2 ? SPOT(FOUR, i).x : 0, .cy = cells == 2 ? SPOT(FOUR, i).y : 0, .across = unit(cross(KEY, v3(0.f, 0.f, 1.f)))};
        w->px = w->cam.half * 2.f / (float)cell;
        w->along = cross(unit(KEY), w->across);
        widest = mostf(widest, w->px);
    }
    Stage stage;
    stage_of(&own, f, show, widest, threads, &stage);
    *out = empty(m, side, side);
    for (uint32_t i = 0; i < cells * cells; i++) {
        const ShotViews view = cells == 2 ? SPOT(FOUR, i).of : views;
        Rows *w = &SPOT(of, i);
        w->stage = &stage;
        w->rgba = out->rgba.p;
        w->reach = reach_of(&stage, &w->cam);
        if (!(w->reach < 1e12f && stage.reach < 1e12f)) w->reach = 0.f;
        share(cell, 4, threads, rows, w);
        const bool flat = w->cam.back == 0.f;
        const float wide = flat ? tidy(w->cam.half * 2.f) : 0.f;
        PUSH(m, out->panes, (ShotPane){SPOT(NAMES, view), flat, wide, wide, {w->cx * cell, w->cy * cell, cell, cell}});
    }
    if (cells == 2) for (size_t i = 0; i < side; i++) {
        memcpy(SPAN(out->rgba, (cell * (size_t)side + i) * 4, 4), RULE, 4);
        memcpy(SPAN(out->rgba, (i * side + cell) * 4, 4), RULE, 4);
    }
    mem_close(&own);
    return NULL;
}

// ---- the pictures themselves
LIST(Pix, Pixes);
/// One picture of a set made `size` wide: the mean of what falls in each pixel. Those of one file are read once: `first`.
typedef struct { const Maps *of; ShotShow show; const Bytes *file; size_t first; bool is; Pixes p; const char *name; } Cell;
LIST(Cell, Cells);
typedef struct { const Square *from; size_t size; Pix *to; } Fitting;
static void fit_rows(void *of, size_t a, size_t b) {
    const Fitting *w = of;
    const size_t n = w->from->n, bytes = w->from->by;
    const uint8_t *px = SPAN(w->from->p, 0, n * n * bytes);
    float by = (float)n / (float)w->size;
    for (size_t j = a; j < b; j++) for (size_t i = 0; i < w->size; i++) {
        float x = (float)i * by, y = (float)j * by;
        size_t x0 = place((double)x), y0 = place((double)y), x1 = place((double)ceilf(x + by)), y1 = place((double)ceilf(y + by));
        x1 = x1 < x0 + 1 ? x0 + 1 : x1 > n ? n : x1;
        y1 = y1 < y0 + 1 ? y0 + 1 : y1 > n ? n : y1;
        if (x0 >= n || y0 >= n || x1 > n || y1 > n) give_up("a pixel outside its picture");
        uint32_t s[3] = {0}, all = (uint32_t)((x1 - x0) * (y1 - y0));
        for (size_t v = y0; v < y1; v++) for (size_t u = x0; u < x1; u++) for (size_t k = 0; k < 3; k++) s[k] += px[(v * n + u) * bytes + k];
        for (int k = 0; k < 3; k++) w->to[j * w->size + i].c[k] = (uint8_t)(s[k] / all);
    }
}
typedef struct { Mem *m; Cells *cells; size_t size; unsigned threads; } Fits;
static void fit_some(void *of, size_t from, size_t to) {
    const Fits *w = of;
    for (size_t i = from; i < to; i++) {
        Cell *c = &AT(*w->cells, i);
        if (c->first != i) continue;
        Mem own;
        Square s;
        mem_open(&own);
        c->is = square(&own, c->file, &s);
        if (c->is) { SIZED(w->m, c->p, w->size * w->size); share(w->size, 16, w->threads, fit_rows, &(Fitting){&s, w->size, c->p.p}); }
        mem_close(&own);
    }
}
static void cell_put(Mem *m, Cells *to, const Maps *of, ShotShow show, const char *name) {
    const PicIs kind = show == SHOT_COLOR ? PIC_COLOR : show == SHOT_NORMAL ? PIC_NORMAL : show >= SHOT_ORM && show <= SHOT_METAL ? PIC_ORM : show == SHOT_HEIGHT ? PIC_HEIGHT : show == SHOT_EDGE ? PIC_EDGE : PIC_GLOW;
    Cell c = {.of = of, .show = show, .file = sheet_pic(of, kind), .name = name};
    if (!c.file) return;
    while (c.first < to->n && to->p[c.first].file != c.file) c.first++;
    PUSH(m, *to, c);
}
/// Reads and fits them all, side by side; those that are no pictures are left out.
static Cells cells_fit(Mem *m, Cells all, size_t size, unsigned threads) {
    Cells out = {0};
    share(all.n, 1, threads, fit_some, &(Fits){m, &all, size, threads});
    for (size_t i = 0; i < all.n; i++) {
        Cell c = all.p[i];
        const Cell *read = &AT(all, c.first);
        if (!read->is) continue;
        c.p = read->p;
        if (c.show >= SHOT_AO && c.show <= SHOT_METAL) {
            c.p = (Pixes){0};
            SIZED(m, c.p, read->p.n);
            for (size_t k = 0; k < c.p.n; k++) { const uint8_t v = SPOT(read->p.p[k].c, c.show - SHOT_AO); c.p.p[k] = (Pix){{v, v, v}}; }
        }
        PUSH(m, out, c);
    }
    return out;
}
static ShotPicture sheet_out(Mem *m, const Cells *cells, size_t cell, size_t across) {
    size_t high = (cells->n + across - 1) / across, w = across * cell;
    ShotPicture out = empty(m, w, high * cell);
    for (size_t i = 0; i < cells->n; i++) {
        size_t cx = i % across * cell, cy = i / across * cell;
        const Pix *p = SPAN(cells->p[i].p, 0, cell * cell);
        uint8_t *to = SPAN(out.rgba, 0, out.rgba.n);
        for (size_t y = 0; y < cell; y++) for (size_t x = 0; x < cell; x++) memcpy(to + ((cy + y) * w + cx + x) * 4, across > 1 && (!x || !y) ? RULE : p[y * cell + x].c, 3);
        PUSH(m, out.panes, (ShotPane){.view = cells->p[i].name, .area = {(uint32_t)cx, (uint32_t)cy, (uint32_t)cell, (uint32_t)cell}});
    }
    return out;
}
static size_t root_up(size_t n) { return place((double)ceilf(sqrtf((float)n))); }
static uint32_t held(uint32_t x, uint32_t lo) { return x < lo ? lo : x > 4096 ? 4096 : x; }
/// How large a cell is when so many share a picture.
static size_t cell_of(size_t n, uint32_t size) { size_t c = held(size, 128) / root_up(n); return c < 64 ? 64 : c; }
static const char *joined(Mem *m, const char *a, const char *b, const char *c) {
    size_t cap = 0, n = strlen(a) + strlen(b) + strlen(c) + 1;
    char *t = mem_grow(m, NULL, &cap, n, 1);
    snprintf(t, n, "%s%s%s", a, b, c);
    return t;
}
const char *view_maps(Mem *m, const Maps *maps, ShotShow show, uint32_t size, unsigned threads, ShotPicture *out) {
    static const ShotShow THREE[3] = {SHOT_COLOR, SHOT_NORMAL, SHOT_ORM}, ALL[8] = {SHOT_COLOR, SHOT_NORMAL, SHOT_AO, SHOT_ROUGH, SHOT_METAL, SHOT_HEIGHT, SHOT_EDGE, SHOT_GLOW};
    Cells cells = {0};
    const size_t third = held(size, 192) / 3, one = held(size, 64);
    if (maps->others.n) {
        const bool three = show == SHOT_MAPS;
        const size_t sets = maps->others.n + 1, each = three ? third : cell_of(sets, size);
        for (size_t i = 0; i < sets; i++) for (size_t k = 0; k < (three ? 3 : 1); k++) {
            const Maps *of = i ? &AT(maps->others, i - 1) : maps;
            const ShotShow is = three ? SPOT(THREE, k) : show;
            cell_put(m, &cells, of, is, three ? joined(m, of->material, " ", shot_shows[is]) : of->material);
        }
        cells = cells_fit(m, cells, each, threads);
        if (!cells.n) return joined(m, "no set of it has a ", shot_shows[show], " picture: no layer asks for one");
        *out = sheet_out(m, &cells, each, three ? 3 : root_up(cells.n));
        return NULL;
    }
    if (show == SHOT_MAPS) {
        // The first six there are; one that cannot be read lets the next in.
        for (size_t k = 0; k < 8 && cells.n < 6;) {
            for (; k < 8 && cells.n < 6; k++) cell_put(m, &cells, maps, ALL[k], shot_shows[ALL[k]]);
            const size_t had = cells.n;
            cells = cells_fit(m, cells, third, threads);
            if (cells.n == had) break;
            for (size_t i = 0; i < cells.n; i++) { Cell *c = &cells.p[i]; c->first = 0; while (cells.p[c->first].file != c->file) c->first++; }
        }
        *out = sheet_out(m, &cells, third, 3);
        return NULL;
    }
    cell_put(m, &cells, maps, show, shot_shows[show]);
    cells = cells_fit(m, cells, one, threads);
    if (!cells.n) return joined(m, maps->material, joined(m, " has no ", shot_shows[show], ""), " picture: no layer of it asks for one");
    *out = sheet_out(m, &cells, one, 1);
    return NULL;
}
