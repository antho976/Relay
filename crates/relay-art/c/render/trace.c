// At each surface a light is aimed for and a way on is chosen, each weighed by the chance the other had of finding the same light. What
// is seen through glass is another matter: a shadow ray goes straight on through it, stained by its colour, rather than bent; what is
// lost is light gathered by a lens (`caustics` finds it, slowly).
//
// The numbers a path draws are drawn in the Rust's order: each draw is a line of its own here, never two in one call's arguments.
#include "render/pool.h"
#include "render/scene.h"

#define ONE_PI .318309886183790671538f
static const V3 UP = {{0.f, 0.f, 1.f}}, NOUGHT = {{0.f, 0.f, 0.f}}, WHOLE = {{1.f, 1.f, 1.f}};
static inline float top_of(V3 c) { return mostf(mostf(c.c[0], c.c[1]), c.c[2]); }
/// No brighter than `top`.
static inline V3 dimmed(V3 l, float top) { float m = top_of(l); return m > top ? mul(l, top / m) : l; }
/// The chance squared over both chances squared.
static inline float weigh(float a, float b) { a = a * a; b = b * b; return a + b > 0.f ? a / (a + b) : 0.f; }
static inline V3 three(float x) { return v3(x, x, x); }
static inline V3 no_more(V3 a, float x) { return v3(leastf(a.c[0], x), leastf(a.c[1], x), leastf(a.c[2], x)); }
static inline V3 faded(V3 keep, V3 absorb, float far) { for (int k = 0; k < 3; k++) keep.c[k] = keep.c[k] * expf(-absorb.c[k] * far); return keep; }
static inline V3 raw_way(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }
static inline float longest(const Tri3 *t) { return mostf(mostf(len(sub(t->p[1], t->p[0])), len(sub(t->p[2], t->p[0]))), len(sub(t->p[2], t->p[1]))); }
static inline V3 blend(const Tri3 *n, const CrowdMet *m) {
    float w = 1.f - m->u - m->v;
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = n->p[0].c[k] * w + n->p[1].c[k] * m->u + n->p[2].c[k] * m->v;
    return o;
}
static inline V2 uv_at(const RenderScene *s, const Face *f, const CrowdMet *m) {
    float w = 1.f - m->u - m->v;
    const float *a = scene_nook(s, f, 0)->uv.c, *b = scene_nook(s, f, 1)->uv.c, *c = scene_nook(s, f, 2)->uv.c;
    return (V2){{a[0] * w + b[0] * m->u + c[0] * m->v, a[1] * w + b[1] * m->u + c[1] * m->v}};
}
/// One channel of what the mesh's colour says at a place.
static inline float mark(const RenderScene *s, const Face *f, const CrowdMet *m, int k) {
    return ((float)scene_nook(s, f, 0)->color.c[k] * (1.f - m->u - m->v) + (float)scene_nook(s, f, 1)->color.c[k] * m->u + (float)scene_nook(s, f, 2)->color.c[k] * m->v) / 255.f;
}
/// What a picture is multiplied by there, one of a crowd having its own colours in its points; or how much of the other colour there is.
static inline V3 dye(const RenderScene *s, const Material *a, const Face *f, const CrowdMet *m) { return a->dyed || a->other.is ? v3(mark(s, f, m, 0), mark(s, f, m, 1), mark(s, f, m, 2)) : WHOLE; }

/// A point moved off its surface, by as little as numbers can tell there (Wächter and Binder 2019).
static V3 off(V3 p, V3 n) {
    V3 o;
    for (int k = 0; k < 3; k++) {
        float by = 256.f * n.c[k];
        uint32_t i = by == by ? (uint32_t)(int32_t)withinf(by, -1e9f, 1e9f) : 0, b;
        memcpy(&b, &p.c[k], 4);
        b += p.c[k] < 0.f ? 0u - i : i;
        memcpy(&o.c[k], &b, 4);
        if (fabsf(p.c[k]) < 1.f / 32.f) o.c[k] = p.c[k] + n.c[k] / 65536.f;
    }
    return o;
}

static void glass_put(Inside *a, uint32_t m) { if (a->n < 4) a->mats[a->n++] = m; }
static void glass_take(Inside *a, uint32_t m) {
    for (uint32_t i = a->n; i-- > 0;) if (a->mats[i] == m) { for (; i + 1 < a->n; i++) a->mats[i] = a->mats[i + 1]; a->n--; return; }
}

/// Clear glass throws back a little of what comes and lets the rest through. Left to chance the little, often a lamp, is a speck; so many
/// borders of glass are gone both ways, the mirrored one this much more often than its share, and counted for as much less.
#define SPLITS 6
#define OFTEN 8.f
/// The chance of a way gone from which on a surface is as good as a mirror to light with a shape.
#define CLEAR 60.f
/// How much of a fire's own image in clear glass is shown.
#define GLANCED .25f
/// How thick a hair is that is painted on a strip, metres.
#define PAINTED 45e-6f

/// A path on its way. `eye`: the eye's own ray, or one that has only gone through clear things since; `past`: it has only gone on through
/// glass, clear or not. `aimed`: lights were last aimed for `from` there, by those `odds`, with the chance `pdf` of the way taken. `apart`:
/// how much paths like this one have parted by, `parting` how much more they do a metre on; `gone`: how far it has come from the eye.
/// `splits`: how often it may still go two ways at clear glass; `glance`: clear glass before the eye threw it back; `veil`: how much the
/// air has let through so far. `combed`: it comes from a strand of hair, past others, `comb` being what each of them leaves of it, as a
/// power. `pin`: the ray from the middle of the lens to what this one is to show, until it has met something.
typedef struct {
    V3 o, d, keep;
    Inside inside;
    bool eye, past, first, told, aimed, through, glance, combed, pinned;
    V3 from;
    float pdf;
    Odds odds;
    float least, apart, parting, gone, veil;
    uint32_t bounced, depth, splits;
    V3 comb, pin[2];
} Way;
static void from_eye(Way *t, V3 o, V3 d) {
    t->o = o; t->d = d; t->keep = WHOLE; t->inside = (Inside){0};
    t->eye = t->past = t->first = true;
    t->told = t->aimed = t->through = t->glance = t->combed = t->pinned = false;
    t->least = t->apart = t->parting = t->gone = 0.f; t->veil = 1.f;
    t->bounced = t->depth = 0; t->splits = SPLITS;
    t->from = t->comb = t->pin[0] = t->pin[1] = NOUGHT; t->pdf = 0.f;
}
static void aimed_from(Way *t, V3 at, const Odds *odds, float pdf) { t->aimed = true; t->from = at; t->odds = *odds; t->pdf = pdf; }

/// A surface met, with all that is needed there. `ng`, `ns`: its flat side and its smooth one, on the side the ray came from; `front`: met
/// from outside. `lift`: where shadows are looked for from: lifted off a coarse mesh's flats to where its smooth side would be. `nv`: the
/// way that smooth side faces, before a picture bends it: light stops where it does, not flat by flat with teeth. The flat one's of what
/// is flat, clear, thin, or met from within; `wide` is nothing for those, and the longest side of the flat of all others. `soft`: how far
/// light wanders under it, in metres; `lens`: the clear of an eye it lies under, or NULL.
typedef struct { V3 at, ng, ns, across[2]; Surface s; V3 emit; bool front; uint32_t mat; V3 lift, nv; float wide, soft; const Material *lens; } Point;
static inline V3 nearby(const Point *p, V3 w) { return v3(dot(w, p->across[0]), dot(w, p->across[1]), dot(w, p->ns)); }
static inline V3 world(const Point *p, V3 w) { return add(add(mul(p->across[0], w.c[0]), mul(p->across[1], w.c[1])), mul(p->ns, w.c[2])); }
static inline V3 start(const Point *p, V3 way) { return off(p->at, dot(way, p->ng) >= 0.f ? p->ng : mul(p->ng, -1.f)); }
/// A white matte place that faces one way.
static Point plain(V3 at, V3 n, V3 lift) { Point p = {.at = at, .ng = n, .ns = n, .s = surface_matte(WHOLE), .front = true, .lift = lift, .nv = n}; frame(n, p.across); return p; }

/// Under water a matte thing is darker: of what it sends up near half is thrown back at it (by 1.336, .478 of it, and .068 on the way in). What is painted under the
/// clear of an eye is painted as it looks through that, so its own colour is what comes out so; else the white under the cornea's rim is a grey band beside the bare one.
/// Of the bare one a tenth less comes back than its colour says: its own shine has that first.
static inline void unwet(V3 *c) { for (int k = 0; k < 3; k++) { const float bare = c->c[k] * .90f; c->c[k] = leastf(bare / (.487f + .478f * bare), .99f); } }
static inline const Material *lens_of(const RenderScene *s, const Inside *in) { const Material *a = in->n ? &AT(s->mats, in->mats[in->n - 1]) : NULL; return a && a->lens ? a : NULL; }

