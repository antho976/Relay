// The things that are stood for, and what a ray finds on them: read as c/render reads it (trace.c, `point`), and lit by nothing.
#include "far/in.h"
#include <float.h>

AfarScene *afar_scene(Mem *m, const SceneTables *tables, AfarPuts of, unsigned threads) {
    AfarScene *s = NEW(m, AfarScene, {0});
    s->dark = world_even(m, v3(0.f, 0.f, 0.f));
    Moments moments = {0};
    Things things = {0};
    // One that is there many times is held once.
    for (size_t i = 0; i < of.n; i++) {
        const AfarPut *p = &of.p[i];
        s->glow = mostf(s->glow, p->of->glow);
        size_t first = 0;
        while (of.p[first].of != p->of) first++;
        if (first < i) continue;
        Thing t = {.mesh = &p->of->mesh, .mats = p->of->mats, .xf = p->at, .seen = true, .subject = true};
        size_t many = 0;
        for (size_t k = i; k < of.n; k++) many += of.p[k].of == p->of;
        if (many > 1) {
            t.xf = xf_none();
            for (size_t k = i; k < of.n; k++) if (of.p[k].of == p->of) {
                Twin w = {.tint = {{255, 255, 255, 255}}};
                for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) w.xf.m[r][c] = (float)of.p[k].at.m[r][c];
                PUSH(m, t.many, w);
            }
        }
        PUSH(m, things, t);
    }
    PUSH(m, moments, things);
    s->s = scene_new(m, tables, moments, 0.f, (Lamps){0}, &s->dark, (Catch){0}, threads);
    s->box = (Box3){{{FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}};
    for (size_t i = 0; i < of.n; i++) for (size_t k = 0; k < of.p[i].of->mesh.at.n; k++) { const V3 p = xf_point(&of.p[i].at, of.p[i].of->mesh.at.p[k]); s->box.lo = lower(s->box.lo, p); s->box.hi = upper(s->box.hi, p); }
    return s;
}

