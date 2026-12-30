// src/tex/shot.rs in C. The studio: a ray a quarter of a pixel, what it meets shaded by the pictures there, and a ray to the light.
#include <float.h>
#include <stdio.h>
#include "file/png.h"
#include "mesh/bvh.h"
#include "paint/bake.h"
#include "paint/paint.h"
#include "paint/shot.h"

typedef struct { uint8_t c[3]; } Pix;
LIST(Pix, Pixes);
typedef struct { size_t n; Pixes p; } Square;
/// A picture and its smaller copies.
typedef struct { Square of[9]; size_t n; } Mips;
/// The pictures one of a model's materials wears; `holes`: how much of it is there, where its colour picture says so.
typedef struct { bool is; Mips color, normal, orm, glow, clear; size_t holes_n; Bytes holes; float size; } Worn;
LIST(Worn, Worns);
static const uint8_t GROUND[4] = {46, 48, 52, 255}, RULE[4] = {90, 94, 100, 255};
const char *const shot_shows[SHOT_KINDS] = {"textured", "clay", "checker", "uv", "maps", "color", "normal", "orm", "ao", "rough", "metal", "height", "edge", "glow"};

static inline uint8_t byte_of(float x) { return x >= 255.f ? 255 : x > 0.f ? (uint8_t)x : 0; }

// ---- pictures read
/// A square picture's colours, 8 bits each; false for what is none, or not square.
static bool square(Mem *m, const Bytes *file, Square *out) {
    Png p;
    Wrong w;
    if (!file || !png_read(m, file->p, file->n, true, &p, &w) || p.wide != p.high || !p.wide) return false;
    size_t n = p.wide, by = png_channels(p.kind);
    *out = (Square){.n = n};
    SIZED(m, out->p, n * n);
    const uint8_t *px = SPAN(p.px, 0, n * n * by);
    Pix *to = SPAN(out->p, 0, n * n);
    for (size_t i = 0; i < n * n; i++) to[i] = by < 3 ? (Pix){{px[i * by], px[i * by], px[i * by]}} : (Pix){{px[i * by], px[i * by + 1], px[i * by + 2]}};
    return true;
}
typedef struct { size_t n; const Pix *from; Pix *to; } Halving;
static void halve(void *of, size_t a, size_t b) {
    const Halving *h = of;
    size_t half = h->n / 2;
    for (size_t y = a; y < b; y++) for (size_t x = 0; x < half; x++) {
        const Pix *p = h->from + y * 2 * h->n + x * 2, *q = p + h->n;
        for (int k = 0; k < 3; k++) h->to[y * half + x].c[k] = (uint8_t)((p[0].c[k] + p[1].c[k] + q[0].c[k] + q[1].c[k] + 2) / 4);
    }
}
static Mips mips_read(Mem *m, const Bytes *file, unsigned threads) {
    Mips all = {0};
    if (!square(m, file, &all.of[0])) return all;
    for (all.n = 1; SPOT(all.of, all.n - 1).n > 1 && all.n < 9; all.n++) {
        const Square *was = &SPOT(all.of, all.n - 1);
        Square *next = &SPOT(all.of, all.n);
        next->n = was->n / 2;
        SIZED(m, next->p, next->n * next->n);
        Halving h = {was->n, SPAN(was->p, 0, was->n * was->n), next->p.p};
        share(next->n, 64, threads, halve, &h);
    }
    return all;
}
/// A place in a picture that goes on over its sides: never below 0 nor `n`.
static inline size_t round_to(float at, int64_t more, size_t n) {
    int64_t x = (int64_t)((uint64_t)whole((double)at) + (uint64_t)more) % (int64_t)n;
    return (size_t)(x < 0 ? x + (int64_t)n : x);
}
static V3 mips_at(const Mips *all, V2 uv, size_t level) {
    const Square *s = &SPOT(all->of, level < all->n ? level : all->n - 1);
    size_t n = s->n;
    float x = uv.c[0] * (float)n - 0.5f, y = (1.f - uv.c[1]) * (float)n - 0.5f, i = floorf(x), j = floorf(y), fx = x - i, fy = y - j;
    size_t x0 = round_to(i, 0, n), x1 = round_to(i, 1, n), y0 = round_to(j, 0, n) * n, y1 = round_to(j, 1, n) * n;
    const Pix *a = &AT(s->p, y0 + x0), *b = &AT(s->p, y0 + x1), *c = &AT(s->p, y1 + x0), *d = &AT(s->p, y1 + x1);
    V3 out;
    for (int k = 0; k < 3; k++) out.c[k] = (((float)a->c[k] * (1.f - fx) + (float)b->c[k] * fx) * (1.f - fy) + ((float)c->c[k] * (1.f - fx) + (float)d->c[k] * fx) * fy) / 255.f;
    return out;
}