/// The cosine between a way and the way a triangle faces.
static float slant(const RenderScene *s, const CrowdMet *m, V3 d, float when) { Tri3 t = scene_corners_of(s, m, when); return dot(unit(raw_way(&t)), d); }
/// How wide a point of the picture is so many metres on.
static inline float breadth(const RenderScene *s, float on) { return s->pixel[0] + s->pixel[1] * on; }
/// How much of a surface is there: of water that falls, and of a coat's layers, what the mesh's colour says and how much a look covers
/// count too.
static float there_on(const RenderScene *s, const Material *a, const Face *f, const CrowdMet *m, V3 d, float foot, float when) {
    V2 uv = uv_at(s, f, m);
    if (a->water && a->water->falls) return a->water->there(a->water->of, uv, v3(mark(s, f, m, 0), mark(s, f, m, 1), mark(s, f, m, 2)), foot);
    float t = material_there(a, &s->tables->linear, uv, a->layered ? mark(s, f, m, 3) : 1.f);
    return !a->layered && material_slants(a, t) ? material_from(t, slant(s, m, d, when)) : t;
}

static inline bool is_hair(const Material *a) { return a->hair && a->strips.kind != HAIR_NONE; }
typedef struct { const RenderScene *s; V3 d; float when, pick; bool camera, past; } Hit_;
static bool hits(void *of, const CrowdMet *m) {
    const Hit_ *w = of;
    const Face *f = &AT(w->s->faces, m->tri);
    if (w->camera && !f->seen) return false;
    const Material *a = &AT(w->s->mats, f->mat);
    if (a->ink) return w->camera && slant(w->s, m, w->d, w->when) < 0.f;
    if (a->holes == HOLES_NONE) return true;
    bool hair = is_hair(a);
    if (hair && w->past) return false;
    // Its own chance for each face, so two sheets of leaves do not fail together.
    float t = there_on(w->s, a, f, m, w->d, breadth(w->s, m->t), w->when);
    // The eye sees thin cloth and what is behind it: nothing is left to chance.
    if (w->camera && !hair && (a->over > 0.f || material_sheds(a))) return t > 0.f;
    if (t >= 1.f) return true;
    float x = w->pick + (float)(((m->tri ^ (m->of + 1) * 0x85ebca6bu) * 0x9e3779b9u) >> 8) / 16777216.f;
    return t > x - truncf(x);
}
static bool any_on(void *of, const CrowdMet *m) { (void)of; (void)m; return true; }
/// `past`: past all that is hair, whose strips let it by.
static bool hit(const RenderScene *s, V3 o, V3 d, bool camera, bool past, Sampler *r, CrowdMet *out) {
    if (!s->asks) return scene_first(s, o, d, FLT_MAX, r->when, any_on, NULL, out);
    Hit_ w = {s, d, r->when, draw_one(r), camera, past};
    return scene_first(s, o, d, FLT_MAX, r->when, hits, &w, out);
}

typedef struct { const RenderScene *s; V3 d; float when; bool caustics, past, glass; V3 left, in; } Open;
static bool lets_by(void *of, const CrowdMet *m) {
    Open *w = of;
    const Face *f = &AT(w->s->faces, m->tri);
    const Material *a = &AT(w->s->mats, f->mat);
    if ((w->past && is_hair(a)) || a->ink) return true;
    V3 lets = NOUGHT;
    if (a->glass > 0.f && !w->caustics) {
        w->glass |= !material_pane(a);
        float c = slant(w->s, m, w->d, w->when), once = surface_fresnel(c, a->ior);
        if (a->thin) once = 2.f * once / (1.f + once);
        const float clear = a->clear_map.of ? material_clear(a, uv_at(w->s, f, m)) : a->glass;
        V3 color = a->color;
        if (a->color_map.of) { Read r; material_read(a, &w->s->tables->linear, uv_at(w->s, f, m), dye(w->s, a, f, m), 1.5f, 0.f, FLT_MAX, &r); color = r.surface.color; }
        for (int k = 0; k < 3; k++) lets.c[k] = (a->thin ? color.c[k] : sqrtf(color.c[k])) * (1.f - once) * clear;
        if (!a->thin) for (int k = 0; k < 3; k++) w->in.c[k] += a->absorb.c[k] * (c < 0.f ? -m->t : m->t);
    }
    float t = there_on(w->s, a, f, m, w->d, .02f, w->when);
    for (int k = 0; k < 3; k++) w->left.c[k] *= 1.f - t + t * lets.c[k];
    return top_of(w->left) > 1e-4f;
}
static V3 unblocked(const RenderScene *s, V3 o, V3 d, float far, bool caustics, bool past, float when, bool *glass) {
    *glass = false;
    if (s->catch_.is && d.c[2] < 0.f && o.c[2] > s->catch_.z && (o.c[2] - s->catch_.z) / -d.c[2] < far) return NOUGHT;
    if (!s->asks) return scene_clear(s, o, d, far, when) ? WHOLE : NOUGHT;
    Open w = {.s = s, .d = d, .when = when, .caustics = caustics, .past = past, .left = WHOLE};
    bool free = scene_passes(s, o, d, far, when, lets_by, &w);
    *glass = w.glass;
    if (!free) return NOUGHT;
    for (int k = 0; k < 3; k++) w.left.c[k] = w.left.c[k] * expf(-mostf(w.in.c[k], 0.f));
    return w.left;
}
V3 trace_open(const RenderScene *s, V3 o, V3 d, float far, bool caustics, float when, bool *glass) {
    V3 left = unblocked(s, o, d, far, caustics, false, when, glass);
    if (s->hair && top_of(left) > 0.f) left = each_mul(left, s->hair->shade(s->hair->of, o, d, far));
    return s->air && top_of(left) > 0.f ? mul(left, s->air->lets(s->air->of, o, d, far)) : left;
}

/// Which way a picture's u goes along a surface that faces `ns`, and its v; false where the picture has no size there.
static bool along_these(V2 q, V2 a, V2 b, V3 e1, V3 e2, V3 ns, V3 out[2]) {
    float a0 = a.c[0] - q.c[0], a1 = a.c[1] - q.c[1], b0 = b.c[0] - q.c[0], b1 = b.c[1] - q.c[1];
    float det = a0 * b1 - b0 * a1, sign = copysignf(1.f, det);
    if (!(fabsf(det) > 1e-20f)) return false;
    V3 t;
    for (int k = 0; k < 3; k++) t.c[k] = (e1.c[k] * b1 - e2.c[k] * a1) * sign;
    out[0] = unit(sub(t, mul(ns, dot(t, ns))));
    out[1] = mul(cross(ns, out[0]), sign);
    return true;
}
static bool along_uv(const RenderScene *s, const Face *f, V3 e1, V3 e2, V3 ns, V3 out[2]) { return along_these(scene_nook(s, f, 0)->uv, scene_nook(s, f, 1)->uv, scene_nook(s, f, 2)->uv, e1, e2, ns, out); }
/// Where a place is on the second set of its mesh; false where that has none, or no size there. Where the first has no size the second's ways stand for its.
static bool grain_on(const RenderScene *s, const Face *f, const CrowdMet *m, V3 e1, V3 e2, V3 ns, GrainOn *out, V3 ab[2]) {
    V2 q[3];
    V3 to[2];
    for (int k = 0; k < 3; k++) { if (f->nook[k] >= s->seconds.n) return false; q[k] = AT(s->seconds, f->nook[k]); }
    if (!along_these(q[0], q[1], q[2], e1, e2, ns, to)) return false;
    for (int k = 0; k < 2; k++) out->at.c[k] = q[0].c[k] * (1.f - m->u - m->v) + q[1].c[k] * m->u + q[2].c[k] * m->v;
    out->at.c[1] = 1.f - out->at.c[1];             // v goes down, as the tiles have it
    if (!along_uv(s, f, e1, e2, ns, ab)) { ab[0] = to[0]; ab[1] = to[1]; }
    for (int k = 0; k < 2; k++) for (int i = 0; i < 2; i++) out->turn[k][i] = dot(ab[k], to[i]);
    return true;
}
static V3 plane_up(V3 at, V3 p, V3 n) { return sub(at, mul(n, leastf(dot(sub(at, p), n), 0.f))); }

