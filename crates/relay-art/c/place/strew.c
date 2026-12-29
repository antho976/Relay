// Things strewn over a ground by rule: how steep, how high, near what, in clumps, each a few numbers. src/place/mod.rs `strew`.
#include "place/lie.h"
#include <stdio.h>

/// What is kept off or near to: things that stand, or water or a path, and how far.
typedef struct { Stoods some; const Many *many; bool word, water; double d; } Beside;
LIST(Beside, Besides);
typedef struct { double c[4]; } Kept;
LIST(Kept, Kepts);
/// A triangle that may bear some: of which ground, and which of it; UINT32_MAX: any of it.
typedef struct { size_t g; uint32_t tri; } Bears;
LIST(Bears, Bearing);
LIST(Reals, RealRows);
LIST(Balls_, BallRows);
typedef struct { bool is; uint32_t kind; Twin twin; float size, loose; } Found;
LIST(Found, Founds);

typedef struct {
    Laying *l;
    const RStrew *s;
    const RCover *turf;
    const LieList *things;
    RPlaceEyes eyes;
    const RPlaceEye *eye;
    Stoods on, solid;
    Ids own;                                // of each ground: whose sums it goes by, UINT32_MAX for one that was put
    RealRows whole;
    Besides near, off;
    Kepts kept;
    BallRows round;
    Bearing tris;
    Reals sums;
    double sum, shares, stands;
    float flat, steep, patch, clump;
    bool wood;
    size_t from;                            // for one piece of the work
    Found *found;
    const Stood *g;
    double *area;
} Strewing;