// ---- the studio
typedef struct {
    const ShotOf *f;
    Wide tree;
    Worns worn;                                  // one a material
    Floats dense;                                // pixels a metre on each face
    const V3 *normal, *tangent;                  // by corner; NULL where the mesh has none, as the next three
    const V2 *uv;
    const float *side;
    const uint32_t *mat;
    ShotShow show;
    bool cut;                                    // some of it has holes
    float lift;
} Stage;
static const V3 KEY = {{-0.46f, -0.62f, 0.64f}};
#define PI 3.14159274101257324219f

static inline float smooth(float t) { t = withinf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static float boxed(V3 d, float rough, V3 at, float size, float power) {
    float c = acosf(withinf(dot(d, unit(at)), -1.f, 1.f)), soft = 0.06f + rough * 1.1f;
    return power * smooth(1.f - (c - size) / soft) * (size * size) / (size * size + rough * rough * 0.6f);
}
/// The studio's light from a direction, as a surface so rough sees it: a pale room, a large soft box above on the left, a tall one behind on
/// the right, a wide weak one behind the eye.
static V3 room(V3 d, float rough, V3 eye) {
    static const float LOW[3] = {0.15f, 0.145f, 0.14f}, HIGH[3] = {0.4f, 0.43f, 0.48f};
    float up = smooth((d.c[2] / (0.35f + rough) + 1.f) / 2.f), base[3];
    for (int k = 0; k < 3; k++) base[k] = LOW[k] + (HIGH[k] - LOW[k]) * up;
    float a = boxed(d, rough, KEY, 0.42f, 3.4f) + boxed(d, rough, v3(0.85f, 0.3f, 0.32f), 0.24f, 2.6f) + boxed(d, rough, v3(0.1f, 0.9f, 0.5f), 0.3f, 0.9f)
        + boxed(d, rough, add(eye, v3(0.f, 0.f, -0.25f)), 0.55f, 0.42f);
    return v3(base[0] + a, base[1] + a * 0.985f, base[2] + a * 0.96f);
}
/// src/gltf.rs `palette`: a colour of its own for each number, at one saturation and value, so every one reads on grey.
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
static uint64_t seed_of(const char *s) {
    uint64_t h = 0xcbf29ce484222325u;
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x100000001b3u;
    return h;
}
static const uint32_t *whole_layer(const Mesh *m, const char *name, uint32_t by) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == OF_U32 && l->by == by && l->data.u32.n == mesh_len(m, by) ? l->data.u32.p : NULL;
}
static const V3 *way_layer(const Mesh *m, const char *name) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == OF_V3 && l->by == BY_CORNER && l->data.v3.n == m->corners.n ? l->data.v3.p : NULL;
}
static const V2 *uv_layer(const Mesh *m) {
    const Layer *l = mesh_layer(m, "uv");
    return l && l->data.kind == OF_V2 && l->by == BY_CORNER && l->data.v2.n == m->corners.n ? l->data.v2.p : NULL;
}
static const char *not_ours(const ShotOf *f) {
    const char *why = mesh_wrong(f->mesh);
    if (why) return why;
    if (f->mesh->corners.n != faces_of(f->mesh) * 3) return "a mesh that is not of triangles";
    for (size_t t = 0; t < faces_of(f->mesh); t++) if (f->mesh->from.p[t] != t * 3) return "a mesh that is not of triangles";
    return NULL;
}