/// `wide`: how many metres across is what is seen of it at once, looked at straight; `whole`: only a cover's colours on the whole matter.
static void point(const RenderScene *s, V3 d, const CrowdMet *m, const Inside *inside, float least, float when, float wide, bool whole, Point *out) {
    const Face *f = &AT(s->faces, m->tri);
    const Material *mat = &AT(s->mats, f->mat);
    Tri3 t = scene_corners_of(s, m, when), normal = scene_ways_of(s, m, when);
    V3 e1 = sub(t.p[1], t.p[0]), e2 = sub(t.p[2], t.p[0]), at = add(t.p[0], add(mul(e1, m->u), mul(e2, m->v))), face = unit(cross(e1, e2)), color, stain;
    // Those of a strip of hair say which way that goes, not which way the strip faces.
    if (mat->hair) normal = (Tri3){{face, face, face}};
    bool front = dot(face, d) < 0.f;
    float side = front ? 1.f : -1.f, ior = mat->ior;
    if (!mat->thin && front) ior = mat->ior / (inside->n ? AT(s->mats, inside->mats[inside->n - 1]).ior : 1.f);
    else if (!mat->thin) { Inside rest = *inside; glass_take(&rest, f->mat); ior = (rest.n ? AT(s->mats, rest.mats[rest.n - 1]).ior : 1.f) / mat->ior; }
    V2 uv = uv_at(s, f, m);
    for (int k = 0; k < 3; k++) color.c[k] = mark(s, f, m, k);
    Read read;
    // Looked at aslant more of it is seen at once, one way; the many rays of a pixel see to half of that.
    GrainOn on;
    V3 ways[2];
    const V3 smooth = f->flat ? face : unit(blend(&normal, m));
    const bool second = mat->grain.second && grain_on(s, f, m, e1, e2, smooth, &on, ways);
    material_read_on(mat, &s->tables->linear, uv, second ? &on : NULL, color, ior, least, .6f * wide / sqrtf(mostf(fabsf(dot(face, d)), .05f)), &read);
    bool tinted = scene_tint(s, m, &stain);
    if (tinted) read.surface.color = each_mul(read.surface.color, stain);
    if (mat->water) {
        const Water *w = mat->water;
        WaterTop top;
        w->top(w->of, uv, color, wide * .6f, &top);
        read.bumped = true; read.bump = unit(v3(top.lean[0], top.lean[1], 1.f));
        // Some of it is white and the rest clear: which, where a ray meets it, is left to where that is.
        uint32_t b[3];
        memcpy(b, at.c, sizeof b);
        float pick = (float)(((b[0] ^ (b[1] << 11 | b[1] >> 21) ^ (b[2] << 19 | b[2] >> 13)) * 0x9e3779b9u) >> 8) / 16777216.f;
        if (w->falls || pick < top.white) { read.surface = surface_matte(top.color); read.surface.over = w->falls ? .5f : 0.f; read.surface.alpha = mostf(top.rough, least); }
    }
    V3 ns = smooth, ab[2];
    if (second) { ab[0] = ways[0]; ab[1] = ways[1]; }
    if (read.bumped && (second || along_uv(s, f, e1, e2, ns, ab))) ns = unit(add(add(mul(ab[0], read.bump.c[0]), mul(ab[1], read.bump.c[1])), mul(ns, read.bump.c[2])));
    V3 ng = mul(face, side);
    ns = mul(ns, side);
    bool round = !f->flat && front && read.surface.glass <= 0.f && read.surface.over <= 0.f;
    float flat = f->flat && !round ? 0.f : longest(&t);
    if (mat->cover) {
        const Cover *c = mat->cover;
        bool own = c->follows && along_uv(s, f, e1, e2, ns, ab);
        // A land with water or paths says so in its B and A; anything else has a full A.
        bool land = scene_nook(s, f, 0)->color.c[3] < 140 && scene_nook(s, f, 1)->color.c[3] < 140 && scene_nook(s, f, 2)->color.c[3] < 140;
        float marks[5] = {color.c[0], color.c[1], land ? color.c[2] : 0.f, land ? leastf(mark(s, f, m, 3) * 2.f, 1.f) : 0.f, color.c[2]};
        Lies l;
        c->lies(c->of, at, ns, marks, wide, whole, own ? &uv : NULL, own ? ab : NULL, &l);
        read.surface.color = tinted ? each_mul(l.color, stain) : l.color; ns = l.ns;
        read.surface.alpha = mostf(l.rough * l.rough, least);
    }
    if (s->glows && s->glows->chars && front && read.surface.glass <= 0.f && !mat->water) {
        const SceneGlows *g = s->glows;
        uint8_t stuff = mat->burns, tile = mat->grain.of ? mat->grain.number(mat->grain.of, (V2){{uv.c[0] * mat->grain.by, (1.f - uv.c[1]) * mat->grain.by}}) : 0;
        if (tile) stuff = g->of_tile(g->of, tile);
        for (size_t i = 0; i < g->chars; i++) {
            Charred c;
            if (!g->on(g->of, i, at, ns, stuff, read.surface.color, sqrtf(read.surface.alpha), read.surface.metal, whole, &c)) continue;
            read.surface.color = c.color; read.surface.metal = c.metal; read.surface.alpha = mostf(c.rough * c.rough, least); ns = c.n;
            read.surface.shine *= c.dull;
            read.emit = add(read.emit, c.glow);
        }
    }
    // Near an edge the smooth side can face away from the eye, which sees it all the same.
    V3 v = mul(d, -1.f), lift = at;
    float c = dot(ns, v);
    if (c < .01f) ns = unit(add(ns, mul(v, .01f - c)));
    if (!f->flat && front) {
        // Hanika 2021: up to the planes of its corners, each as near as the point is to it.
        Tri3 q = {{plane_up(at, t.p[0], normal.p[0]), plane_up(at, t.p[1], normal.p[1]), plane_up(at, t.p[2], normal.p[2])}};
        V3 up = sub(blend(&q, m), at);
        // No further than a round thing's side is from its flat: at a sharp corner it would be in what is beside it.
        lift = add(at, mul(up, leastf(.1f * flat / mostf(len(up), 1e-9f), 1.f)));
    }
    *out = (Point){.at = at, .ng = ng, .ns = ns, .s = read.surface, .emit = read.emit, .front = front, .mat = f->mat, .lift = lift, .nv = round ? smooth : ng, .wide = round ? flat : 0.f, .soft = read.soft, .lens = lens_of(s, inside)};
    if (out->lens && out->s.glass <= 0.f && out->s.metal < .5f) unwet(&out->s.color);
    frame(ns, out->across);
}

bool trace_front(const RenderScene *s, V3 o, V3 d, Sampler *r, V3 *way, float *far) {
    CrowdMet m; HairMet h;
    bool met = hit(s, o, d, true, false, r, &m);
    if (s->hair && s->hair->first(s->hair->of, o, d, 0.f, met ? m.t : FLT_MAX, &h)) {
        HairStrand a;
        s->hair->met(s->hair->of, &h, NULL, add(o, mul(d, h.t)), d, &a);
        *way = a.facing; *far = h.t;
        return true;
    }
    if (!met || !AT(s->faces, m.tri).subject) return false;
    Point p; Inside none = {0};
    point(s, d, &m, &none, 0.f, r->when, breadth(s, m.t), false, &p);
    *way = p.ns; *far = m.t;
    return true;
}
bool trace_nearest(const RenderScene *s, V3 o, V3 d, Sampler *r, float *far) {
    CrowdMet m; HairMet h;
    bool met = hit(s, o, d, true, false, r, &m);
    *far = met ? m.t : FLT_MAX;
    if (s->hair && s->hair->first(s->hair->of, o, d, 0.f, *far, &h)) { *far = h.t; return true; }
    return met;
}

typedef struct { const RenderScene *s; float when; } Now;
static bool lit_now(const void *of, const Lit *t, Tri3 *at, float *less) { const Now *w = of; *at = scene_corners(w->s, t->tri, w->when); return scene_shrunk(w->s, t->tri, at, less); }
/// A light aimed for, where it is at a moment.
bool trace_aim(const RenderScene *s, V3 p, const Odds *odds, float pick, V2 u, float when, LampFound *out) {
    Now w = {s, when};
    return light_find(&s->lights, p, odds, pick, u, s->goes.is ? lit_now : NULL, &w, out);
}
/// How bright what was aimed for is there.
static V3 glows(const RenderScene *s, const LampFound *f) {
    if (f->lamp == LAMP_NONE) return f->aim.glow;
    const Face *a = &AT(s->faces, f->tri);
    const Material *m = &AT(s->mats, a->mat);
    if (!m->emit_map.of && m->holes == HOLES_NONE) return f->aim.glow;
    Read r; CrowdMet at = {0.f, f->at.c[0], f->at.c[1], f->tri, ONCE};
    const V2 uv = uv_at(s, a, &at);
    material_read(m, &s->tables->linear, uv, WHOLE, 1.5f, 0.f, FLT_MAX, &r);
    return mul(r.emit, material_there(m, &s->tables->linear, uv, 1.f));
}
static inline float short_of(float far) { return far == FLT_MAX ? FLT_MAX : far * .9998f; }