static float field(const Strewing *w, V3 p, uint32_t k) {
    V3 q = v3(p.c[0] / w->patch, p.c[1] / w->patch, p.c[2] / w->patch);
    return noise_at(q, w->s->seed ^ k) + 0.45f * noise_at(mul(q, 2.7f), w->s->seed ^ k ^ 77u);
}
static float loose_of(const Strewing *w, float there_is) { return 1.f + (w->wood ? 9.f : 5.f) * w->clump * (1.f - there_is); }
/// How many from the start are at most this.
static size_t up_to(const Reals *l, double x) { size_t a = 0, b = l->n; while (a < b) { size_t k = a + (b - a) / 2; if (l->p[k] <= x) a = k + 1; else b = k; } return a; }
static bool beside(const Strewing *w, const Beside *b, V3 p, bool within_) {
    if (b->word) { double o; return stead_wets(&w->l->waters, b->water, p, &o) && (within_ ? o <= b->d : o < b->d); }
    for (size_t i = 0; i < b->some.n; i++) if (stead_near(&b->some.p[i], p, (float)b->d)) return true;
    return b->many && stead_many_near(b->many, p, (float)b->d);
}
/// Whether something went over that spot of the land (c/trod): nothing stands there.
static bool trodden(const Strewing *w, V3 p) {
    const RRecipe *r = w->l->recipe;
    for (size_t i = 0; i < r->assets.n; i++) {
        const RPart *of = place_part(&r->assets.p[i], GROWN_KIND_GROUND); const RGround *g = of ? place_kind(of, GROWN_KIND_GROUND)->ground : NULL;
        if (!g || !g->on) continue;
        const double x = 2. * ((double)p.c[0] - g->at.c[0]) / g->size.c[0], y = 2. * ((double)p.c[1] - g->at.c[1]) / g->size.c[1];
        if (x * x + y * y < 0.8) return true;
    }
    return false;
}
/// Moss lies on a stone as a skin: as wide as the stone goes on under it, turned as that is, and let in as far as that is round.
static bool skin(const Stood *g, V3 p, V3 n, const Lie *of, float *size, V3 *way, float *let) {
    float high = of->high * *size / 2.f, wide_ = of->wide * *size * 0.40f;
    V3 e1 = unit(cross(n, fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), e2 = cross(n, e1);
    for (int tries = 0; tries < 6; tries++, wide_ *= 0.72f) {
        float lift = wide_ * 0.8f + 0.01f, z[10], a = 0.f, b = 0.f, m = 0.f, sn[10], cs[10];
        bool whole_ = true;
        for (int k = 0; k < 10 && whole_; k++) {
            float t = (float)k * TURN / 10.f; Met h;
            sn[k] = sinf(t); cs[k] = cosf(t);
            whole_ = stead_first(g, add(p, add(mul(n, lift), add(mul(e1, cs[k] * wide_), mul(e2, sn[k] * wide_)))), mul(n, -1.f), lift * 2.f, &h);
            if (whole_) z[k] = lift - h.t;
        }
        if (!whole_) continue;
        for (int k = 0; k < 10; k++) { a += z[k] * cs[k]; b += z[k] * sn[k]; m += z[k]; }
        a = a / 5.f / wide_; b = b / 5.f / wide_; m = m / 10.f;
        float low = m, k = wide_ / (of->wide * *size * 0.40f);
        for (int i = 0; i < 10; i++) low = leastf(low, z[i] - (a * cs[i] + b * sn[i]) * wide_);
        // Its skirt goes down by most of its height, and its middle must still stand out of the stone.
        if (low > -high * k * 0.60f) { *way = unit(add(n, add(mul(e1, -a), mul(e2, -b)))); *let = leastf(low, 0.f) * 0.6f; *size *= k; return true; }
    }
    return false;
}
static bool find(const Strewing *w, size_t i, Found *out) {
    const RStrew *s = w->s; const uint32_t seed = s->seed; const LieList *things = w->things; const Stood *land = &w->l->there.p[0];
    // Even over the ground: each next one is a golden step on.
    double u0 = ((double)i + 0.5) * 0.618033988749895 + (double)luck(0, 9, seed);
    u0 = u0 - trunc(u0);
    size_t t = up_to(&w->sums, u0 * w->sum);
    if (t > w->sums.n - 1) t = w->sums.n - 1;
    size_t g = w->tris.p[t].g, tri = w->tris.p[t].tri;
    bool copy_ = w->own.p[g] != UINT32_MAX;
    if (tri == UINT32_MAX) {
        const Reals *l = &AT(w->whole, w->own.p[g]);
        if (!l->n) return false;
        tri = up_to(l, (double)luck(i, 13, seed) * l->p[l->n - 1]);
        if (tri > l->n - 1) tri = l->n - 1;
    }
    Tri3 at_ = stead_tri(&w->on.p[g], tri);
    float r_ = sqrtf(luck(i, 1, seed)), q_ = luck(i, 2, seed);
    V3 p = add(mul(at_.p[0], 1.f - r_), add(mul(at_.p[1], r_ * (1.f - q_)), mul(at_.p[2], r_ * q_))), n = unit(side_of(&at_));
    if (copy_ && !(n.c[2] >= w->steep - 1e-5f && n.c[2] <= w->flat + 1e-5f)) return false;
    if (s->height.is) {
        // Its edge is no line.
        double lo = s->height.v.c[0], hi = s->height.v.c[1], z = (double)p.c[2] + least(hi - lo, 40.) * 0.08 * (double)field(w, p, 31);
        if (z < lo || z > hi) return false;
    }
    float grow = 1.f;
    if (s->far.is) {
        double from = s->far.v.c[0], to = s->far.v.c[1], d = 0., o; bool any = false;
        for (size_t k = 0; k < w->eyes.n; k++) if (stead_sees(&w->eyes.p[k], (double)p.c[0], (double)p.c[1], &o) && (!any || o < d)) { any = true; d = o; }
        if (!any || d < from || d > to) return false;
        // It ends by thinning out.
        if (to > from && (double)luck(i, 12, seed) > (to - d) / ((to - from) * 0.25)) return false;
    }
    if (s->thin.is && w->eyes.n) {
        double d = 0., far = s->thin.v;
        for (size_t k = 0; k < w->eyes.n; k++) { double o = hypot((double)p.c[0] - w->eyes.p[k].at.c[0], (double)p.c[1] - w->eyes.p[k].at.c[1]); if (!k || o < d) d = o; }
        double x = far / most(d, far); float k = (float)most(x * x, 0.02);
        if (luck(i, 3, seed) > k) return false;
        grow = leastf(powf(k, -0.35f), 3.f);
    }
    // In clumps, and those thick in one part of the land and thin in another.
    const float clump = w->clump; const bool wood = w->wood;
    float there_is = 1.f;
    if (clump > 0.f) {
        float a = wood ? -0.17f + 0.20f * clump : -0.15f + 0.35f * clump, b = wood ? -0.02f + 0.20f * clump : 0.15f + 0.35f * clump;
        there_is = rise32(a, b, field(w, p, 5) + (wood ? 1.05f : 0.75f) * noise_at(mul(p, 1.f / (w->patch * 7.f)), seed ^ 6u));
    }
    if (luck(i, 4, seed) > (1.f - clump) * (wood ? 1.f - leastf(1.4f * clump, 0.97f) * (1.f - there_is) : 1.f) + clump * there_is) return false;
    for (size_t k = 0; k < w->near.n; k++) if (!beside(w, &w->near.p[k], p, true)) return false;
    if (w->on.n && recipe_alike(w->on.p[0].mesh, w->l->place->land) && trodden(w, p)) return false;
    for (size_t k = 0; k < w->off.n; k++) if (beside(w, &w->off.p[k], p, false)) return false;
    // Inside something that was put there: the first of it straight up is met from within.
    V3 o = add(p, add(mul(n, 0.02f), v3(0.f, 0.f, 0.01f)));
    for (size_t k = 0; k < w->solid.n; k++) {
        Met h;
        if (!stead_first(&w->solid.p[k], o, v3(0.f, 0.f, 1.f), 2000.f, &h)) continue;
        Tri3 of = stead_tri(&w->solid.p[k], h.tri);
        if (side_of(&of).c[2] > 0.f) return false;
    }
    // Which of them: each kind has ground of its own where they stand in clumps.
    float pick = luck(i, 5, seed); size_t kind = 0;
#define SHARE_OF(k) ((float)(s->things.p[k].b / w->shares) * (clump > 0.f ? mostf(1.f + 2.5f * clump * field(w, p, 100u + (uint32_t)(k)), 0.02f) : 1.f))
    if (s->things.n > 1) {
        float all = -0.f;
        for (size_t k = 0; k < s->things.n; k++) all += SHARE_OF(k);
        pick *= all;
        for (kind = 0; kind < s->things.n; kind++) { pick -= SHARE_OF(kind); if (pick < 0.f) break; }
        if (kind == s->things.n) kind--;
    }
    const Lie *of = &things->p[kind];
    const bool skinned = of->skin && !s->tumble;
    float lo = (float)s->scale.c[0], hi = (float)s->scale.c[1], size = lo + (hi - lo) * luck(i, 6, seed);
    // A colony of moss: few large ones, many small about them.
    if (skinned) { float x = luck(i, 14, seed); size *= 0.35f + 0.85f * (x * x); }
    // In a clump they came up together: here a stand of old ones, there one of young.
    if (clump > 0.f && !skinned) size += (lo + (hi - lo) * withinf(0.5f + 1.1f * field(w, p, 47), 0.f, 1.f) - size) * 0.55f * clump;
    // Smaller at the edge of a clump.
    size *= grow * (1.f - 0.3f * clump * (1.f - there_is));
    // And low ones, fewer and fewer, up to where none grow.
    if (of->lined) {
        float over = (p.c[2] - of->line) / (0.24f * (fabsf(of->line) + 100.f)) + 0.9f * field(w, p, 48);
        if (luck(i, 15, seed) < rise32(-0.7f, 0.25f, over)) return false;
        size *= 1.f - 0.5f * rise32(-1.f, 0.2f, over);
    }
    if (w->eye && w->kept.n) {
        double x = (double)p.c[0] - w->eye->at.c[0], y = (double)p.c[1] - w->eye->at.c[1], d = most(hypot(x, y), 0.01), r = (double)(of->wide * size) / 2.;
        double high = ((double)p.c[2] + (double)(of->high * size) - w->stands) / d;
        for (size_t k = 0; k < w->kept.n; k++) {
            const double *c = w->kept.p[k].c;
            double turn = fmod(atan2(x, y) - c[0] + PI_, 2. * PI_);
            if (turn < 0.) turn += 2. * PI_;
            if (d < c[1] && high > c[3] && fabs(turn - PI_) < c[2] + atan(r / d)) return false;
        }
    }
    const Turned round = turn_round(luck(i, 7, seed) * TURN);
    Turned r;
    float down = 0.f;
    if (s->tumble) {
        // Any way up, each as likely.
        float z = luck(i, 10, seed) * 2.f - 1.f, a = luck(i, 11, seed) * TURN, l = sqrtf(mostf(1.f - z * z, 0.f));
        r = stead_turn_both(stead_turn_to(v3(l * cosf(a), l * sinf(a), mostf(z, -0.999f)), 1.f), round);
    } else {
        // None stands quite straight.
        float a = luck(i, 10, seed) - 0.5f, b = luck(i, 11, seed) - 0.5f, wide_ = of->wide * size, high = of->high * size, loose = 0.12f, tilt = (float)s->tilt;
        V3 lies = n;
        // A slab lies as the ground does under all of it, not as the one triangle at its middle; and not where that is so uneven that it would rock.
        if (s->tilt >= 0.5 && !s->on.n && wide_ > 0.4f && wide_ > high * 4.f) {
            float reach = wide_ * 0.6f, sn[8], cs[8], z[8]; int many = 0;
            for (int k = 0; k < 8; k++) { float t_ = (float)k * TURN / 8.f; sn[k] = sinf(t_); cs[k] = cosf(t_); many += stead_top(land, (double)(p.c[0] + cs[k] * reach), (double)(p.c[1] + sn[k] * reach), &z[k], NULL); }
            if (many == 8) {
                float ax = -0.f, ay = -0.f, mid = -0.f;
                for (int k = 0; k < 8; k++) { ax += z[k] * cs[k]; ay += z[k] * sn[k]; mid += z[k]; }
                ax /= 4.f; ay /= 4.f;
                down = mostf(p.c[2] - mid / 8.f, 0.f);
                for (int k = 0; k < 8; k++) if (p.c[2] - down + ax * cs[k] + ay * sn[k] - z[k] > 0.04f + high * 0.5f) return false;
                lies = unit(v3(-ax / reach, -ay / reach, 1.f));
                loose = 0.48f * high / wide_;
            }
        }
        r = stead_turn_both(stead_turn_to(unit(v3(lies.c[0] * tilt + a * loose, lies.c[1] * tilt + b * loose, 1.f - tilt + lies.c[2] * tilt)), 1.f), round);
    }
    float v = (float)s->tint;
    Rgba tint = stead_tint(of->lawn ? w->turf : NULL, p, 1.f - v * luck(i, 8, seed), v * 0.6f * (luck(i, 9, seed) - 0.5f));
    V3 at = s->sink != 0. ? add(p, mul(v3(0.f, 0.f, -1.f), (float)s->sink * size)) : p;
    at.c[2] -= down;
    // A stone lies in the ground and not on it: a part of it under the lowest place it stands over.
    if (of->bed && !s->on.n && !s->tumble) {
        float high = of->stone * size, reach = of->wide * size * 0.36f, low = p.c[2], z;
        for (int k = 0; k < 6; k++) { float t_ = (float)k * TURN / 6.f; if (stead_top(land, (double)(p.c[0] + cosf(t_) * reach), (double)(p.c[1] + sinf(t_) * reach), &z, NULL)) low = leastf(low, z); }
        at.c[2] = leastf(at.c[2], mostf(low, p.c[2] - high * 0.45f) - high * BEDDED);
    }
    if (skinned) {
        V3 way; float let;
        if (!skin(&w->on.p[g], p, n, of, &size, &way, &let)) return false;
        r = stead_turn_both(stead_turn_to(way, 1.f), round);
        at = add(p, mul(way, let));
    }
    *out = (Found){true, (uint32_t)kind, {stead_turn_put(r, at, size), tint}, size, loose_of(w, there_is)};
    return true;
}
static void finding(void *of, size_t a, size_t b) { Strewing *w = of; for (size_t i = a; i < b; i++) if (!find(w, w->from + i, &w->found[i])) w->found[i].is = false; }

/// Triangles that may bear any, and how much ground they are; below 0: none.
static double bears(const Strewing *w, size_t i) {
    const RStrew *s = w->s;
    Tri3 t = stead_tri(w->g, i); V3 n = side_of(&t); float a = len(n);
    if (a <= 0.f) return -1.;
    float up = n.c[2] / a;
    if (up > w->flat + 1e-5f || up < w->steep - 1e-5f) return -1.;
    if (s->height.is) {
        int under = 0, over = 0;
        for (int k = 0; k < 3; k++) { under += (double)t.p[k].c[2] < s->height.v.c[0]; over += (double)t.p[k].c[2] > s->height.v.c[1]; }
        if (under == 3 || over == 3) return -1.;
    }
    V3 mid = mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f); float r = 0.f;
    for (int k = 0; k < 3; k++) r = mostf(r, len(sub(t.p[k], mid)));
    for (size_t k = 0; k < w->round.n; k++) {
        const Balls_ *some = &w->round.p[k]; bool any = false;
        for (size_t j = 0; j < some->n && !any; j++) any = len(sub(mid, some->p[j].at)) < some->p[j].r + r;
        if (!any) return -1.;
    }
    if (s->far.is) {
        // Too far from every eye, or behind it by more than its own size.
        bool any = false;
        for (size_t k = 0; k < w->eyes.n && !any; k++) {
            const RPlaceEye *e = &w->eyes.p[k]; LookWays y = look_ways(e);
            double dx = (double)mid.c[0] - e->at.c[0], dy = (double)mid.c[1] - e->at.c[1];
            any = hypot(dx, dy) - (double)r <= s->far.v.c[1] && dx * y.f.c[0] + dy * y.f.c[1] >= (double)-r - 2.;
        }
        if (!any) return -1.;
    }
    return (double)a / 2.;
}
static void bearing(void *of, size_t a, size_t b) { Strewing *w = of; for (size_t i = a; i < b; i++) w->area[i] = bears(w, i); }