static Stage stage_of(Mem *m, const ShotOf *f, ShotShow show, unsigned threads) {
    const Mesh *mesh = f->mesh;
    Stage s = {.f = f, .show = show, .normal = way_layer(mesh, "normal"), .tangent = way_layer(mesh, "tangent"), .uv = uv_layer(mesh), .mat = whole_layer(mesh, "mat", BY_FACE)};
    const Layer *side = mesh_layer(mesh, "tangent_w");
    if (side && side->data.kind == OF_F32 && side->by == BY_CORNER && side->data.f32.n == mesh->corners.n) s.side = side->data.f32.p;
    SIZED(m, s.worn, f->mats.n);
    for (size_t i = 0; i < f->mats.n; i++) {
        Worn *w = &AT(s.worn, i);
        *w = (Worn){0};
        const Maps *maps = f->maps ? sheet_of(f->maps, f->mats.p[i]) : NULL;
        if (!maps) continue;
        w->is = true;
        w->size = (float)maps->size;
        w->color = mips_read(m, sheet_pic(maps, PIC_COLOR), threads);
        w->normal = mips_read(m, sheet_pic(maps, PIC_NORMAL), threads);
        w->orm = mips_read(m, sheet_pic(maps, PIC_ORM), threads);
        w->glow = mips_read(m, sheet_pic(maps, PIC_GLOW), threads);
        w->clear = mips_read(m, sheet_pic(maps, PIC_CLEAR), threads);
        const Bytes *file = sheet_holes(maps) ? sheet_pic(maps, PIC_COLOR) : NULL;
        Png p;
        Wrong why;
        if (file && png_read(m, file->p, file->n, false, &p, &why) && p.kind == PNG_RGBA && p.wide && p.wide == p.high) {
            // Every fourth byte, whether they are of 8 bits or of 16.
            w->holes_n = p.wide;
            SIZED(m, w->holes, p.px.n / 4);
            for (size_t k = 0; k < w->holes.n; k++) w->holes.p[k] = p.px.p[k * 4 + 3];
            s.cut = true;
        }
    }
    size_t faces = faces_of(mesh);
    SIZED(m, s.dense, faces);
    for (size_t t = 0; t < faces; t++) {
        if (!s.uv) { s.dense.p[t] = 1000.f; continue; }
        size_t at = s.mat ? s.mat[t] : 0;
        float size = at < s.worn.n && s.worn.p[at].is ? s.worn.p[at].size : 1024.f;
        V2 a = s.uv[t * 3], b = s.uv[t * 3 + 1], c = s.uv[t * 3 + 2];
        float flat = fabsf((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0])) / 2.f;
        s.dense.p[t] = sqrtf(flat / mostf(len(face_way(mesh, t)), 1e-12f)) * size;
    }
    Box3 box = {0};
    if (!mesh_box(mesh, &box)) box = (Box3){0};
    s.tree = bvh_wide_over(m, mesh_tri3s(m, mesh->at, mesh->corners), threads);
    s.lift = len(sub(box.hi, box.lo)) * 2e-5f + 1e-5f;
    return s;
}

static inline V3 blend(const V3 *x, size_t t, const float q[3]) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = x[t * 3].c[k] * q[0] + x[t * 3 + 1].c[k] * q[1] + x[t * 3 + 2].c[k] * q[2];
    return o;
}
static inline float part_of(float x) { float r = fmodf(x, 1.f); return r < 0.f ? r + 1.f : r; }
static inline float to_fifth(float x) { float s = x * x; return x * (s * s); }