// Light that falls through the clear of an eye on what lies under it. It comes in bent, so a straight line from there to a lamp meets the clear skin at a
// wrong place and the iris from a wrong side: with it there was no brighter side across from a lamp, which is what a living eye is known by. The
// way it does come is found by going back and forth: out along a guess, the skin met there, the lamp seen from that place bent in, which is the next guess.
// (Hanika, Droske, Fascione 2015 do as much for any glass by Newton's steps; an eye bends so little that this comes to the same in three or four.)
static bool of_lens(void *of, const CrowdMet *m) { const Hit_ *w = of; return AT(w->s->mats, AT(w->s->faces, m->tri).mat).lens; }
typedef struct { V3 at, way, n, out; float far; } Bent;
typedef enum { BENT_NOWHERE, BENT_BARE, BENT_THERE } BentTo;
/// From `from` to a lamp that is `to` away (or, `endless`, that way), beginning with `b->way`: whether a way leads there, or (BARE) none of the clear lies that way.
static BentTo bent_to(const RenderScene *s, V3 from, V3 to, bool endless, float ior, int steps, float when, Bent *b) {
    Hit_ w = {.s = s, .d = b->way, .when = when};
    bool low = true;
    float rest = 1.f;
    for (int i = 0; i < steps; i++) {
        CrowdMet m;
        if (!scene_first(s, from, b->way, FLT_MAX, when, of_lens, &w, &m)) return i ? BENT_NOWHERE : BENT_BARE;
        const Tri3 ways = scene_ways_of(s, &m, when), t = scene_corners_of(s, &m, when);
        V3 n = AT(s->faces, m.tri).flat ? unit(raw_way(&t)) : unit(blend(&ways, &m));
        if (dot(n, b->way) <= 0.f) return i ? BENT_NOWHERE : BENT_BARE;
        b->at = add(from, mul(b->way, m.t)); b->far = m.t; b->n = n;
        b->out = endless ? to : unit(sub(add(from, to), b->at));
        // In: the part along the skin gets shorter by the glass's number.
        // From behind the skin there nothing comes in: the next guess is as if it came along it, and only the last has to be a way.
        const float c = dot(b->out, n);
        low = c <= .02f;
        const V3 along = mul(sub(b->out, mul(n, c)), 1.f / ior), next = add(along, mul(n, sqrtf(mostf(1.f - dot(along, along), 0.f)))), off_ = sub(next, b->way);
        // Where the skin turns over into the white the guesses jump to and fro: half a step at a time they come to rest.
        b->way = i < 3 ? next : unit(add(next, b->way));
        rest = dot(off_, off_);
        if (rest < 1e-10f) return low ? BENT_NOWHERE : BENT_THERE;
    }
    return (steps < 4 || rest < 1e-6f) && !low ? BENT_THERE : BENT_NOWHERE;
}
/// Between it and the clear skin nothing else may lie.
static bool bare_under(void *of, const CrowdMet *m) { const Hit_ *w = of; const Material *a = &AT(w->s->mats, AT(w->s->faces, m->tri).mat); return a->lens || a->ink; }
/// False: none of it is over the place, and the light comes as to any other.
static bool aimed_bent(const RenderScene *s, const Point *p, V3 v, const LampFound *f, float when, V3 *out) {
    const Material *a = p->lens;
    const bool endless = f->aim.far == FLT_MAX;
    const float far = endless ? 1.f : f->aim.far;
    const V3 from = off(p->at, p->ng), to = mul(f->aim.way, far);
    Bent b = {.way = unit(add(f->aim.way, mul(p->ng, 1.f - leastf(dot(f->aim.way, p->ng), 0.f))))}, more;
    *out = NOUGHT;
    const BentTo is = bent_to(s, from, to, endless, a->ior, 16, when, &b);
    if (is != BENT_THERE) return is == BENT_NOWHERE;
    const V3 l = nearby(p, b.way);
    const float side = dot(b.way, p->nv);
    if (l.c[2] <= 0.f || side <= 0.f) return true;
    float chance;
    V3 answer = mul(surface_answer(&p->s, &s->tables->shine, v, l, NULL, &chance), leastf(2.f * side / l.c[2], 1.f));
    // What an animal's eye sends back goes to where it came from, within a few degrees: seen only by who stands beside the lamp.
    if (p->s.metal > .5f && top_of(a->back) > 0.f) {
        const float wide = .040f, c = withinf(dot(l, v), -1.f, 1.f), away = 2.f * (1.f - c) / (wide * wide);
        if (away < 24.f) answer = add(answer, mul(a->back, expf(-.5f * away) / (2.f * PI_F * wide * wide)));
    }
    if (top_of(answer) <= 0.f) return true;
    Hit_ w = {.s = s, .d = b.way, .when = when};
    if (!scene_passes(s, from, b.way, short_of(b.far), when, bare_under, &w)) return true;
    // How much of the lamp's own spread is left of it inside: two ways beside this one, bent too.
    V3 side_[2], turned[2];
    const float step = .004f;
    frame(f->aim.way, side_);
    for (int k = 0; k < 2; k++) {
        more = b;
        if (bent_to(s, from, mul(unit(add(f->aim.way, mul(side_[k], step))), far), endless, a->ior, 3, when, &more) != BENT_THERE) return true;
        turned[k] = mul(sub(more.way, b.way), 1.f / step);
    }
    const float spread = leastf(len(cross(turned[0], turned[1])), 8.f), lets = (1.f - surface_fresnel(dot(b.way, b.n), a->ior)) * a->glass;
    bool glass;
    const float left = endless ? FLT_MAX : len(sub(add(from, to), b.at));
    const V3 open = trace_open(s, off(b.at, b.n), b.out, short_of(left), false, when, &glass);
    *out = each_mul(each_mul(answer, glows(s, f)), mul(open, spread * lets / f->aim.pdf));
    return true;
}

static V3 aimed_once(const RenderScene *s, const Point *p, V3 v, const Odds *odds, const Rules *rules, Sampler *r) {
    LampFound f;
    float pick = draw_one(r);
    V2 u = draw_two(r);
    if (!trace_aim(s, p->at, odds, pick, u, r->when, &f)) return NOUGHT;
    V3 bent_in;
    if (p->lens && !rules->caustics && aimed_bent(s, p, v, &f, r->when, &bent_in)) return bent_in;
    V3 way = f.aim.way, l = nearby(p, way);
    // Light must be on the side the thing itself is, whatever its picture says.
    float side = dot(way, p->nv), chance;
    if (l.c[2] * side <= 0.f) return NOUGHT;
    // What comes through rough glass comes from so few ways that aiming all but never finds them: that is left to the path that goes on
    // through it.
    if (l.c[2] < 0.f && p->s.over <= 0.f) return NOUGHT;
    V3 answer = surface_answer(&p->s, &s->tables->shine, v, l, s->mats.n ? AT(s->mats, p->mat).table : NULL, &chance);
    if (top_of(answer) <= 0.f) return NOUGHT;
    V3 glow = glows(s, &f);
    // What a picture turns to it goes out with the thing's own last light, not at a line.
    answer = mul(answer, leastf(2.f * side / l.c[2], 1.f));
    // Light that comes in under its flat has it out of the way.
    V3 from = side > 0.f ? off(add(p->lift, mul(p->ng, p->wide * mostf(-dot(way, p->ng), 0.f))), p->ng) : off(p->at, mul(p->ng, -1.f));
    // From where it was lifted to, the lamp is nearer than from the point itself, and in a way a little other: a glowing thing would be in its own light.
    V3 to = way;
    float far = f.aim.far;
    if (far != FLT_MAX) {
        const V3 left = sub(add(p->at, mul(way, far)), from);
        const float is = len(left);
        if (dot(left, way) > 0.f) { far = is; to = mul(left, 1.f / is); }
    }
    bool glass;
    V3 open = trace_open(s, from, to, short_of(far), rules->caustics, r->when, &glass);
    // What a path finds past glass is not counted, so this has no other to share with. Nor does one find a fire while the air is still
    // being worked out.
    bool sole = f.aim.sole || (f.aim.deep > 0.f && !s->glows && (!s->air || !s->air->ready));
    float k = (glass || sole ? 1.f : weigh(f.aim.pdf * (float)odds->aims, f.aim.deep > 0.f ? chance / f.aim.deep : chance)) / f.aim.pdf;
    return each_mul(each_mul(answer, glow), mul(open, k));
}
/// Light aimed for from a point: what of it goes on towards the eye.
static V3 aimed(const RenderScene *s, const Point *p, V3 v, const Odds *odds, const Rules *rules, Sampler *r) {
    V3 all = NOUGHT;
    for (uint32_t i = 0; i < odds->aims; i++) all = add(all, aimed_once(s, p, v, odds, rules, r));
    return odds->aims > 1 ? mul(all, 1.f / (float)odds->aims) : all;
}

/// The light on the shadow floor at `p`, as it is and with nothing on it.
static void shaded(const RenderScene *s, V3 p, Sampler *r, float out[2]) {
    Odds odds;
    bool glass;
    light_odds(&s->lights, p, &UP, &odds);
    out[0] = out[1] = 0.f;
    for (int i = 0; i < 2; i++) {
        LampFound f;
        float pick = draw_one(r);
        V2 u = draw_two(r);
        // What is lit by its own glow is no shadow: only lamps and the world count.
        if (!trace_aim(s, p, &odds, pick, u, r->when, &f) || f.lamp != LAMP_NONE || f.aim.way.c[2] <= 0.f) continue;
        float k = lum(f.aim.glow) * f.aim.way.c[2] / f.aim.pdf;
        out[1] += k;
        out[0] += k * lum(trace_open(s, off(p, UP), f.aim.way, short_of(f.aim.far), false, r->when, &glass));
    }
    const World *w = s->lights.world;
    if (w->even && top_of(w->all) > 0.f) {
        float k = 2.f * lum(w->all) * PI_F;
        V3 way = sample_cosine(draw_two(r));
        out[1] += k;
        out[0] += k * lum(trace_open(s, off(p, UP), way, FLT_MAX, false, r->when, &glass));
    }
}

/// What the eye sees through the first thin cloth on its way, and how much of the cloth it sees.
typedef struct { bool is; float a; PathSeen s; } Past;
static void going(const RenderScene *s, Way *t, PathSeen *out, const Rules *rules, Sampler *r, Mattes *places, Past *past);
/// Follows a path to its end; `t` is used up.
static void go(const RenderScene *s, Way *t, PathSeen *out, const Rules *rules, Sampler *r, Mattes *places) {
    Past past;
    past.is = false;
    going(s, t, out, rules, r, places, &past);
    if (!past.is) return;
    const PathSeen *b = &past.s;
    float a = past.a;
    out->light = add(out->light, b->light); out->air = add(out->air, b->air); out->color = add(out->color, b->color); out->glow = add(out->glow, b->glow);
    out->normal = add(mul(out->normal, a), mul(b->normal, 1.f - a));
    out->dull = out->dull * a + b->dull * (1.f - a);
    out->hair = len(b->hair) > 0.f ? mul(b->hair, 1.f - a) : mul(out->hair, a);
    out->clear += b->clear; out->veil += b->veil; out->shade[0] += b->shade[0]; out->shade[1] += b->shade[1];
}

