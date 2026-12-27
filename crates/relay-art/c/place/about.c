// What lies and grows against the foot of things that stand on the land: found from outside, where the ground meets them.
// src/place/mod.rs `about`.
#include "place/lie.h"

/// Of the earth heaped about a stone (words.h, FEET) how far out the stone's side comes through it, and how high it is there.
#define HEAP_OUT 0.62f
#define HEAP_HIGH 0.10f
typedef struct { uint32_t kind; Twin twin; } Lain;
LIST(Lain, Lains);
LIST(Lains, LainRows);
typedef struct { Laying *l; const RStrew *s; const Stoods *feet; const RCover *turf; const LieList *things; LainRows out; } About;
/// One of them: the middle of its ball and how far that goes.
typedef struct { const About *a; const Stood *f, *land; V3 c; float r; } Foot;

/// How the ground lies there at large, not one of its triangles.
static bool ground(const Stood *land, float x, float y, float r, float *mid, V3 *way) {
    float z[4]; const float by[4][2] = {{-r, 0.f}, {r, 0.f}, {0.f, -r}, {0.f, r}};
    if (!stead_top(land, (double)(x + 0.f), (double)(y + 0.f), mid, NULL)) return false;
    for (int k = 0; k < 4; k++) if (!stead_top(land, (double)(x + by[k][0]), (double)(y + by[k][1]), &z[k], NULL)) z[k] = *mid;
    *way = unit(v3(z[0] - z[1], z[2] - z[3], 2.f * r));
    return true;
}
static bool wet(const About *a, V3 p) {
    double o;
    for (size_t i = 0; i < a->s->off.n; i++) if (stead_wets(&a->l->waters, recipe_is(a->s->off.p[i].a, "water"), p, &o) && o < a->s->off.p[i].b) return true;
    return false;
}
/// Where its side goes into the ground, on that way round.
static bool meets(const Foot *f, float a, V3 *at, float *by) {
    float sn = sinf(a), cs = cosf(a), z, far = 0.f; Met h;
    if (!stead_top(f->land, (double)f->c.c[0], (double)f->c.c[1], &z, NULL)) return false;
    for (int k = 0; k < 2; k++) {
        if (!stead_first(f->f, v3(f->c.c[0] + cs * f->r * 1.2f, f->c.c[1] + sn * f->r * 1.2f, z + 0.04f * f->r), v3(-cs, -sn, 0.f), f->r * 2.4f, &h)) return false;
        far = f->r * 1.2f - h.t;
        if (!stead_top(f->land, (double)(f->c.c[0] + cs * far), (double)(f->c.c[1] + sn * far), &z, NULL)) return false;
    }
    *at = v3(f->c.c[0] + cs * far, f->c.c[1] + sn * far, z); *by = far;
    return true;
}
/// The heap about it, if the ground there is even enough for one: where, how it leans, how wide, and how far it is let down so that no part of
/// its rim stands over the ground. About a stone of metres on a bank it hung there like a tent.
typedef struct { bool is; float z; V3 way; float wide, over; } Mound;
static Mound mound_of(const Foot *f) {
    Mound o = {0}; float sum = -0.f, by; V3 at; int many = 0;
    for (int k = 0; k < 12; k++) if (meets(f, (float)k * TURN / 12.f, &at, &by)) { sum += by; many++; }
    if (many < 6) return o;
    o.wide = sum / (float)many;
    if (!ground(f->land, f->c.c[0], f->c.c[1], o.wide, &o.z, &o.way)) return o;
    if (o.way.c[2] < cosf(60.f * (3.14159265358979323846f / 180.f)) || wet(f->a, v3(f->c.c[0], f->c.c[1], o.z))) return o;
    float size = o.wide / HEAP_OUT * 1.05f, rim = -0.04f * leastf(0.28f / (HEAP_HIGH * size), 1.f), z;
    Put34 xf = stead_turn_put(stead_turn_to(o.way, 1.f), v3(f->c.c[0], f->c.c[1], o.z), size);
    for (int k = 0; k < 16; k++) {
        float a = (float)k * TURN / 16.f, sn = sinf(a), cs = cosf(a), q[3];
        for (int i = 0; i < 3; i++) q[i] = xf.m[i][0] * cs + xf.m[i][1] * sn + xf.m[i][2] * rim + xf.m[i][3];
        if (!stead_top(f->land, (double)q[0], (double)q[1], &z, NULL)) return o;
        o.over = mostf(o.over, q[2] - z);
    }
    o.is = o.over < 0.6f * leastf(HEAP_HIGH * size, 0.28f);
    return o;
}
static void about(const About *a, const Stood *t, Lains *out) {
    const RStrew *s = a->s; Mem *m = a->l->m;
    const Foot f = {a, t, &a->l->there.p[0], xf_point(&t->xf, t->own->mid), t->own->far * (float)stead_scale(&t->xf)};
    const float cx = f.c.c[0], cy = f.c.c[1], r = f.r, steep = (float)cos(radians(s->slope.c[1]));
    const RPlaceEyes eyes = stead_eyes(a->l->place);
    double d = 0.;
    for (size_t k = 0; k < eyes.n; k++) { double o = hypot((double)cx - eyes.p[k].at.c[0], (double)cy - eyes.p[k].at.c[1]); if (!k || o < d) d = o; }
    if (!eyes.n || d > (s->far.is ? s->far.v.c[1] : 100.) + (double)r) return;
    const uint32_t seed = s->seed ^ noise_hash(int32_of(cx * 8.f), int32_of(cy * 8.f), 7, 0x5e);
    const Mound mound = mound_of(&f);
    if (s->n.is) {
        if (!mound.is || mound.way.c[2] < steep) return;
        Turned turned_ = stead_turn_both(stead_turn_to(mound.way, 1.f), turn_round(luck(0, 1, seed) * TURN));
        // About a large one no higher than about a small one: earth and leaves, not a hill.
        float size = mound.wide / HEAP_OUT * (0.95f + 0.2f * luck(0, 2, seed)), low = leastf(0.28f / (HEAP_HIGH * size), 1.f);
        Lain one = {0, {stead_turn_put(turned_, v3(cx, cy, mound.z - mound.over), size), {{255, 255, 255, 255}}}};
        for (int i = 0; i < 3; i++) one.twin.xf.m[i][2] *= low;
        PUSH(m, *out, one);
        return;
    }
    // Fewer and larger far off, as all that is strewn is.
    double less = 1., shares = -0.;
    if (s->thin.is) { double x = s->thin.v / most(d, s->thin.v); less = most(x * x, 0.05); }
    for (size_t k = 0; k < s->things.n; k++) shares += s->things.p[k].b;
    const double many = least((double)(TURN * r * 0.8f) * s->per * less, 400.);
    const size_t all = place(floor(many)) + (luck(1, 0, seed) < (float)(many - trunc(many)));
    for (size_t k = 0; k < all; k++) {
        float x_ = (float)k * 0.618034f + luck(k, 3, seed) * 0.2f, way = (x_ - truncf(x_)) * TURN, by, z; V3 q, n;
        // It stands thick on one side and hardly on another.
        if (noise_at(v3(cosf(way) * 1.3f, sinf(way) * 1.3f, (float)(seed & 255u)), 3) < -0.42f + luck(k, 4, seed) * (float)s->clump) continue;
        if (!meets(&f, way, &q, &by)) continue;
        float l5 = luck(k, 5, seed), out_by = r * 0.02f + l5 * l5 * leastf(0.12f + 0.35f * by, 0.9f);
        float x = q.c[0] + cosf(way) * out_by, y = q.c[1] + sinf(way) * out_by;
        if (!ground(f.land, x, y, 0.25f, &z, &n) || n.c[2] < steep || wet(a, v3(x, y, z))) continue;
        float pick = luck(k, 6, seed) * (float)shares; size_t kind = 0;
        for (; kind < s->things.n; kind++) { pick -= (float)s->things.p[kind].b; if (pick < 0.f) break; }
        if (kind == s->things.n) kind--;
        float size = (float)(s->scale.c[0] + (s->scale.c[1] - s->scale.c[0]) * (double)luck(k, 7, seed)) * leastf(powf((float)less, -0.35f), 2.f);
        Turned turned_ = stead_turn_both(stead_turn_to(n, (float)s->tilt), turn_round(luck(k, 8, seed) * TURN));
        float v = (float)s->tint, heap = 0.f;
        // On the heap that lies there.
        if (mound.is) heap = mostf(leastf(HEAP_HIGH * by / HEAP_OUT, 0.28f) * 0.8f * mostf(1.f - out_by / (by * (1.f / HEAP_OUT - 1.f)), 0.f) - mound.over, 0.f);
        V3 p = v3(x, y, z + heap - (float)s->sink * size);
        Rgba tint = stead_tint(a->things->p[kind].lawn ? a->turf : NULL, p, 1.f - v * luck(k, 9, seed), v * 0.6f * (luck(k, 10, seed) - 0.5f));
        PUSH(m, *out, (Lain){(uint32_t)kind, {stead_turn_put(turned_, p, size), tint}});
    }
}
static void abouts(void *of, size_t from, size_t to) { About *a = of; for (size_t i = from; i < to; i++) about(a, &a->feet->p[i], &a->out.p[i]); }
void stead_about(Laying *l, const RStrew *s, const Stoods *feet, const RCover *turf, const LieList *things, TwinRows *out) {
    About a = {l, s, feet, turf, things, {0}};
    SIZED(l->m, *out, s->things.n);
    SIZED(l->m, a.out, feet->n);
    share(feet->n, 16, l->needs->threads, abouts, &a);
    for (size_t i = 0; i < a.out.n; i++) for (size_t k = 0; k < a.out.p[i].n; k++) { Lain one = a.out.p[i].p[k]; PUSH(l->m, AT(*out, one.kind), one.twin); }
}
