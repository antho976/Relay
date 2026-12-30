// src/rig/graft/eye.rs in C: an eye anywhere on a skin: a ball under it, the skin drawn over that as lids and cut open.
#include "graft/work.h"

typedef struct { Here f; float r, cell, long_, over, under; } Set;
static float size_at(void *of, V3 p) {
    const Set *s = of;
    float d = len(sub(p, s->f.at));
    return d > s->r * 7.f ? FLT_MAX : s->cell + 0.4f * mostf(d - s->r * 2.1f, 0.f);
}
static bool near_it(void *of, V3 p) { const Set *s = of; return len(sub(p, s->f.at)) < s->r * 4.f; }
/// The opening: an almond, its upper edge higher, its corners a little apart in height.
static float slit(const Set *s, V3 l) {
    float x = l.c[0] / s->long_, bow = mostf(1.f - x * x, -1.f), y = l.c[1] - 0.05f * s->r * x, way = copysignf(1.f, bow);
    return y > 0.f ? s->over * way * powf(fabsf(bow), 0.75f) - y : s->under * way * powf(fabsf(bow), 0.9f) + y;
}
static float open_at(void *of, const Point *p) {
    const Set *s = of;
    V3 l = site_of(&s->f, p->at);
    return dot(p->up, s->f.z) < -0.2f || fabsf(l.c[2]) > s->r * 3.f ? -s->r : slit(s, l);
}
/// Before the lids: a lock of fur there would lie over the eye.
static float before_it(void *of, const Point *p) {
    const Set *s = of;
    const V3 l = site_of(&s->f, p->at);
    return leastf(s->r * 1.5f - hypotf(l.c[0], l.c[1]), s->r * 3.f - fabsf(l.c[2]));
}
static float crease(float s, float at, float wide) { return sq(mostf(1.f - sq((-s - at) / wide), 0.f)); }