PathSeen trace_path(const RenderScene *s, V3 o, V3 d, const V3 pin[2], const Rules *rules, Sampler *r) {
    PathSeen out = {0};
    Way t;
    from_eye(&t, o, d);
    if (pin) { t.pinned = true; t.pin[0] = pin[0]; t.pin[1] = pin[1]; }
    go(s, &t, &out, rules, r, NULL);
    return out;
}
void trace_scout(const RenderScene *s, V3 o, V3 d, const Rules *rules, Sampler *r, Mattes *places) {
    PathSeen out = {0};
    Way t;
    from_eye(&t, o, d);
    t.splits = 0;
    go(s, &t, &out, rules, r, places);
}
/// A path that did not come from the eye.
static void from_place(Way *t, V3 o, V3 d) {
    from_eye(t, o, d);
    t->eye = t->past = t->first = false;
    t->told = true; t->least = .25f; t->bounced = 1; t->parting = 1.f; t->splits = 0;
}
float trace_around(const RenderScene *s, V3 p, V3 d, const Odds *odds, const Rules *rules, Sampler *r, V3 *light, bool *front) {
    CrowdMet m;
    bool met = hit(s, p, d, false, false, r, &m);
    *front = true;
    if (met) { Tri3 c = scene_corners_of(s, &m, r->when); *front = dot(raw_way(&c), d) < 0.f; }
    float far = met ? m.t : FLT_MAX;
    if (s->catch_.is && d.c[2] < 0.f && p.c[2] > s->catch_.z) far = leastf(far, (s->catch_.z - p.c[2]) / d.c[2]);
    PathSeen out = {0};
    Way t;
    from_place(&t, p, d);
    aimed_from(&t, p, odds, .25f * ONE_PI);
    go(s, &t, &out, rules, r, NULL);
    *light = dimmed(out.light, rules->clamp);
    return far;
}
/// The light that falls on a matte place, by one path from it: as bright as a white thing looks there.
V3 trace_falls(const RenderScene *s, const Matte *p, const Rules *rules, Sampler *r) {
    Point pt = plain(p->at, p->n, p->lift);
    pt.lens = lens_of(s, &p->inside);
    Odds odds;
    light_odds(&s->lights, p->at, pt.lens ? NULL : &p->n, &odds);
    V3 l = aimed(s, &pt, UP, &odds, rules, r), w = sample_cosine(draw_two(r));
    PathSeen out = {.light = dimmed(l, rules->clamp)};
    Way t;
    from_place(&t, off(p->at, p->n), world(&pt, w));
    t.inside = p->inside;
    aimed_from(&t, p->at, &odds, w.c[2] * ONE_PI);
    go(s, &t, &out, rules, r, NULL);
    return out.light;
}

// ------------------------------------------------------------------ hair
/// A strand of hair met: the light it sends on, and the way the path goes on from it; false when it ends there. Light that has been
/// through others before it is reckoned, unless each is to be met. `on`: it is painted on a strip; or null.
static bool strand(const RenderScene *s, HairMet m, const HairShown *on, Way *t, PathSeen *out, const Rules *rules, Sampler *r) {
    const SceneHair *h = s->hair;
    bool glass;
    for (int turn = 0; turn < (h->exact ? 200 : 1); turn++, on = NULL) {
        V3 at = add(t->o, mul(t->d, m.t));
        HairStrand a;
        h->met(h->of, &m, on, at, t->d, &a);
        if (t->first) { out->subject = 1.f; t->first = false; }
        bool first = !t->told, far_on = t->bounced > 0;
        if (first) { t->told = true; out->color = each_mul(t->keep, a.color); out->normal = a.facing; out->hair = m.way; }
        #define PUT(l) do { V3 l_ = (l); out->light = add(out->light, far_on ? dimmed(l_, rules->clamp) : l_); } while (0)
        if (top_of(a.glow) > 0.f) {
            PUT(each_mul(t->keep, a.glow));
            if (t->eye) {
                out->glow = add(out->glow, each_mul(t->keep, mul(a.glow, 1.f / mostf(top_of(a.glow), 1.f))));
                if (first) out->color = no_more(add(out->color, each_mul(t->keep, no_more(a.glow, 1.f))), 1.f);
            }
        }
        Odds odds;
        light_odds(&s->lights, at, NULL, &odds);
        for (int i = 0; i < (t->eye ? 2 : 1); i++) {
            LampFound f;
            float pick = draw_one(r);
            V2 u = draw_two(r), side = draw_two(r);
            if (!trace_aim(s, at, &odds, pick, u, r->when, &f)) continue;
            V3 way = f.aim.way;
            float far = short_of(f.aim.far);
            V3 answer = h->answer(h->of, &a, way, h->exact ? 0.f : h->many(h->of, at, way, far, side.c[0], m.wide), side.c[1]);
            if (top_of(answer) <= 1e-6f) continue;
            V3 open = unblocked(s, add(at, mul(way, 2.f * m.wide)), way, far, rules->caustics, true, r->when, &glass);
            HairMet other;
            if (h->exact && h->first(h->of, at, way, 2.5f * m.wide, far, &other)) open = NOUGHT;
            if (s->air && top_of(open) > 0.f) open = mul(open, s->air->lets(s->air->of, at, way, far));
            PUT(each_mul(each_mul(t->keep, answer), mul(each_mul(glows(s, &f), open), (t->eye ? .5f : 1.f) / f.aim.pdf)));
        }
        // A world that is the same all round is aimed for by none.
        const World *w = s->lights.world;
        if (w->even && top_of(w->all) > 0.f && !h->exact) {
            V2 u = draw_two(r), side = draw_two(r);
            V3 way = sample_ball(u), answer = h->answer(h->of, &a, way, h->many(h->of, at, way, FLT_MAX, side.c[0], m.wide), side.c[1]);
            V3 open = unblocked(s, add(at, mul(way, 2.f * m.wide)), way, FLT_MAX, rules->caustics, true, r->when, &glass);
            PUT(mul(each_mul(each_mul(t->keep, answer), each_mul(w->all, open)), 4.f * PI_F));
        }
        #undef PUT
        if (t->bounced > 0 && !h->exact) return false;
        float pick = draw_one(r);
        V2 u = draw_two(r);
        float z = draw_one(r);
        V3 way, k;
        h->bounce(h->of, &a, pick, v3(u.c[0], u.c[1], z), &way, &k);
        t->keep = each_mul(t->keep, k);
        t->eye = t->past = t->through = false;
        aimed_from(t, at, &odds, 0.f);
        t->bounced++;
        t->least = mostf(t->least, .25f);
        t->parting = 1.f;
        t->o = add(at, mul(way, 2.5f * m.wide)); t->d = way;
        if (!h->exact) { t->combed = true; t->comb = h->leaves(h->of, &a); return top_of(t->keep) > 1e-3f; }
        float on_ = withinf(top_of(t->keep), .02f, .98f);
        if (turn > 3) { if (draw_one(r) >= on_) return false; t->keep = mul(t->keep, 1.f / on_); }
        CrowdMet q;
        float far = hit(s, t->o, t->d, false, true, r, &q) ? q.t : FLT_MAX;
        if (!h->first(h->of, t->o, t->d, 0.f, far, &m)) return true;
    }
    return false;
}

/// The hair a strip shows where it was met: it goes the way it is painted, round as the strip is, and which part of its width was met no
/// picture is fine enough to say.
static void strip(const RenderScene *s, const CrowdMet *m, uint32_t kind, Sampler *r, HairMet *met, HairShown *shown) {
    const Face *f = &AT(s->faces, m->tri);
    const Material *a = &AT(s->mats, f->mat);
    Tri3 t = scene_corners_of(s, m, r->when), q = scene_ways_of(s, m, r->when);
    V2 uv = uv_at(s, f, m);
    Read read;
    material_read(a, &s->tables->linear, uv, dye(s, a, f, m), 1.5f, 0.f, FLT_MAX, &read);
    V3 down = unit(blend(&q, m)), across = NOUGHT, e = sub(t.p[1], t.p[0]), g = sub(t.p[2], t.p[0]);
    // The way across a triangle's picture, by its own ways.
    const V2 u0 = scene_nook(s, f, 0)->uv, u1 = scene_nook(s, f, 1)->uv, u2 = scene_nook(s, f, 2)->uv;
    float a1 = u1.c[1] - u0.c[1], b1 = u2.c[1] - u0.c[1], det = (u1.c[0] - u0.c[0]) * b1 - (u2.c[0] - u0.c[0]) * a1;
    if (!(fabsf(det) <= 1e-20f)) { float sign = copysignf(1.f, det); for (int k = 0; k < 3; k++) across.c[k] = (e.c[k] * b1 - g.c[k] * a1) * sign; across = unit(across); }
    V3 way = unit(material_runs(a, uv, unit(sub(across, mul(down, dot(across, down)))), down));
    *met = (HairMet){.t = m->t, .h = withinf(draw_one(r) * 2.f - 1.f, -.999f, .999f), .way = way, .wide = PAINTED};
    *shown = (HairShown){kind, read.surface.color, read.emit};
}