static inline V3 mixed(const Tri3 *t, const CrowdMet *m) { const float w = 1.f - m->u - m->v; return add(add(mul(t->p[0], w), mul(t->p[1], m->u)), mul(t->p[2], m->v)); }
static inline V2 uv_at(const RenderScene *s, const Face *f, const CrowdMet *m) {
    const float w = 1.f - m->u - m->v;
    const V2 a = scene_nook(s, f, 0)->uv, b = scene_nook(s, f, 1)->uv, c = scene_nook(s, f, 2)->uv;
    return (V2){{a.c[0] * w + b.c[0] * m->u + c.c[0] * m->v, a.c[1] * w + b.c[1] * m->u + c.c[1] * m->v}};
}
static inline float mark(const RenderScene *s, const Face *f, const CrowdMet *m, int k) {
    return ((float)scene_nook(s, f, 0)->color.c[k] * (1.f - m->u - m->v) + (float)scene_nook(s, f, 1)->color.c[k] * m->u + (float)scene_nook(s, f, 2)->color.c[k] * m->v) / 255.f;
}
typedef struct { const RenderScene *s; float wide, luck; } Asking;
static bool there(void *of, const CrowdMet *m) {
    const Asking *w = of;
    const Face *f = &AT(w->s->faces, m->tri);
    const Material *a = &AT(w->s->mats, f->mat);
    if (!f->seen) return false;
    if (a->holes == HOLES_NONE) return true;
    const V2 uv = uv_at(w->s, f, m);
    const float t = a->water && a->water->falls ? a->water->there(a->water->of, uv, v3(mark(w->s, f, m, 0), mark(w->s, f, m, 1), mark(w->s, f, m, 2)), w->wide) : material_there(a, &w->s->tables->linear, uv, a->layered ? mark(w->s, f, m, 3) : 1.f);
    if (t >= 1.f) return true;
    const float x = w->luck + (float)(((m->tri ^ (m->of + 1) * 0x85ebca6bu) * 0x9e3779b9u) >> 8) / 16777216.f;
    return t > x - floorf(x);
}
static bool along_uv(const RenderScene *of, const Face *f, V3 e1, V3 e2, V3 ns, V3 out[2]) {
    const V2 q = scene_nook(of, f, 0)->uv, a = scene_nook(of, f, 1)->uv, b = scene_nook(of, f, 2)->uv;
    const float a0 = a.c[0] - q.c[0], a1 = a.c[1] - q.c[1], b0 = b.c[0] - q.c[0], b1 = b.c[1] - q.c[1], det = a0 * b1 - b0 * a1, s = copysignf(1.f, det);
    if (!(fabsf(det) > 1e-20f)) return false;
    const V3 t = mul(sub(mul(e1, b1), mul(e2, a1)), s);
    out[0] = unit(sub(t, mul(ns, dot(t, ns))));
    out[1] = mul(cross(ns, out[0]), s);
    return true;
}
bool afar_look(const AfarScene *of, V3 o, V3 d, float far, float wide, float luck, AfarMet *out) {
    const RenderScene *s = &of->s;
    CrowdMet m;
    Asking w = {s, wide, luck};
    if (!scene_first(s, o, d, far, .5f, there, &w, &m)) return false;
    const Face *f = &AT(s->faces, m.tri);
    const Material *mat = &AT(s->mats, f->mat);
    const Tri3 t = scene_corners_of(s, &m, .5f), ways = scene_ways_of(s, &m, .5f);
    const V3 e1 = sub(t.p[1], t.p[0]), e2 = sub(t.p[2], t.p[0]), at = add(t.p[0], add(mul(e1, m.u), mul(e2, m.v))), face = unit(cross(e1, e2));
    const float side = dot(face, d) < 0.f ? 1.f : -1.f;
    const V2 uv = uv_at(s, f, &m);
    V3 vertex, stain, ab[2];
    for (int k = 0; k < 3; k++) vertex.c[k] = mark(s, f, &m, k);
    Read r;
    const float seen = .6f * wide / sqrtf(mostf(fabsf(dot(face, d)), .05f));
    material_read(mat, &s->tables->linear, uv, vertex, mat->ior, 0.f, seen, &r);
    V3 color = r.surface.color, ns = f->flat || mat->hair ? face : unit(mixed(&ways, &m)), glow = r.emit;
    float rough = sqrtf(mostf(r.surface.alpha, 0.f)), metal = r.surface.metal;
    if (scene_tint(s, &m, &stain)) color = each_mul(color, stain);
    // From far off a pane is dark, and shines: what is behind it is not seen.
    if (r.surface.glass > 0.f) { color = mul(color, .06f); rough = mostf(rough, .08f); metal = 0.f; }
    if (r.bumped && along_uv(s, f, e1, e2, ns, ab)) ns = unit(add(add(mul(ab[0], r.bump.c[0]), mul(ab[1], r.bump.c[1])), mul(ns, r.bump.c[2])));
    if (mat->water) {
        WaterTop top;
        mat->water->top(mat->water->of, uv, vertex, seen, &top);
        color = lerp(mul(color, .3f), top.color, mat->water->falls ? 1.f : top.white);
        rough = top.rough;
    }
    ns = mul(ns, side);
    if (mat->cover) {
        const Cover *c = mat->cover;
        const bool own = c->follows && along_uv(s, f, e1, e2, ns, ab), land = scene_nook(s, f, 0)->color.c[3] < 140 && scene_nook(s, f, 1)->color.c[3] < 140 && scene_nook(s, f, 2)->color.c[3] < 140;
        const float marks[5] = {vertex.c[0], vertex.c[1], land ? vertex.c[2] : 0.f, land ? leastf(mark(s, f, &m, 3) * 2.f, 1.f) : 0.f, vertex.c[2]};
        Lies l;
        c->lies(c->of, at, ns, marks, wide, false, own ? &uv : NULL, own ? ab : NULL, &l);
        color = l.color; ns = l.ns; rough = l.rough;
    }
    // What a smooth side turns away from the eye is seen all the same.
    const V3 v = mul(d, -1.f);
    const float c = dot(ns, v);
    if (c < .02f) ns = unit(add(ns, mul(v, .02f - c)));
    *out = (AfarMet){.t = m.t, .at = at, .color = color, .n = ns, .glow = glow, .rough = rough, .metal = metal, .leaf = mat->holes != HOLES_NONE};
    return true;
}
float afar_open(const AfarScene *of, V3 at, V3 n, float reach, uint32_t dice, uint32_t rays, float *near) {
    const RenderScene *s = &of->s;
    V3 across[2];
    frame(n, across);
    const V3 from = add(at, mul(n, reach * 2e-3f + 1e-4f));
    const float turn = afar_unit(&dice);
    float open = 0.f, close = 0.f;
    for (uint32_t i = 0; i < rays; i++) {
        float x = turn + (float)i * .61803399f;
        const V3 w = sample_cosine((V2){{((float)i + afar_unit(&dice)) / (float)rays, x - floorf(x)}}), d = add(add(mul(across[0], w.c[0]), mul(across[1], w.c[1])), mul(n, w.c[2]));
        CrowdMet m;
        Asking ask = {s, .02f, afar_unit(&dice)};
        // What is far off darkens it less.
        if (scene_first(s, from, d, reach, .5f, there, &ask, &m)) { const float k = m.t / reach, c = leastf(k * 6.f, 1.f); open += k * k; close += c * c; } else { open += 1.f; close += 1.f; }
    }
    if (near) *near = close / (float)rays;
    return open / (float)rays;
}