static const Many *copies_of(const Nameds *l, Text n) { for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return &l->p[i].many; return NULL; }
static Stoods all_of(Laying *l, Text n) { Stoods o = {0}; for (size_t i = 0; i < l->there.n; i++) if (recipe_alike(l->there.p[i].mesh, n)) PUSH(l->m, o, l->there.p[i]); return o; }
static bool named(Laying *l, const RStrew *s, const RTextReals *list, const char *word, const Nameds *copies, Besides *out) {
    for (size_t i = 0; i < list->n; i++) {
        Text n = list->p[i].a; bool water = recipe_is(n, "water");
        Beside b = {.d = list->p[i].b};
        if (water || recipe_is(n, "path")) {
            if (!l->waters.is) return stead_bad(l, &s->span, water ? "world.terrain(streams=[(x, y)], pools=[(x, y, r)]) makes some; or name an asset that was put" : "world.terrain(paths=[[(x, y), (x, y)]]) makes one; or name an asset that was put",
                "strew() %s \"%.*s\", and the land has none", word, (int)n.n, n.p);
            b.word = true; b.water = water;
        } else {
            b.some = all_of(l, n); b.many = copies_of(copies, n);
            if (!b.some.n && !b.many) return stead_bad(l, &s->span, "put() or strew() it first, or say \"water\" or \"path\"", "strew() %s %.*s, which is not there yet", word, (int)n.n, n.p);
        }
        PUSH(l->m, *out, b);
    }
    return true;
}
/// `m`: what it works with, which goes when it is done.
static bool strewn_in(Laying *l, Mem *m, const RStrew *s, const Nameds *copies, const RCover *turf, const LieList *things, size_t left, TwinRows *out) {
    Strewing w = {.l = l, .s = s, .turf = turf, .things = things, .shares = -0.};
    SIZED(l->m, *out, s->things.n);
    for (size_t i = 0; i < l->there.n; i++) {
        const Stood *t = &l->there.p[i]; bool land = recipe_alike(t->mesh, l->place->land);
        if ((land && !s->on.n) || lie_in(&s->on, t->mesh)) PUSH(m, w.on, *t);
        if (!land) PUSH(m, w.solid, *t);
    }
    for (size_t i = 0; i < s->on.n; i++) if (!copies_of(copies, s->on.p[i]) && !all_of(l, s->on.p[i]).n)
        return stead_bad(l, &s->span, "put() or strew() it first: on= is an asset that is there before this", "strew() on %.*s, which is not there yet", (int)s->on.p[i].n, s->on.p[i].p);
    if (!named(l, s, &s->near, "near", copies, &w.near) || !named(l, s, &s->off, "off", copies, &w.off)) return false;
    if (s->far.is && !l->place->eye) return stead_bad(l, &s->span, "world.place(land, eye=(x, y), look=(x, y))", "strew() far= is how far from the eye, and the place has none");
    w.eyes = stead_eyes(l->place);
    w.eye = w.eyes.n ? w.eyes.p : NULL;
    if (!w.eye && s->sight.n) return stead_bad(l, &s->span, "world.place(land, eye=(x, y), look=(x, y))", "strew() sight= is what the eye goes on seeing, and the place has no eye");
    if (w.eye) { float z; w.stands = w.eye->z.is ? w.eye->z.v : (stead_top(&l->there.p[0], w.eye->at.c[0], w.eye->at.c[1], &z, NULL) ? (double)z : 0.) + w.eye->up; }
    // What the eye must go on seeing: which way it is, how far, how wide to each side of that, and from how high a view of it begins.
    for (size_t i = 0; w.eye && i < s->sight.n; i++) {
        Stoods some = all_of(l, s->sight.p[i]);
        if (!some.n) return stead_bad(l, &s->span, "put() it first: sight= is what is put and must be seen", "strew() sight=%.*s, which was not put there", (int)s->sight.p[i].n, s->sight.p[i].p);
        for (size_t k = 0; k < some.n; k++) {
            size_t many = some.p[k].own->many, step = many ? (many - 1) / 4000 + 1 : 1;
            V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
            for (size_t j = 0; j < many; j += step) { V3 q = stead_tri(&some.p[k], j).p[0]; lo = lower(lo, q); hi = upper(hi, q); }
            double x = (double)(lo.c[0] + hi.c[0]) / 2. - w.eye->at.c[0], y = (double)(lo.c[1] + hi.c[1]) / 2. - w.eye->at.c[1];
            double d = hypot(x, y), r = (double)mostf(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]) / 2.;
            if (d > r) PUSH(m, w.kept, (Kept){{atan2(x, y), d, atan(r * 0.7 / d), ((double)lo.c[2] + (double)(hi.c[2] - lo.c[2]) * 0.06 - w.stands) / d}});
        }
    }
    w.flat = (float)cos(radians(s->slope.c[0])); w.steep = (float)cos(radians(s->slope.c[1]));
    // Near things that were put: only the ground round those counts, so that a few square metres of a wide land are found.
    for (size_t i = 0; i < w.near.n; i++) if (!w.near.p[i].many && !w.near.p[i].word) {
        Balls_ b = {0};
        for (size_t k = 0; k < w.near.p[i].some.n; k++) { const Stood *t = &w.near.p[i].some.p[k]; PUSH(m, b, (Ball){xf_point(&t->xf, t->own->mid), t->own->far * (float)stead_scale(&t->xf) + (float)w.near.p[i].d}); }
        PUSH(m, w.round, b);
    }
    for (size_t k = 0; k < w.on.n; k++) {
        size_t many = w.on.p[k].own->many; Reals area = {0};
        SIZED(m, area, many);
        w.g = &w.on.p[k]; w.area = area.p;
        share(many, 4096, l->needs->threads, bearing, &w);
        for (size_t i = 0; i < many; i++) if (area.p[i] >= 0.) { w.sum += area.p[i]; PUSH(m, w.tris, (Bears){k, (uint32_t)i}); PUSH(m, w.sums, w.sum); }
        PUSH(m, w.own, UINT32_MAX);
    }
    // Of copies each is drawn as one, and then a place on it: thousands of them are not laid out triangle by triangle.
    for (size_t i = 0; i < s->on.n; i++) {
        const Many *c = copies_of(copies, s->on.p[i]);
        if (!c) continue;
        Reals sums = {0}; double all = 0.;
        for (size_t k = 0; k < c->own->many; k++) { const Tri3 t = own_tri(c->own, k); all += (double)len(side_of(&t)) / 2.; PUSH(m, sums, all); }
        for (size_t k = 0; k < c->xfs.n; k++) {
            bool in = !s->far.is;
            for (size_t e = 0; e < w.eyes.n && !in; e++) in = hypot((double)c->balls.p[k].at.c[0] - w.eyes.p[e].at.c[0], (double)c->balls.p[k].at.c[1] - w.eyes.p[e].at.c[1]) < s->far.v.c[1] + (double)c->balls.p[k].r;
            if (!in) continue;
            Stood one = {{0}, c->own, c->xfs.p[k]}; double scale = stead_scale(&one.xf);
            w.sum += all * (scale * scale);
            PUSH(m, w.tris, (Bears){w.on.n, UINT32_MAX});
            PUSH(m, w.sums, w.sum);
            PUSH(m, w.on, one);
            PUSH(m, w.own, (uint32_t)w.whole.n);
        }
        PUSH(m, w.whole, sums);
    }
    if (!w.tris.n) return true;
    const size_t most_ = left < PLACE_MOST ? left : PLACE_MOST, want = s->n.is ? s->n.v : most_;
    size_t tries;
    if (s->n.is) tries = want * 40 > 4000 ? want * 40 : 4000;
    else {
        double t = s->per * w.sum;
        // Fewer grow far off: that is allowed for before it is said to be too much.
        if (t > (double)PLACE_MOST * (s->thin.is || s->far.is ? 12. : 1.)) return stead_bad(l, &s->span, "a smaller per_m2, far=(0, 60) for only what is seen near by, thin=20 for fewer far off, or n=",
            "strew() of %s a square metre on %.0f square metres would be %.1f million; %d million are the most a place holds", wild_shown(m, s->per), w.sum, t / 1e6, PLACE_MOST / 1000000);
        tries = place(ceil(t));
    }
    for (size_t k = 0; k < s->things.n; k++) w.shares += s->things.p[k].b;
    float widest = 0.f;
    w.wood = !s->on.n && things->n;
    for (size_t k = 0; k < things->n; k++) { widest = mostf(widest, things->p[k].wide); w.wood &= things->p[k].tree; }
    w.patch = (float)(s->patch.is ? s->patch.v : within((double)widest * 5., 1.5, 80.));
    w.clump = (float)s->clump;
    // Out of the clumps they stand far apart: as near as within one they would in the end fill the clearings too. Those too near one that
    // stands already are left out, in the order they were tried.