// ------------------------------------------------------------------ under a surface
/// Where light that wandered under a surface comes out: the smooth side's way there and the flat's, how wide that flat is, and what is
/// left of the light.
typedef struct { V3 at, n, flat; float wide; V3 keep; } Out;
typedef struct { const RenderScene *s; V3 d; float when; uint32_t mat; } Skin;
static bool skins(void *of, const CrowdMet *m) {
    const Skin *w = of;
    uint32_t k = AT(w->s->faces, m->tri).mat;
    if (k == w->mat) return true;
    if (!(AT(w->s->mats, k).soft > 0.f)) return false;
    Tri3 t = scene_corners_of(w->s, m, w->when);
    return dot(raw_way(&t), w->d) > 0.f;
}
/// The triangles round a place, as far as `need` from it and more. A pixel's next path goes in next to where its last one did: they are looked for once in hundreds of times.
static const Cove *round_about(const RenderScene *s, V3 at, float need) {
    static _Thread_local struct { uint64_t of; float full; Cove is; } last;
    const float off_ = len(sub(at, last.is.mid));
    if (last.of == s->id && (last.is.reach > 0.f ? off_ + need * .6f <= last.is.reach : off_ < last.full)) return &last.is;
    last.of = s->id; last.full = 0.f;
    scene_cove(s, at, need * 2.f, &last.is);
    if (!(last.is.reach > 0.f)) scene_cove(s, at, need, &last.is);
    // Too much lies there: it is not tried again right beside it.
    if (!(last.is.reach > 0.f)) last.full = need * .25f;
    return &last.is;
}
/// Light under a surface: it goes in, is thrown about by what is there, and comes out somewhere near. How far it goes and how much is
/// left are made so that an even light gives back `color` (Kulla and Conty 2017).
static bool wander(const RenderScene *s, const Point *p, V3 color, float soft, Sampler *r, Out *out) {
    float left[3], far[3], keep[3] = {1.f, 1.f, 1.f};
    for (int k = 0; k < 3; k++) {
        float a = withinf(color.c[k], .002f, .995f);
        left[k] = 1.f - expf(-5.09406f * a + 2.61188f * a * a - 4.31805f * a * a * a);
        // Red goes further than blue in skin and wax: each colour as far as it is bright.
        far[k] = soft * (.25f + .75f * a) / (1.9f - a + 3.5f * (a - .8f) * (a - .8f));
    }
    V3 d = world(p, mul(sample_cosine(draw_two(r)), -1.f));
    // By the wall of a crease in its picture some ways in lead out of the skin itself: a walk that began so would be lost.
    float up = dot(d, p->ng);
    if (up > 0.f) d = sub(d, mul(p->ng, 2.f * up));
    V3 o = off(p->at, mul(p->ng, -1.f));
    // How many more sheets of its own it is under than the one it came by.
    uint32_t more = 0;
    const Cove *nook = round_about(s, o, 5.f * mostf(mostf(far[0], far[1]), far[2]));
    for (int step = 0; step < 96; step++) {
        V2 u = draw_two(r);
        // One colour chooses how far; the others are weighed against it.
        float sum = keep[0] + keep[1] + keep[2], pick = draw_one(r) * sum, odds[3], e[3], all = 0.f;
        int k = 2;
        for (int i = 0; i < 3; i++) { if (pick < keep[i]) { k = i; break; } pick -= keep[i]; }
        for (int i = 0; i < 3; i++) odds[i] = keep[i] / sum;
        float t = -logf(mostf(1.f - u.c[0], 1e-7f)) * far[k];
        // Out through its own skin, or from inside through that of another stuff light goes about in: a head and the body it sits on are
        // one flesh, and no line is where they meet.
        CrowdMet h; Skin w = {s, d, r->when, p->mat};
        bool met = scene_first_in(s, nook, o, d, t, r->when, skins, &w, &h);
        float gone = met ? h.t : t;
        for (int i = 0; i < 3; i++) e[i] = expf(-gone / far[i]);
        if (met) {
            for (int i = 0; i < 3; i++) all += odds[i] * e[i];
            for (int i = 0; i < 3; i++) keep[i] = keep[i] * e[i] / mostf(all, 1e-9f);
            Tri3 c = scene_corners_of(s, &h, r->when);
            V3 face = raw_way(&c), at = add(c.p[0], add(mul(sub(c.p[1], c.p[0]), h.u), mul(sub(c.p[2], c.p[0]), h.v))), flat = unit(face);
            const Face *f = &AT(s->faces, h.tri);
            // A bent arm's skin lies within itself: in through a second sheet, and out through it again, is not out of the arm.
            bool goes = (dot(face, d) > 0.f) == p->front;
            if (f->mat == p->mat && (!goes || more > 0)) {
                more = goes ? more - 1 : more + 1;
                o = off(at, dot(flat, d) < 0.f ? mul(flat, -1.f) : flat);
                continue;
            }
            if (f->mat != p->mat) {
                // It has the color of where it comes out.
                const Material *m = &AT(s->mats, f->mat);
                V3 own = m->color;
                if (m->color_map.of) { Read a; material_read(m, &s->tables->linear, uv_at(s, f, &h), WHOLE, 1.5f, 0.f, FLT_MAX, &a); own = a.surface.color; }
                for (int i = 0; i < 3; i++) keep[i] = keep[i] * leastf(own.c[i] / withinf(color.c[i], .002f, .995f), 8.f);
            }
            Tri3 normal = scene_ways_of(s, &h, r->when);
            V3 n = unit(blend(&normal, &h));
            // Out is the way it goes through the face, whatever its smooth side leans to: a bent elbow's leans far.
            if ((dot(face, d) < 0.f) != (dot(face, n) < 0.f)) n = mul(n, -1.f);
            *out = (Out){at, n, dot(flat, d) < 0.f ? mul(flat, -1.f) : flat, longest(&c), v3(keep[0], keep[1], keep[2])};
            return true;
        }
        for (int i = 0; i < 3; i++) all += odds[i] * e[i] / far[i];
        for (int i = 0; i < 3; i++) keep[i] = keep[i] * left[i] * e[i] / far[i] / mostf(all, 1e-9f);
        if (step > 8) {
            float on = withinf(mostf(mostf(keep[0], keep[1]), keep[2]), .05f, 1.f);
            if (draw_one(r) >= on) return false;
            for (int i = 0; i < 3; i++) keep[i] = keep[i] * (1.f / on);
        }
        o = add(o, mul(d, t));
        d = sample_ball(draw_two(r));
    }
    return false;
}
/// Sends a path on under a soft surface, from where it comes out again; false when it does not. `matte`: what its matte part gives back.
static bool under(const RenderScene *s, Way *t, const Point *p, V3 matte, PathSeen *out, const Rules *rules, Sampler *r) {
    Out q;
    if (!wander(s, p, p->s.color, p->soft, r, &q)) return false;
    // The lines of a face and a palm are in its picture: near where it went in it comes out leaning as they do there. What went under does
    // not come out square to the wall of a crease: less of a steep lean than of a slight one.
    V3 lean = sub(p->ns, p->nv), leant = unit(add(q.n, mul(lean, expf(-len(sub(q.at, p->at)) / p->soft) / (1.f + len(lean))))), n = dot(leant, q.n) > .1f ? leant : q.n;
    // Its colour is in what it gives back; what comes out has it from the way it went.
    for (int i = 0; i < 3; i++) t->keep.c[i] = t->keep.c[i] * matte.c[i] / mostf(p->s.color.c[i], 1e-4f) * q.keep.c[i];
    t->past = false;
    // It starts off the face it came out of, by that one's own way: by a smooth side that leans it would start under it.
    Point pt = plain(q.at, n, q.at);
    pt.ng = q.flat; pt.mat = p->mat; pt.wide = q.wide;
    Odds odds;
    light_odds(&s->lights, q.at, &n, &odds);
    out->light = add(out->light, each_mul(t->keep, aimed(s, &pt, UP, &odds, rules, r)));
    V3 w = sample_cosine(draw_two(r)), way = world(&pt, w);
    float lies = dot(way, q.flat);
    t->o = off(q.at, q.flat); t->d = lies > 0.f ? way : sub(way, mul(q.flat, 2.f * lies));
    // What smooth sides send into the flat finds lights by aiming alone, as in `sent`.
    aimed_from(t, q.at, &odds, lies > 0.f ? w.c[2] * ONE_PI : 1e-6f);
    t->eye = t->through = false; t->least = .25f; t->bounced++; t->parting = 1.f;
    return true;
}

// ------------------------------------------------------------------ on its way
/// Adds what the light with a shape on a path's way gives it; how much of what is behind that lets through.
typedef struct { const SceneAir *a; V3 o, d; } Dim;
static float dims(const void *of, float x) { const Dim *w = of; return w->a->lets(w->a->of, w->o, w->d, x); }
static __attribute__((noinline)) float glowing(const RenderScene *s, Way *t, float far, PathSeen *out, const Rules *rules, float when) {
    const SceneGlows *g = s->glows;
    Dim w = {s->air, t->o, t->d};
    float (*dim)(const void *, float) = s->air ? dims : NULL, lets = 1.f;
    bool pinned = t->pinned;
    V3 l = NOUGHT;
    t->pinned = false;
    if (!t->aimed) l = g->along(g->of, t->o, t->d, far, when, pinned ? t->pin : NULL, dim, &w, &lets);
    else if (t->through) { if (rules->caustics) l = g->along(g->of, t->o, t->d, far, when, NULL, dim, &w, &lets); }
    // What is all but a mirror shows it as it is; the rest, as much of it as was not aimed for.
    else if (t->pdf > CLEAR) {
        V3 coarse = g->share(g->of, t->o, t->d, far, t->odds.of, t->pdf, NULL, NULL);
        if (NOT_ALIKE(coarse)) l = g->along(g->of, t->o, t->d, far, when, NULL, dim, &w, &lets);
    } else l = g->share(g->of, t->o, t->d, far, t->odds.of, t->pdf, dim, &w);
    l = mul(each_mul(t->keep, l), t->glance && !t->aimed ? GLANCED : 1.f);
    if (t->eye) out->air = add(out->air, l);
    else out->light = add(out->light, t->bounced > 1 || (t->bounced == 1 && t->through) ? dimmed(l, rules->clamp) : l);
    return lets;
}

