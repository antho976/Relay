// The hair of an insect: stiff bristles, each one thin face with a root, thick on a bee and one by one on a spider's legs. Not a groom: it is as
// coarse as the thing is large, stands off the shell, and is the same mesh near by and far off.
#include "insect/kit.h"
#include <float.h>

/// Of a kind's body, and of its legs: how many, how long, how wide where they begin, how far they lie back.
typedef struct { float many, long_, wide, lean; } Pile;
typedef struct { InsectIs is; Pile body, limb; } Coat;
static const Coat COATS[] = {
    {IS_BEE, {7000.f, 0.058f, 0.0052f, 0.55f}, {0.f, 0.f, 0.f, 0.f}}, {IS_MOTH, {6500.f, 0.070f, 0.0075f, 0.95f}, {0.f, 0.f, 0.f, 0.f}}, {IS_BUTTERFLY, {2200.f, 0.040f, 0.0050f, 0.80f}, {0.f, 0.f, 0.f, 0.f}},
    {IS_FLY, {900.f, 0.030f, 0.0024f, 0.70f}, {0.f, 0.f, 0.f, 0.f}}, {IS_SPIDER, {2600.f, 0.026f, 0.0024f, 0.95f}, {3600.f, 0.030f, 0.0023f, 0.70f}}, {IS_TARANTULA, {6500.f, 0.056f, 0.0050f, 1.00f}, {8000.f, 0.056f, 0.0044f, 0.80f}}};

static float luck(uint32_t *s) { uint32_t x = *s += 0x9e3779b9u; x = (x ^ x >> 16) * 0x85ebca6bu; x = (x ^ x >> 13) * 0xc2b2ae35u; return (float)((x ^ x >> 16) >> 8) / 16777216.f; }
static float area_of(const InsectPart *p, size_t t) { const uint32_t *c = p->tris.p[t].v; return 0.5f * len(cross(sub(p->pts.p[c[1]], p->pts.p[c[0]]), sub(p->pts.p[c[2]], p->pts.p[c[0]]))); }
static bool grows(const InsectPart *p, bool limb) { return limb ? p->stuff == INSECT_LIMB && strncmp(p->bone, "feeler", 6) && strncmp(p->bone, "abdomen", 7) : p->stuff == INSECT_FUZZ; }

static void grown(Mem *m, InsectBuilt *b, Pile w, float much, bool limb) {
    float all = 0.f, due = 0.f; size_t had = b->parts.n;
    for (size_t i = 0; i < had; i++) if (grows(&b->parts.p[i], limb)) for (size_t t = 0; t < b->parts.p[i].tris.n; t++) all += area_of(&b->parts.p[i], t);
    if (all <= 0.f || w.many <= 0.f) return;
    float floor_ = FLT_MAX; for (size_t i = 0; i < b->legs.n; i++) floor_ = leastf(floor_, Z(b->legs.p[i].tip));
    float each = w.many * leastf(much, 2.f) / all, tall = w.long_ * sqrtf(withinf(much, 0.3f, 2.f)); uint32_t s = limb ? 7919u : 104729u;
    for (size_t i = 0; i < had; i++) {
        const InsectPart p = b->parts.p[i]; if (!grows(&p, limb)) continue;
        Mem own; mem_open(&own); V3s ways = {0}; SIZED(&own, ways, p.pts.n); FILL(ways, v3(0.f, 0.f, 0.f)); InsectPart o = {.bone = p.bone, .stuff = INSECT_BRISTLE};
        for (size_t t = 0; t < p.tris.n; t++) { const uint32_t *c = p.tris.p[t].v; V3 n = cross(sub(p.pts.p[c[1]], p.pts.p[c[0]]), sub(p.pts.p[c[2]], p.pts.p[c[0]])); for (int k = 0; k < 3; k++) ways.p[c[k]] = add(ways.p[c[k]], n); }
        for (size_t t = 0; t < p.tris.n; t++) for (due += each * area_of(&p, t); due >= 1.f; due -= 1.f) {
            const uint32_t *c = p.tris.p[t].v; float x = luck(&s), y = luck(&s); if (x + y > 1.f) { x = 1.f - x; y = 1.f - y; }
            float a[3] = {1.f - x - y, x, y}, along = 0.f, across = 0.f; V3 at = v3(0.f, 0.f, 0.f), up = at;
            for (int k = 0; k < 3; k++) { at = mad(at, p.pts.p[c[k]], a[k]); up = mad(up, unit(ways.p[c[k]]), a[k]); along += p.along.p[c[k]] * a[k]; across += p.across.p[c[k]] * a[k]; }
            // It lies back, and on a leg outward and down.
            V3 back = limb ? unit(v3(X(at), Y(at) + 0.2f, -0.35f * hypotf(X(at), Y(at)))) : v3(0.f, 1.f, 0.f); float j1 = luck(&s), j2 = luck(&s), j3 = luck(&s), j4 = luck(&s), j5 = luck(&s);
            up = unit(up); back = mad(back, up, -dot(back, up)); V3 wild = v3(j1 - 0.5f, j2 - 0.5f, j3 - 0.5f), way = unit(add(up, add(mul(back, w.lean), mul(wild, 0.70f)))), flat = cross(way, unit(v3(j3 - 0.5f, j1 - 0.5f, j2 - 0.5f)));
            if (len(flat) < 0.05f) continue;
            // Some stand far over the rest.
            flat = unit(flat); float h = tall * (0.55f + 0.55f * j4 + (j5 > 0.93f ? 0.5f : 0.f)), half = w.wide * (0.7f + 0.6f * j5) / 2.f; V3 root = mad(at, up, -0.12f * h), tip = mad(root, way, h), face = cross(mul(flat, 2.f * half), sub(tip, root));
            // None goes into the ground its feet are on.
            if (Z(tip) < floor_ + 0.004f) continue;
            if (dot(face, up) < 0.f) { flat = neg(flat); face = neg(face); }
            uint32_t n = (uint32_t)o.pts.n; V3 lit = unit(add(up, mul(unit(face), 0.35f)));
            PUSH(m, o.pts, mad(root, flat, -half)); PUSH(m, o.pts, mad(root, flat, half)); PUSH(m, o.pts, tip);
            for (int k = 0; k < 3; k++) { PUSH(m, o.along, along); PUSH(m, o.across, limb ? across + 2.f : across); PUSH(m, o.ring, k == 2 ? 1.f : 0.f); PUSH(m, o.ways, lit); }
            PUSH(m, o.tris, ((Tri){{n, n + 1, n + 2}}));
        }
        mem_close(&own);
        if (o.tris.n) PUSH(m, b->parts, o);
    }
}
void insect_haired(Mem *m, const RInsect *r, InsectBuilt *b) {
    for (size_t i = 0; i < COUNT(COATS); i++) if (COATS[i].is == insect_of_kind(r)->is && r->hair > 0.4) { grown(m, b, COATS[i].body, s_of(r->hair), false); grown(m, b, COATS[i].limb, s_of(r->hair), true); }
}