#define GAP(k, size) ((s->keep.is ? (float)s->keep.v : things->p[k].wide > 0.5f ? things->p[k].wide * 0.3f : 0.f) * (size))
    float gap = 0.f;
    for (size_t k = 0; k < things->n; k++) gap = mostf(gap, GAP(k, (float)s->scale.c[1] * (s->thin.is ? 3.f : 1.f)));
    gap *= loose_of(&w, 0.f);
    const float cell = mostf(gap, 1e-3f);
    Squares net = {0}; Balls_ taken = {0}; Founds found = {0};
    size_t n = 0;
    enum { AT_ONCE = 1 << 16 };
    SIZED(m, found, tries < AT_ONCE ? tries : AT_ONCE);
    w.found = found.p;
    for (w.from = 0; w.from < tries; w.from += AT_ONCE) {
        size_t many = tries - w.from < AT_ONCE ? tries - w.from : AT_ONCE;
        share(many, 512, l->needs->threads, finding, &w);
        for (size_t i = 0; i < many; i++) {
            const Found *f = &found.p[i];
            if (!f->is) continue;
            float g = GAP(f->kind, f->size) * f->loose;
            if (gap > 0.f) {
                V3 p = v3(f->twin.xf.m[0][3], f->twin.xf.m[1][3], f->twin.xf.m[2][3]); Cell at; bool is = false;
                for (int k = 0; k < 3; k++) at.c[k] = int32_of(floorf(p.c[k] / cell));
                for (int c = 0; c < 27 && !is; c++) {
                    Cell by = {{(int32_t)((uint32_t)at.c[0] + (uint32_t)(c % 3 - 1)), (int32_t)((uint32_t)at.c[1] + (uint32_t)(c / 3 % 3 - 1)), (int32_t)((uint32_t)at.c[2] + (uint32_t)(c / 9 - 1))}};
                    for (uint32_t k = stead_net_first(&net, by); k != UINT32_MAX && !is; k = stead_net_next(&net, k)) is = len(sub(taken.p[k].at, p)) < (g + taken.p[k].r) * 0.5f;
                }
                if (is) continue;
                stead_net_put(m, &net, at);
                PUSH(m, taken, (Ball){p, g});
            }
            PUSH(l->m, AT(*out, f->kind), f->twin);
            if (++n >= want) return true;
        }
        if (!s->n.is && n >= most_) return stead_bad(l, &s->span, "a smaller per_m2, or far= and thin=", "strew() comes to more than the %d million copies a place holds", PLACE_MOST / 1000000);
    }
    return true;
}
bool stead_strew(Laying *l, const RStrew *s, const Nameds *copies, const RCover *turf, const LieList *things, size_t left, TwinRows *out) {
    Mem own;
    mem_open(&own);
    const bool fine = strewn_in(l, &own, s, copies, turf, things, left, out);
    mem_close(&own);
    return fine;
}