/// The light others found to fall on a matte place, when the pool has it and this path is not so near that a patch of it would show;
/// tells of the place where places are asked for.
static bool known(const RenderScene *s, const Point *p, const Way *t, Sampler *r, Mattes *places, V3 *out) {
    if (!s->pool || t->apart < pool_wide(s->pool, p->at) * 1.5f) return false;
    if (places && places->n < 4) places->p[places->n++] = (Matte){p->at, p->ns, p->lift, t->inside};
    return pool_at(s->pool, p->at, p->ns, p->across, draw_two(r), out);
}

/// The eye's ray that met nothing: what is behind shows, stained by any glass on the way.
static void behind(const RenderScene *s, PathSeen *out, V3 keep, float veil, V3 d, const Rules *rules, bool bare) {
    if (rules->world) {
        V3 c;
        if (!s->plate || !s->plate->see(s->plate->of, d, &c)) c = world_see(s->lights.world, d);
        out->light = add(out->light, each_mul(keep, c));
    } else {
        // One number says how much shows, for all colours: the rest of the stain is drawn on, as it would look on what is said to be behind.
        float least = leastf(leastf(keep.c[0], keep.c[1]), keep.c[2]);
        out->clear += least / mostf(veil, 1e-4f);
        out->veil += least;
        out->light = add(out->light, each_mul(sub(keep, three(least)), rules->behind));
    }
    if (bare) out->color = add(out->color, keep);
}

/// Sends a path on from a point the way it bounced. `odds`: by which lights were aimed for there, or null.
static void sent(const RenderScene *s, Way *t, const Point *p, const Bounce *b, const Odds *odds, bool clear) {
    V3 way = world(p, b->way);
    // A smooth side can send light into a flat face it should leave by: it leaves it all the same.
    float lies = dot(way, p->ng), pdf = b->pdf;
    bool on = b->way.c[2] > 0.f;
    // On what is smooth over its flats, lights are found by aiming alone where the two do not agree.
    bool round = on && p->wide > 0.f;
    if (round && (lies <= 0.f || dot(way, p->nv) <= 0.f)) pdf = leastf(pdf, 1e-6f);
    if (on != (lies > 0.f)) { way = unit(sub(way, mul(p->ng, 2.f * lies))); if (!round) pdf = 0.f; }
    t->keep = each_mul(t->keep, b->keep);
    t->past = t->past && b->glass && !on;
    if (!on && !p->s.thin && b->glass) { if (p->front) glass_put(&t->inside, p->mat); else glass_take(&t->inside, p->mat); }
    if (b->glass && clear) {
        // Still the same look, or the same aim, gone on through it. Past a flat pane that finds what aiming does, and they share it.
        if (on || !material_pane(&AT(s->mats, p->mat))) t->through = t->aimed;
        t->eye = t->eye && !on;
    } else {
        t->eye = t->through = false;
        // A mirror's way: nothing else could have found what is there.
        if (odds && pdf > 0.f && (on || !b->glass)) aimed_from(t, p->at, odds, pdf); else t->aimed = false;
        t->bounced++;
        // A shine seen in a matte thing is blurred: sharp, it would be a speck.
        t->least = mostf(t->least, b->alpha >= 1.f ? .12f : b->alpha * .5f);
        t->parting = mostf(t->parting, b->alpha);
    }
    t->o = start(p, way); t->d = way;
}

static inline void light_on(const Way *t, PathSeen *out, V3 l, const Rules *rules) {
    l = each_mul(t->keep, l);
    out->light = add(out->light, t->bounced > 1 || (t->bounced == 1 && t->through) ? dimmed(l, rules->clamp) : l);
}
/// Light met on the way: all of it where none was aimed for, its share where some was.
static inline float share_of(const Way *t, const Rules *rules, float chance) { return !t->aimed ? 1.f : t->through ? (rules->caustics ? 1.f : 0.f) : weigh(t->pdf, chance * (float)t->odds.aims); }

/// Goes on from a matte place that takes light from all sides above it, such as the shadow floor to all but the eye.
static void from_matte(const RenderScene *s, Way *t, const Point *pt, V3 at, V3 d, PathSeen *out, const Rules *rules, Sampler *r, V3 *w) {
    Odds odds;
    light_odds(&s->lights, at, &UP, &odds);
    t->bounced++;
    out->light = add(out->light, dimmed(each_mul(t->keep, aimed(s, pt, nearby(pt, mul(d, -1.f)), &odds, rules, r)), rules->clamp));
    *w = sample_cosine(draw_two(r));
    aimed_from(t, at, &odds, w->c[2] * ONE_PI);
    t->through = false; t->least = .25f; t->parting = 1.f;
}