enum { PAST = 32 };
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
    const size_t slot = s->mat ? s->mat[t] : 0;
    const Worn *worn = slot < s->worn.n && s->worn.p[slot].is ? &s->worn.p[slot] : NULL;
    const ShotStuff *stuff = s->show == SHOT_TEXTURED && slot < s->f->stuffs.n && s->f->stuffs.p[slot].is ? &s->f->stuffs.p[slot] : NULL;
    if (!worn || !worn->holes_n) return false;
    V2 uv = {{0.f, 0.f}};
    if (s->uv) for (int k = 0; k < 2; k++) uv.c[k] = s->uv[t * 3].c[k] * (1.f - h->u - h->v) + s->uv[t * 3 + 1].c[k] * h->u + s->uv[t * 3 + 2].c[k] * h->v;
    return cut_away(worn, stuff, uv);
}
/// Whether something lies between a place and the light, of which a ray has met a face already.
static bool in_shade(const Stage *s, V3 from, V3 way) { return !s->cut || !wide_passes(&s->tree, 0, from, way, FLT_MAX, lets_light, (void *)(uintptr_t)s); }
/// The light a ray brings back; false where it meets nothing. `px`: how many metres a pixel is there; `soft`: which part of the key's face its
/// shadow is asked of; `past`: how many clear or cut away faces it has come through.
static bool stage_seen(const Stage *s, V3 from, V3 way, float px, V3 soft, uint32_t past, V3 *out) {
    Hit h;
    if (!wide_ray(&s->tree, from, way, FLT_MAX, &h)) return false;
    const Mesh *m = s->f->mesh;
    size_t t = h.tri;
    V3 p = add(from, mul(way, h.t)), pt[3];
    for (size_t k = 0; k < 3; k++) pt[k] = AT(m->at, AT(m->corners, t * 3 + k));
    V3 a = pt[0], g = cross(sub(pt[1], a), sub(pt[2], a));
    float l = mostf(dot(g, g), 1e-30f), u = dot(cross(sub(p, a), sub(pt[2], a)), g) / l, r_ = dot(cross(sub(pt[1], a), sub(p, a)), g) / l;
    const float q[3] = {1.f - u - r_, u, r_};
    V3 n = s->normal ? blend(s->normal, t, q) : unit(g);
    V2 uv = {{0.f, 0.f}};
    if (s->uv) for (int k = 0; k < 2; k++) uv.c[k] = s->uv[t * 3].c[k] * q[0] + s->uv[t * 3 + 1].c[k] * q[1] + s->uv[t * 3 + 2].c[k] * q[2];
    size_t slot = s->mat ? s->mat[t] : 0;
    const Worn *worn = slot < s->worn.n && s->worn.p[slot].is ? &s->worn.p[slot] : NULL;
    const ShotStuff *stuff = s->show == SHOT_TEXTURED && slot < s->f->stuffs.n && s->f->stuffs.p[slot].is ? &s->f->stuffs.p[slot] : NULL;
    V3 base = palette(seed_of(slot < s->f->mats.n ? s->f->mats.p[slot] : "")), lit = {{0.f, 0.f, 0.f}}, on = add(p, mul(way, s->lift));
    for (int k = 0; k < 3; k++) base.c[k] = (float)paint_light((double)base.c[k] * 0.8);
    float rough = 0.75f, metal = 0.f, ao = 1.f, sees = 1.f;
    if (worn && worn->holes_n && past < PAST && cut_away(worn, stuff, uv)) return stage_seen(s, on, way, px, soft, past + 1, out);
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
        size_t level = place((double)roundf(log2f(mostf(px * AT(s->dense, t) / 1.4f, 1.f))));
        if (worn->color.n) {
            base = mips_at(&worn->color, uv, level);
            for (int k = 0; k < 3; k++) base.c[k] = (float)paint_light((double)base.c[k]);
        }
        if (worn->orm.n) {
            V3 o = mips_at(&worn->orm, uv, level);
            ao = o.c[0];
            rough = mostf(o.c[1], 0.05f);
            metal = o.c[2];
        }
        if (worn->glow.n) {
            V3 o = mips_at(&worn->glow, uv, level);
            for (int k = 0; k < 3; k++) lit.c[k] = (float)paint_light((double)o.c[k]) * 2.f;
        }
        if (worn->clear.n) sees = mips_at(&worn->clear, uv, level).c[0];
        if (worn->normal.n && s->tangent && s->side) {
            V3 x = mips_at(&worn->normal, uv, level), tan = blend(s->tangent, t, q), bit = mul(cross(n, tan), s->side[t * 3]);
            for (int k = 0; k < 3; k++) x.c[k] = x.c[k] * 2.f - 1.f;
            n = add(add(mul(tan, x.c[0]), mul(bit, x.c[1])), mul(n, x.c[2]));
        }
    }
    if (s->show == SHOT_CLAY) { base = v3(0.35f, 0.35f, 0.35f); metal = 0.f; }
    if (s->show == SHOT_CHECKER) {
        float k = (worn ? worn->size : 1024.f) / 64.f, two = fmodf(floorf(uv.c[0] * k) + floorf(uv.c[1] * k), 2.f);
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
    float nv = mostf(dot(n, eye), 0.04f);
    // Never a mirror that looks into the thing itself.
    V3 r = unit(sub(mul(n, 2.f * dot(n, eye)), eye)), f0;
    for (int k = 0; k < 3; k++) f0.c[k] = 0.04f + (base.c[k] - 0.04f) * metal;
    // How much of the room a rough thing gives back (Karis's fit).
    const float fit[4] = {1.f - rough, rough * -0.0275f + 0.0425f, rough * -0.572f + 1.04f, rough * 0.022f - 0.04f};
    float a004 = leastf(fit[0] * fit[0], exp2f(-9.28f * nv)) * fit[0] + fit[1], sa = -1.04f * a004 + fit[2], sb = 1.04f * a004 + fit[3];
    V3 spec = room(r, rough, eye), above = room(n, 1.f, eye), sun = unit(KEY);
    float seen_ao = withinf(ao + (ao - 1.f) * (1.f - rough) * 0.3f, 0.f, 1.f), nl = dot(n, sun), side = behind_it ? -1.f : 1.f;
    // From the round surface the normals tell of, not the flat face: else a face that turns from the light a little before its neighbour would
    // throw its edge on it (Hanika 2021).
    V3 start = p;
    if (s->normal) for (size_t k = 0; k < 3; k++) {
        V3 w = mul(s->normal[t * 3 + k], side);
        start = add(start, mul(w, -leastf(dot(sub(p, pt[k]), w), 0.f) * q[k]));
    }
    Hit any;
    start = add(start, mul(g, side * s->lift));
    float shade = nl > 0.f && !(wide_ray(&s->tree, start, soft, FLT_MAX, &any) && in_shade(s, start, soft)) ? nl : 0.f;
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
        own.c[k] = diffuse + shine + lit.c[k];
    }
    // Cloth hides more from the side; glass hides its rim, and tints what is behind it.
    float clear = 0.f, rim = 1.f - nv;
    bool glass = stuff && stuff->sheer <= 0.;
    if (stuff) clear = stuff->sheer > 0. ? powf((float)stuff->sheer, 1.f / mostf(nv, 0.1f)) : (float)stuff->glass * (1.f - rim * (rim * rim)) * sees;
    *out = own;
    if (clear <= 0.f || past >= PAST) return true;
    // The grey the picture is drawn on, where nothing is behind.
    V3 behind;
    if (!stage_seen(s, on, way, px, soft, past + 1, &behind)) behind = v3(0.028f, 0.03f, 0.034f);
    for (int k = 0; k < 3; k++) out->c[k] = glass ? own.c[k] * (1.f - clear) + spec.c[k] * 0.12f + behind.c[k] * base.c[k] * clear : own.c[k] * (1.f - clear) + behind.c[k] * clear;
    return true;
}
/// Straight for what is dark and middling, bent over for what is bright.
static float film(float x) {
    x = x * 0.92f;
    return paint_seen(x < 0.6f ? x : 0.6f + 0.4f * (1.f - expf(-(x - 0.6f) / 0.4f)));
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

typedef struct { const Stage *stage; Camera cam; uint32_t cell, side, cx, cy; float px; V3 across, along; uint8_t *rgba; } Rows;
static void rows(void *of, size_t from, size_t to) {
    const Rows *w = of;
    static const float SUB[4][2] = {{0.375f, 0.125f}, {0.875f, 0.375f}, {0.625f, 0.875f}, {0.125f, 0.625f}};
    const Camera *cam = &w->cam;
    for (size_t y = from; y < to; y++) for (uint32_t x = 0; x < w->cell; x++) {
        V3 sum = {{0.f, 0.f, 0.f}};
        float hit = 0.f, in = 0.06711056f * (float)x + 0.00583715f * (float)y;
        in = 52.982918f * (in - truncf(in));
        float a = (in - truncf(in)) * 6.28318548202514648438f;
        for (int i = 0; i < 4; i++) {
            float turn = a + (float)i * 1.57079637050628662109f, s = sinf(turn), c = cosf(turn), r = 0.02f + 0.012f * (float)i;
            V3 soft = unit(add(unit(KEY), add(mul(w->across, c * r), mul(w->along, s * r))));
            float px = ((float)x + SUB[i][0]) / (float)w->cell * 2.f - 1.f, py = 1.f - ((float)y + SUB[i][1]) / (float)w->cell * 2.f;
            V3 on = add(cam->mid, add(mul(cam->right, px * cam->half), mul(cam->up, py * cam->half))), start = sub(on, mul(cam->ahead, cam->far)), way = cam->ahead, light;
            if (cam->back != 0.f) { start = sub(cam->mid, mul(cam->ahead, cam->back)); way = unit(sub(on, start)); }
            if (!stage_seen(w->stage, start, way, w->px, soft, 0, &light)) continue;
            sum = add(sum, v3(film(light.c[0]), film(light.c[1]), film(light.c[2])));
            hit += 1.f;
        }
        if (hit > 0.f) {
            uint8_t *d = w->rgba + ((w->cy * w->cell + y) * w->side + w->cx * w->cell + x) * 4;
            for (int k = 0; k < 3; k++) d[k] = byte_of((sum.c[k] * 255.f + (float)GROUND[k] * (4.f - hit)) / 4.f + 0.5f);
        }
    }
}
static ShotPicture empty(Mem *m, size_t wide, size_t high) {
    ShotPicture p = {.wide = (uint32_t)wide, .high = (uint32_t)high};
    SIZED(m, p.rgba, wide * high * 4);
    for (size_t i = 0; i < wide * high; i++) memcpy(p.rgba.p + i * 4, GROUND, 4);
    return p;
}
static float tidy(float x) { return roundf(x * 1e4f) / 1e4f; }
const char *shot_lit(Mem *m, const ShotOf *f, ShotShow show, ShotViews views, uint32_t size, ShotEye eye, unsigned threads, ShotPicture *out) {
    const char *why = not_ours(f);
    if (why) return why;
    if (f->stuffs.n && f->stuffs.n != f->mats.n) return "not one stuff for each material";
    Mem own;
    mem_open(&own);
    Stage stage = stage_of(&own, f, show, threads);
    static const char *const NAMES[5] = {"three-quarter", "front", "side", "top", "three-quarter"};
    static const struct { ShotViews of; uint32_t x, y; } FOUR[4] = {{SHOT_FRONT, 0, 0}, {SHOT_SIDE, 1, 0}, {SHOT_TOP, 0, 1}, {SHOT_SOLID, 1, 1}};
    size = size < 64 ? 64 : size > 4096 ? 4096 : size;
    uint32_t cells = views == SHOT_SHEET ? 2 : 1, cell = size / cells, side = cell * cells;
    *out = empty(m, side, side);
    for (uint32_t i = 0; i < cells * cells; i++) {
        ShotViews view = cells == 2 ? SPOT(FOUR, i).of : views;
        uint32_t cx = SPOT(FOUR, i).x, cy = SPOT(FOUR, i).y;
        Rows w = {.stage = &stage, .cam = camera_of(f->mesh, view, &eye), .cell = cell, .side = side, .cx = cx, .cy = cy, .across = unit(cross(KEY, v3(0.f, 0.f, 1.f))), .rgba = out->rgba.p};
        w.px = w.cam.half * 2.f / (float)cell;
        w.along = cross(unit(KEY), w.across);
        share(cell, 4, threads, rows, &w);
        bool flat = w.cam.back == 0.f;
        float wide = flat ? tidy(w.cam.half * 2.f) : 0.f;
        PUSH(m, out->panes, (ShotPane){SPOT(NAMES, view), flat, wide, wide, {cx * cell, cy * cell, cell, cell}});
    }
    if (cells == 2) for (size_t i = 0; i < side; i++) {
        memcpy(&AT(out->rgba, (cell * (size_t)side + i) * 4), RULE, 4);
        memcpy(&AT(out->rgba, (i * side + cell) * 4), RULE, 4);
    }
    mem_close(&own);
    return NULL;
}

// ---- the pictures themselves
typedef struct { const char *name; Pixes p; } Cell;
LIST(Cell, Cells);
typedef struct { const Square *from; size_t size; Pix *to; } Fitting;
static void fit_rows(void *of, size_t a, size_t b) {
    const Fitting *w = of;
    size_t n = w->from->n;
    float by = (float)n / (float)w->size;
    for (size_t j = a; j < b; j++) for (size_t i = 0; i < w->size; i++) {
        float x = (float)i * by, y = (float)j * by;
        size_t x0 = place((double)x), y0 = place((double)y), x1 = place((double)ceilf(x + by)), y1 = place((double)ceilf(y + by));
        x1 = x1 < x0 + 1 ? x0 + 1 : x1 > n ? n : x1;
        y1 = y1 < y0 + 1 ? y0 + 1 : y1 > n ? n : y1;
        uint32_t s[3] = {0}, all = (uint32_t)((x1 - x0) * (y1 - y0));
        for (size_t v = y0; v < y1; v++) for (size_t u = x0; u < x1; u++) for (int k = 0; k < 3; k++) s[k] += AT(w->from->p, v * n + u).c[k];
        for (int k = 0; k < 3; k++) w->to[j * w->size + i].c[k] = (uint8_t)(s[k] / all);
    }
}
/// One picture of a set, made `size` wide: the mean of what falls in each pixel. False: it has none.
static bool flat_of(Mem *m, const Maps *maps, ShotShow show, size_t size, unsigned threads, Pixes *out) {
    PicIs kind = show == SHOT_COLOR ? PIC_COLOR : show == SHOT_NORMAL ? PIC_NORMAL : show >= SHOT_ORM && show <= SHOT_METAL ? PIC_ORM : show == SHOT_HEIGHT ? PIC_HEIGHT : show == SHOT_EDGE ? PIC_EDGE : PIC_GLOW;
    Mem own;
    mem_open(&own);
    Square s;
    bool is = square(&own, sheet_pic(maps, kind), &s);
    if (is) {
        *out = (Pixes){0};
        SIZED(m, *out, size * size);
        Fitting w = {&s, size, out->p};
        share(size, 16, threads, fit_rows, &w);
        if (show >= SHOT_AO && show <= SHOT_METAL) for (size_t i = 0; i < out->n; i++) { uint8_t v = out->p[i].c[show - SHOT_AO]; out->p[i] = (Pix){{v, v, v}}; }
    }
    mem_close(&own);
    return is;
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
static const Maps *set_at(const Maps *m, size_t i) { return i ? &AT(m->others, i - 1) : m; }

const char *shot_maps(Mem *m, const Maps *maps, ShotShow show, uint32_t size, unsigned threads, ShotPicture *out) {
    static const ShotShow THREE[3] = {SHOT_COLOR, SHOT_NORMAL, SHOT_ORM}, ALL[8] = {SHOT_COLOR, SHOT_NORMAL, SHOT_AO, SHOT_ROUGH, SHOT_METAL, SHOT_HEIGHT, SHOT_EDGE, SHOT_GLOW};
    Cells cells = {0};
    Pixes p;
    size_t third = held(size, 192) / 3;
    if (maps->others.n) {
        bool three = show == SHOT_MAPS;
        size_t sets = maps->others.n + 1, each = three ? third : cell_of(sets, size);
        for (size_t i = 0; i < sets; i++) for (size_t k = 0; k < (three ? 3 : 1); k++) {
            const Maps *of = set_at(maps, i);
            ShotShow one = three ? SPOT(THREE, k) : show;
            if (flat_of(m, of, one, each, threads, &p)) PUSH(m, cells, (Cell){three ? joined(m, of->material, " ", shot_shows[one]) : of->material, p});
        }
        if (!cells.n) return joined(m, "no set of it has a ", shot_shows[show], " picture: no layer asks for one");
        *out = sheet_out(m, &cells, each, three ? 3 : root_up(cells.n));
        return NULL;
    }
    if (show == SHOT_MAPS) {
        for (size_t k = 0; k < 8 && cells.n < 6; k++) if (flat_of(m, maps, ALL[k], third, threads, &p)) PUSH(m, cells, (Cell){shot_shows[ALL[k]], p});
        *out = sheet_out(m, &cells, third, 3);
        return NULL;
    }
    size_t one = held(size, 64);
    if (!flat_of(m, maps, show, one, threads, &p)) return joined(m, maps->material, joined(m, " has no ", shot_shows[show], ""), " picture: no layer of it asks for one");
    PUSH(m, cells, (Cell){shot_shows[show], p});
    *out = sheet_out(m, &cells, one, 1);
    return NULL;
}

// ---- the layout
static uint32_t top_of(uint32_t *r, uint32_t x) { while (r[x] != x) { r[x] = r[r[x]]; x = r[x]; } return x; }
static bool face_on(const ShotOf *f, const uint32_t *slot, const char *of, size_t t) {
    size_t s = slot ? slot[t] : 0;
    return !of || (s < f->mats.n && !strcmp(f->mats.p[s], of));
}
/// One set's layout: pieces in their own colours, their faces' edges, red where two lie on one place.
static Pixes laid(Mem *out_of, const ShotOf *f, const V2 *uv, const char *of, size_t n, unsigned threads) {
    static const Pix RED = {{230, 40, 40}};
    const Mesh *mesh = f->mesh;
    const uint32_t *slot = whole_layer(mesh, "mat", BY_FACE);
    size_t faces = faces_of(mesh), corners = faces * 3, room_ = 16;
    Mem own, *m = &own;
    mem_open(m);
    // Faces that share a place in both the model and the picture are one piece.
    Ids root = {0}, seen = {0};
    SIZED(m, root, faces);
    for (size_t t = 0; t < faces; t++) root.p[t] = (uint32_t)t;
    while (room_ < corners * 2) room_ *= 2;
    SIZED(m, seen, room_);
    FILL(seen, NONE);
    for (size_t c = 0; c < corners; c++) {
        if (!face_on(f, slot, of, c / 3)) continue;
        uint32_t key[3] = {AT(mesh->corners, c), 0, 0};
        memcpy(key + 1, uv[c].c, 8);
        size_t at = (size_t)((((key[0] * 0x9E3779B97F4A7C15u ^ key[1]) * 0x9E3779B97F4A7C15u ^ key[2]) * 0x9E3779B97F4A7C15u) >> 20) & (room_ - 1);
        for (;; at = (at + 1) & (room_ - 1)) {
            uint32_t o = seen.p[at];
            if (o == NONE) { seen.p[at] = (uint32_t)c; break; }
            if (mesh->corners.p[o] != key[0] || memcmp(uv[o].c, key + 1, 8)) continue;
            uint32_t a = top_of(root.p, o / 3), b = top_of(root.p, (uint32_t)(c / 3));
            root.p[a > b ? a : b] = a < b ? a : b;
            break;
        }
    }
    Layout l = {0}, turned = {0};
    SIZED(m, l.uv, corners); SIZED(m, l.piece, faces); SIZED(m, turned.uv, corners); SIZED(m, turned.piece, faces);
    copy(l.uv.p, uv, corners * sizeof *uv);
    for (size_t t = 0; t < faces; t++) l.piece.p[t] = face_on(f, slot, of, t) ? top_of(root.p, (uint32_t)t) : NONE;
    // Drawn again in the other order: a place two faces have shows another face then.
    for (size_t t = 0; t < faces; t++) {
        size_t o = faces - 1 - t;
        for (size_t k = 0; k < 3; k++) turned.uv.p[t * 3 + k] = uv[o * 3 + k];
        turned.piece.p[t] = l.piece.p[o];
    }
    size_t twice;
    Ids one = bake_raster(m, &l, n, 0, threads, &twice), again = bake_raster(m, &turned, n, 0, threads, &twice);
    Pixes p = {0};
    SIZED(out_of, p, n * n);
    for (size_t i = 0; i < n * n; i++) {
        uint32_t a = AT(one, i), b = AT(again, i);
        if (a == NONE) { p.p[i] = (Pix){{30, 31, 34}}; continue; }
        V3 c = palette((uint64_t)AT(l.piece, a) + 3);
        for (int k = 0; k < 3; k++) p.p[i].c[k] = byte_of(c.c[k] * 190.f);
        if (b != NONE && a != faces - 1 - b) p.p[i] = RED;
    }
    for (size_t c = 0; c < corners; c++) {
        if (!face_on(f, slot, of, c / 3)) continue;
        V2 u = uv[c], v = uv[c / 3 * 3 + (c + 1) % 3];
        float a[2] = {u.c[0] * (float)n, (1.f - u.c[1]) * (float)n}, b[2] = {v.c[0] * (float)n, (1.f - v.c[1]) * (float)n};
        float far = mostf(ceilf(mostf(fabsf(b[0] - a[0]), fabsf(b[1] - a[1]))), 1.f);
        // An edge over so many pictures is no edge of one.
        if (far > 67108864.f) continue;
        size_t steps = place((double)far);
        for (size_t i = 0; i <= steps; i++) {
            float s = (float)i / (float)steps;
            size_t x = place((double)(a[0] + (b[0] - a[0]) * s)), y = place((double)(a[1] + (b[1] - a[1]) * s));
            if (x >= n || y >= n) continue;
            Pix *to = &AT(p, y * n + x);
            if (memcmp(to, &RED, 3)) for (int k = 0; k < 3; k++) to->c[k] = (uint8_t)((float)to->c[k] * 0.62f);
        }
    }
    mem_close(m);
    return p;
}
const char *shot_layout(Mem *m, const ShotOf *f, uint32_t size, unsigned threads, ShotPicture *out) {
    const char *why = not_ours(f);
    if (why) return why;
    const V2 *uv = uv_layer(f->mesh);
    if (!uv && faces_of(f->mesh)) return "it has no UVs: nothing lays it out";
    size_t sets = f->maps ? f->maps->others.n + 1 : 1, n = sets > 1 ? cell_of(sets, size) : held(size, 128);
    Cells cells = {0};
    for (size_t i = 0; i < sets; i++) {
        const char *of = f->maps ? set_at(f->maps, i)->material : NULL;
        Pixes p = laid(m, f, uv, of, n, threads);
        PUSH(m, cells, (Cell){sets > 1 ? of : "uv", p});
    }
    *out = sheet_out(m, &cells, n, sets > 1 ? root_up(sets) : 1);
    return NULL;
}

Mesh shot_slab(Mem *m, float w) {
    static const V2 UV[6] = {{{0.f, 0.f}}, {{2.f, 0.f}}, {{2.f, 2.f}}, {{0.f, 0.f}}, {{2.f, 2.f}}, {{0.f, 2.f}}};
    V3 at[4] = {v3(-w, -w, 0.f), v3(w, -w, 0.f), v3(w, w, 0.f), v3(-w, w, 0.f)}, up[6], along[6];
    Tri tris[2] = {{{0, 1, 2}}, {{0, 2, 3}}};
    float side[6];
    V2 uv[6];
    uint32_t mat[2] = {0, 0};
    for (int i = 0; i < 6; i++) { up[i] = v3(0.f, 0.f, 1.f); along[i] = v3(1.f, 0.f, 0.f); side[i] = 1.f; uv[i] = UV[i]; }
    Mesh s = mesh_of_tris(m, (V3s){at, 4, 4}, (Tris){tris, 2, 2});
    mesh_set(m, &s, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = {up, 6, 6}});
    mesh_set(m, &s, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = {uv, 6, 6}});
    mesh_set(m, &s, "tangent", BY_CORNER, &(Data){.kind = OF_V3, .v3 = {along, 6, 6}});
    mesh_set(m, &s, "tangent_w", BY_CORNER, &(Data){.kind = OF_F32, .f32 = {side, 6, 6}});
    mesh_set(m, &s, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = {mat, 2, 2}});
    return s;
}