bool orb_set(Site *w, const RGraftEye *e, RTexts *made, const char **why) {
    Soup *s = w->s;
    Mem *m = s->m;
    float r = e->size > 0. ? (float)e->size / 2.f : 0.0125f * w->size;
    // The way the skin faces round it on the whole.
    V3 up = w->frame.z;
    for (size_t i = 0; i < s->p.n; i++) {
        const Point *p = &s->p.p[i];
        if (len(sub(p->at, w->frame.at)) < r * 2.2f && dot(p->up, w->frame.z) > 0.f) up = add(up, p->up);
    }
    Here f = site_new(w->frame.at, unit(up), (float)e->turn);
    float sunk = (float)e->sunk, open = (float)e->open, lid = r * 1.16f;
    V3 ball = add(f.at, mul(f.z, -r * (0.42f + 0.75f * sunk)));
    Set set = {f, r, r * (w->fine ? 0.075f : 0.24f), r * 0.98f, r * (0.10f + 0.62f * open), r * (0.06f + 0.40f * open)};
    soup_finer(s, (SizeAsk){&set, size_at});
    soup_flip(s, (NearAt){&set, near_it});
    float mid = site_of(&f, ball).c[2];
    // ---- the skin over the ball, in a hollow or on a rise, creased over the upper lid
    for (size_t v = 0; v < s->p.n; v++) {
        Point *p = &AT(s->p, v);
        V3 l = site_of(&f, p->at);
        float q = hypotf(l.c[0], l.c[1] * 1.05f);
        if (q > r * 3.4f || fabsf(l.c[2]) > r * 4.f || dot(p->up, f.z) < 0.f) continue;
        float bowl = l.c[2] - r * 0.75f * sunk * (1.f - ease((q - r * 1.1f) / (r * 1.9f)));
        float shell = q < lid ? mid + sqrtf(lid * lid - q * q) : mid - (q - lid) * 1.4f;
        // The larger of the two, run into each other.
        float k = r * 0.55f, h = mostf(k - fabsf(bowl - shell), 0.f) / k;
        float z = mostf(bowl, shell) + h * h * k * 0.25f;
        // The fold over the upper lid, the one under the lower, and the lids' own thickness at their edge.
        float at = slit(&set, l), side = ease((1.25f - fabsf(l.c[0] / set.long_)) / 0.5f);
        z -= side * r * (l.c[1] > 0.f ? 0.17f * crease(at, r * 0.40f, r * 0.13f) - 0.10f * crease(at, r * 0.72f, r * 0.28f)
            : 0.09f * crease(at, r * 0.42f, r * 0.12f) - 0.08f * crease(at, r * 0.72f, r * 0.3f));
        z += r * 0.05f * crease(at, r * 0.08f, r * 0.12f);
        if (!(fabsf(z - l.c[2]) > 1e-7f)) continue;
        p->at = site_point(&f, v3(l.c[0], l.c[1], z));
        AT(s->touched, v) = 1;
    }
    IdsList loops = soup_carve(s, (InsideAsk){&set, open_at});
    if (!loops.n) { *why = "the skin could not be cut here: there is too little of it for an eye"; return false; }
    if (loops.n > 1) { *why = "the skin here is too folded for an eye: make it smaller, or move it"; return false; }
    if (w->rest) soup_shorn(s, w->rest, (InsideAsk){&set, before_it});
    Ids ring = AT(loops, 0), before = ring;
    Points own = {0};
    for (size_t i = 0; i < ring.n; i++) PUSH(m, own, AT(s->p, AT(ring, i)));
    uint32_t flesh = slot_of(w->mats, e->flesh), white = slot_of(w->mats, e->ball);
    // The lids' edge goes in to the ball, then back under them out of sight.
    static const float FINE[6][2] = {{0.02f, 1.13f}, {0.035f, 1.09f}, {0.03f, 1.05f}, {0.0f, 1.012f}, {-0.25f, 1.0f}, {-0.6f, 1.0f}};
    static const float LIGHT[3][2] = {{0.03f, 1.09f}, {0.0f, 1.012f}, {-0.5f, 0.995f}};
    for (size_t j = 0; j < (w->fine ? 6 : 3); j++) {
        float into = w->fine ? FINE[j][0] : LIGHT[j][0], far = w->fine ? FINE[j][1] : LIGHT[j][1];
        Ids ids = {0};
        for (size_t i = 0; i < own.n; i++) {
            Point p = AT(own, i);
            V3 d = sub(p.at, ball), l = site_of(&f, p.at);
            V3 c = mul(site_way(&f, v3(l.c[0], l.c[1], 0.f)), -1.f / mostf(hypotf(l.c[0], l.c[1]), 1e-6f));
            V3 way = unit(add(d, mul(c, into * r)));
            p.at = add(ball, mul(way, r * far));
            p.up = v3(0.f, 0.f, 0.f);
            p.mark[0] = 0.02f;
            p.mark[1] = 0.f;
            PUSH(m, ids, soup_push(s, p));
        }
        soup_band(s, before, ids, flesh, w->part);
        before = ids;
    }
    // ---- the ball: its front clear and standing out a little
    size_t sides = w->fine ? 48 : 18, rings = w->fine ? 26 : 9;
    PointRows rows = {0};
    Point tip = {0};
    for (size_t j = 0; j <= rings; j++) {
        float a = j < rings ? 1.75f * powf(1.f - (float)j / (float)rings, 1.1f) : 0.f;
        Points row = {0};
        for (size_t k = 0; k < sides; k++) {
            float t = j < rings ? -(float)k / (float)sides : 0.f;
            float si = sinf(a), c = cosf(a), sn = sinf(t * TAU_F), cs = cosf(t * TAU_F);
            float r1 = r * (1.f + 0.05f * powf(1.f - leastf(a / 0.62f, 1.f), 0.7f));
            // Where from its front, a quarter of the way round being the edge of what is told.
            float by = leastf(a / 3.2f, 0.5f);
            tip = AT(own, 0);
            tip.at = add(ball, site_way(&f, v3(si * cs * r1, si * sn * r1, c * r1)));
            tip.up = v3(0.f, 0.f, 0.f);
            tip.mark[0] = 0.5f + by * cs;
            tip.mark[1] = 0.5f + by * sn;
            if (j == rings) break;
            PUSH(m, row, tip);
        }
        if (j < rings) PUSH(m, rows, row);
    }
    site_tube(w, rows, white, w->part + 1, &tip);
    PUSH(m, *made, e->flesh);
    PUSH(m, *made, e->ball);
    return true;
}