static void going(const RenderScene *s, Way *t, PathSeen *out, const Rules *rules, Sampler *r, Mattes *places, Past *past) {
    uint32_t shed = 0;
    for (uint32_t depth = t->depth; depth < rules->depth; depth++) {
        t->depth = depth + 1;
        V3 o = t->o, d = t->d;
        CrowdMet h;
        bool met = hit(s, o, d, t->eye, t->combed, r, &h);
        if (!depth && t->eye) out->of = met ? AT(s->faces, h.tri).mat + 1 : 0;
        float far = met ? h.t : FLT_MAX;
        const Material *in = t->inside.n ? &AT(s->mats, t->inside.mats[t->inside.n - 1]) : NULL;
        if (in && in->water && in->water->murk.is) {
            float on = -logf(mostf(1.f - draw_one(r), 1e-7f)) / in->water->per;
            if (on < far) {
                // Met by what is in the water: as a matte thing that lies there, open to above.
                t->keep = each_mul(faded(t->keep, in->absorb, on), in->water->murk.at);
                V3 p = add(o, mul(d, on)), w;
                Point pt = plain(p, UP, p);
                if (!t->told) { t->told = true; out->color = t->keep; out->normal = UP; }
                from_matte(s, t, &pt, p, d, out, rules, r, &w);
                t->o = p; t->d = world(&pt, w);
                t->eye = t->past = false;
                continue;
            }
        }
        // Glass takes its colour from how far light went in it.
        if (in && far < FLT_MAX && NOT_ALIKE(in->absorb)) t->keep = faded(t->keep, in->absorb, far);
        bool floor = s->catch_.is && d.c[2] < 0.f && o.c[2] > s->catch_.z && (s->catch_.z - o.c[2]) / d.c[2] < far;
        if (floor) far = (s->catch_.z - o.c[2]) / d.c[2];
        // Hair before all that. What comes from a hair goes past the others, with what they leave of it.
        HairMet hm;
        bool haired = false;
        if (s->hair && t->combed) {
            float n = s->hair->many(s->hair->of, o, d, far, draw_one(r), 0.f);
            for (int i = 0; i < 3; i++) t->keep.c[i] = t->keep.c[i] * expf(n * t->comb.c[i]);
        } else if (s->hair) haired = s->hair->first(s->hair->of, o, d, 0.f, far, &hm);
        t->combed = false;
        if (haired) { far = hm.t; floor = false; }
        t->apart += t->parting * far;
        t->gone += far;
        if (s->wide && t->eye && !t->inside.n) {
            V3 light;
            float lets = s->wide->along(s->wide->of, o, d, far, &light);
            out->air = add(out->air, each_mul(t->keep, light));
            t->keep = mul(t->keep, lets);
            t->veil *= lets;
        }
        float hides = s->glows && !t->inside.n ? glowing(s, t, far, out, rules, r->when) : 1.f;
        if (s->air && s->air->ready && !t->inside.n) {
            AirWho who = t->eye ? AIR_EYE : !t->aimed ? AIR_ALL : t->through ? (rules->caustics ? AIR_ALL : AIR_PATH) : AIR_SHARE;
            AirWay w = s->air->along(s->air->of, o, d, far, who, t->odds.of, t->pdf, draw_one(r));
            if (NOT_ALIKE(w.fire)) light_on(t, out, w.fire, rules);
            V3 l = each_mul(t->keep, w.light);
            if (t->eye) out->air = add(out->air, l); else out->light = add(out->light, dimmed(l, rules->clamp));
            t->keep = mul(t->keep, w.lets);
            t->veil *= w.lets;
        }
        if (hides < 1.f) { t->keep = mul(t->keep, hides); t->veil *= hides; }
        V3 found = NOUGHT, glow;
        float chance;
        // The eye looks for those lamps only that it sees.
        for (size_t i = 0; light_met(&s->lights, o, d, far, t->eye, t->aimed && !t->through ? &t->odds : NULL, &i, &glow, &chance);) {
            float w = share_of(t, rules, chance);
            for (int k = 0; k < 3; k++) found.c[k] += glow.c[k] * w;
        }
        light_on(t, out, found, rules);
        if (haired) {
            if (!strand(s, hm, NULL, t, out, rules, r)) return;
            if (s->hair->exact) continue;
            // What a dark hair gets by way of something bright beside it is little: one path in many with much of it is a speck.
            Rules less = *rules;
            less.clamp = rules->clamp * .1f;
            go(s, t, out, &less, r, places);
            return;
        }
        if (floor) {
            V3 p = add(o, mul(d, far)), l, w;
            if (t->eye || (t->past && !rules->world)) {
                float shade[2], k = lum(t->keep);
                shaded(s, p, r, shade);
                out->shade[0] += shade[0] * k; out->shade[1] += shade[1] * k;
                behind(s, out, t->keep, t->veil, d, rules, !t->told);
                return;
            }
            // To the rest it is a grey floor.
            Point pt = plain(p, UP, p);
            pt.across[0] = v3(1.f, 0.f, 0.f); pt.across[1] = v3(0.f, 1.f, 0.f);
            pt.s.color = three(s->catch_.color);
            if (known(s, &pt, t, r, places, &l)) { out->light = add(out->light, mul(each_mul(t->keep, l), s->catch_.color)); return; }
            from_matte(s, t, &pt, p, d, out, rules, r, &w);
            t->keep = mul(t->keep, s->catch_.color);
            t->o = off(p, UP); t->d = w;
            continue;
        }
        if (!met) {
            if (t->eye || (t->past && !rules->world)) { behind(s, out, t->keep, t->veil, d, rules, !t->told); return; }
            // An even world is aimed for by none, so all that find it bring it, past glass too, but for hair, which has it already.
            bool even = s->lights.world->even;
            float w = t->aimed && even ? (t->pdf <= 0.f && s->hair && !s->hair->exact ? 0.f : 1.f) : t->aimed && !t->through ? share_of(t, rules, light_world_chance(&s->lights, &t->odds, d)) : share_of(t, rules, 0.f);
            light_on(t, out, mul(world_see(s->lights.world, d), w), rules);
            return;
        }
        const Face *face = &AT(s->faces, h.tri);
        const Material *mat = &AT(s->mats, face->mat);
        if (t->first) { out->subject = face->subject ? 1.f : 0.f; t->first = false; }
        // A strip of hair is lit as the hair it shows.
        if (s->hair && is_hair(mat)) {
            HairShown on;
            strip(s, &h, mat->strips.kind, r, &hm, &on);
            if (!strand(s, hm, &on, t, out, rules, r)) return;
            Rules less = *rules;
            less.clamp = rules->clamp * .1f;
            go(s, t, out, &less, r, places);
            return;
        }
        Point p;
        point(s, d, &h, &t->inside, t->least, r->when, breadth(s, t->gone) + t->apart, t->bounced > 0, &p);
        // How much of what the eye meets here is this.
        float shows = 1.f;
        if (t->eye && mat->over > 0.f) {
            float a = there_on(s, mat, face, &h, d, breadth(s, h.t), r->when);
            if (a < 1.f) {
                Way w = *t;
                PathSeen other = {0};
                Sampler own = sampler_aside(r, 2);
                w.o = start(&p, d); w.keep = mul(t->keep, 1.f - a);
                go(s, &w, &other, rules, &own, places);
                *past = (Past){true, a, other};
                shows = a;
            }
        }
        // All the light of it that is there, and then either itself or what is behind it: no step of a way.
        if (t->eye && material_sheds(mat)) {
            const float a = there_on(s, mat, face, &h, d, breadth(s, h.t), r->when);
            light_on(t, out, mul(p.emit, a), rules);
            out->glow = add(out->glow, each_mul(t->keep, mul(p.emit, a / mostf(top_of(p.emit), 1.f))));
            p.emit = NOUGHT;
            if (a < 1.f && shed < 512 && draw_one(r) >= a) { shed++; depth--; t->o = start(&p, d); continue; }
        }
        V3 v = nearby(&p, mul(d, -1.f));
        if (top_of(p.emit) > 0.f) {
            uint32_t lamp = light_lamp(&s->lights, face->group, h.of);
            // One no path aims for is found by all that come.
            float w = lamp == LAMP_NONE ? 1.f : 0.f;
            if (lamp != LAMP_NONE && t->aimed && !t->through) {
                Tri3 now = scene_corners(s, h.tri, r->when);
                float shrunk = 1.f, all = light_group_chance(&s->lights, &t->odds, t->from, lamp, len(sub(p.at, t->from)), dot(d, p.ng));
                scene_shrunk(s, h.tri, &now, &shrunk);
                w = share_of(t, rules, all * shrunk);
            } else if (lamp != LAMP_NONE) w = share_of(t, rules, 0.f);
            light_on(t, out, mul(p.emit, w * shows), rules);
            if (t->eye) out->glow = add(out->glow, each_mul(t->keep, mul(p.emit, shows / mostf(top_of(p.emit), 1.f))));
        }
        // From here on it is a cloth seen: what is behind it is the other path's.
        if (shows < 1.f) { t->keep = mul(t->keep, shows); t->past = false; }
        // Glass the eye looks through: nothing is aimed for, so what is behind it is as it is bent.
        bool clear = p.s.glass > 0.f && (p.s.alpha < .1f || t->through || (t->aimed && !rules->caustics));
        if (!t->told && !(clear && p.s.glass > .5f)) {
            t->told = true;
            V3 c = no_more(top_of(p.emit) > 0.f ? p.emit : add(mul(p.s.color, 1.f - p.s.coat * .04f), three(p.s.shine)), 1.f);
            out->color = each_mul(t->keep, c);
            out->normal = p.ns; out->dull = sqrtf(p.s.alpha);
        }
        V3 matte;
        float rest;
        // What falls on its matte part is known already, from others that came here: only its shine goes on.
        if (!t->eye && p.front && p.soft <= 0.f && mat->over <= 0.f) {
            V3 l;
            surface_halves(&p.s, &s->tables->shine, v.c[2], &matte, &rest);
            if (top_of(matte) > 0.f && known(s, &p, t, r, places, &l)) {
                out->light = add(out->light, each_mul(t->keep, each_mul(l, matte)));
                float on = withinf(rest, .05f, 1.f);
                if (rest <= 0.f || draw_one(r) >= on) return;
                t->keep = mul(t->keep, 1.f / on);
                p.s.bare = true;
            }
        }
        // Clear glass near the eye: what is behind it always, and what it mirrors far more often than it does.
        if (t->splits > 0 && t->parting <= 0.f && p.s.glass >= 1.f && p.s.alpha < MIRROR && p.s.coat <= 0.f) {
            float f = surface_split(&p.s, v.c[2]);
            Bounce b;
            V2 none = {{0.f, 0.f}};
            t->splits--;
            if (f < 1.f) {
                Sampler own = sampler_aside(r, 1);
                float often = leastf(top_of(t->keep) * f * OFTEN, 1.f);
                if (draw_one(&own) < often && surface_bounce(&p.s, &s->tables->shine, v, .5f, none, 0.f, NULL, &b)) {
                    Way back = *t;
                    back.keep = mul(t->keep, f / often); back.told = back.glance = true;
                    sent(s, &back, &p, &b, NULL, clear);
                    go(s, &back, out, rules, &own, places);
                }
                if (!surface_bounce(&p.s, &s->tables->shine, v, .5f, none, 1.f, NULL, &b)) return;
                t->keep = mul(t->keep, 1.f - f);
                sent(s, t, &p, &b, NULL, clear);
                continue;
            }
        }
        // Under a soft surface light wanders before it comes out again: its matte part is lit where that is, and only its shine here.
        bool soft = false;
        float often = 1.f;
        if (p.soft > 0.f && p.s.glass <= 0.f) {
            surface_halves(&p.s, &s->tables->shine, v.c[2], &matte, &rest);
            if (top_of(matte) > 0.f) { soft = p.s.bare = true; if (rest > 0.f) often = withinf(top_of(matte) / (top_of(matte) + rest), .1f, .9f); }
        }
        // Nor from inside glass, where every light is through a border that bends its way.
        bool aims = !surface_mirror(&p.s) && !((clear || !p.front) && p.s.glass >= 1.f);
        Odds odds;
        if (aims) {
            light_odds(&s->lights, p.at, p.s.glass > 0.f || p.s.over > 0.f || p.lens ? NULL : &p.nv, &odds);
            // In a street of lamps some are behind walls: what the eye sees looks for more than one.
            if (!t->bounced && light_many(&s->lights)) odds.aims = 4;
            V3 l = each_mul(t->keep, aimed(s, &p, v, &odds, rules, r));
            out->light = add(out->light, t->bounced > 0 ? dimmed(l, rules->clamp) : l);
        }
        float pick = draw_one(r);
        V2 u = draw_two(r);
        float side = draw_one(r);
        if (soft && pick < often) { if (!under(s, t, &p, mul(matte, 1.f / often), out, rules, r)) return; }
        else {
            if (soft) { pick = (pick - often) / (1.f - often); t->keep = mul(t->keep, 1.f / (1.f - often)); }
            Bounce b;
            if (!surface_bounce(&p.s, &s->tables->shine, v, pick, u, side, mat->table, &b)) return;
            sent(s, t, &p, &b, aims ? &odds : NULL, clear);
        }
        if (depth > 3) {
            float on = withinf(top_of(t->keep), .02f, .95f);
            if (draw_one(r) >= on) return;
            t->keep = mul(t->keep, 1.f / on);
        }
    }
}
