// Hair grown by a maker's own numbers (groom/own.h): the skin they lie on, how fine its guides are to be, and where one goes.
#include "groom/in.h"
#include "base/sort.h"

typedef struct { const Bvh *near; const Figure *f; const V3 *at; float *far; Hang *to; } Hanging;
static void hang_some(void *of, size_t from, size_t to) {
    const Hanging *h = of;
    for (size_t i = from; i < to; i++) {
        Near n;
        h->to[i] = (Hang){0};
        h->far[i] = FLT_MAX;
        if (!bvh_nearest(h->near, h->at[i], FLT_MAX, &n)) continue;
        h->far[i] = len(sub(n.at, h->at[i]));
        // As the nearest corner does: a skin of hair has its own points close enough.
        const uint32_t *t = SPAN(h->f->mesh.corners, n.tri * 3, 3);
        uint32_t best = t[0];
        for (int k = 1; k < 3; k++) if (len(sub(AT(h->f->mesh.at, t[k]), n.at)) < len(sub(AT(h->f->mesh.at, best), n.at))) best = t[k];
        if (best < h->f->skin.n) h->to[i] = AT(h->f->skin, best);
    }
}
bool groom_own_stands(Mem *m, const GroomOwn *o, const Figure *f, unsigned threads, Figure *out, const char **why) {
    const V3s at = o->points ? o->lines : o->at;
    const size_t step = o->points ? o->points : 1;
    *out = (Figure){.name = f->name, .joints = f->joints, .mats = f->mats};
    out->mesh = mesh_of_tris(m, o->at, o->tris);
    Mem own;
    mem_open(&own);
    V3s begin = {0};
    Floats far = {0};
    for (size_t i = 0; i < at.n; i += step) PUSH(&own, begin, AT(at, i));
    SIZED(&own, far, begin.n);
    SIZED(m, out->skin, begin.n);
    const Bvh near = bvh_new(&own, mesh_tri3s(&own, f->mesh.at, f->mesh.corners), threads);
    share(begin.n, 256, threads, hang_some, &(Hanging){&near, f, begin.p, far.p, out->skin.p});
    // What stands beside its figure was written in other units or other axes.
    V3 lo = {{FLT_MAX, FLT_MAX, FLT_MAX}}, hi = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    for (size_t i = 0; i < f->mesh.at.n; i++) { lo = lower(lo, AT(f->mesh.at, i)); hi = upper(hi, AT(f->mesh.at, i)); }
    const float big = len(sub(hi, lo));
    size_t off = 0;
    for (size_t i = 0; i < far.n; i++) off += !(AT(far, i) < 0.06f * big);
    if (off * 5 > far.n) {
        V3 a = {{FLT_MAX, FLT_MAX, FLT_MAX}}, b = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}};
        for (size_t i = 0; i < begin.n; i++) { a = lower(a, AT(begin, i)); b = upper(b, AT(begin, i)); }
        *why = rig_words(m, "it does not lie on the figure: it goes from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g), the figure from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g); metres, Z up, the front to -Y: a .glb's (x, y, z) is (x, -z, y)", (double)a.c[0], (double)a.c[1], (double)a.c[2], (double)b.c[0], (double)b.c[1], (double)b.c[2],
            (double)lo.c[0], (double)lo.c[1], (double)lo.c[2], (double)hi.c[0], (double)hi.c[1], (double)hi.c[2]);
    }
    mem_close(&own);
    return off * 5 <= far.n;
}

float groom_own_at(const Floats *of, const Tri *t, const float *w, float usual) {
    if (!of->n) return usual;
    float x = 0.f;
    for (int k = 0; k < 3; k++) x += w[k] * AT(*of, t->v[k]);
    return x;
}
V3 groom_own_way(const V3s *of, const Tri *t, const float *w) {
    V3 x = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 3; k++) x = add(x, mul(AT(*of, t->v[k]), w[k]));
    return x;
}
float groom_own_lock(const GroomOwn *o, const Tri *t, const float *w) {
    if (o->lock.n) return groom_own_at(&o->lock, t, w, 0.f);
    const float long_ = groom_own_at(&o->length, t, w, 0.f);
    return 0.34f * long_ * ease((long_ - 0.020f) / 0.016f);
}
/// `usual`: how long it is in the mean. Short hair stands closer than long, or the skin would be seen through it where it is shortest.
float groom_own_much(const GroomOwn *o, size_t v, float usual) {
    const float long_ = AT(o->length, v);
    return long_ > 0.f ? leastf(o->density.n ? AT(o->density, v) : 1.f, 100.f) * withinf(powf(usual / long_, 0.7f), 0.4f, 3.f) : 0.f;
}

RStyle groom_own_style(const GroomOwn *o, RStyle s, uint32_t strands, float *cm) {
    double area = 0., long_ = 0.;
    for (size_t i = 0; i < o->tris.n; i++) {
        const Tri t = AT(o->tris, i);
        const V3 a = AT(o->at, t.v[0]);
        float l = 0.f;
        for (int k = 0; k < 3; k++) l += AT(o->length, t.v[k]) / 3.f;
        if (!(l > 0.f)) continue;
        const double own = (double)len(cross(sub(AT(o->at, t.v[1]), a), sub(AT(o->at, t.v[2]), a))) / 2.;
        area += own;
        long_ += own * (double)l;
    }
    area = most(area, 1e-9);
    const float mean = mostf((float)(long_ / area), 1e-4f);
    // Some thousand guides over all of it, closer where its hair is shorter than they would be apart, and never more than have numbers.
    const float apart = mostf(leastf((float)sqrt(area / 9000.), 0.45f * mean), (float)sqrt(area / 36000.));
    *cm = apart / 0.86f;
    s.comb = (RComb){.is = COMB_DOWN};
    s.apart = 0.86f;
    s.long_ = mean / *cm;
    s.points = 9;
    // How much a place clumps is its own (`Groom.own`); this is what the most of it is.
    s.clump = (V2){{0.42f, 0.80f}}; s.from = 0.16f; s.spike = 0.45f;
    s.wave = (V2){{0.f, 5.f}}; s.curl = (V2){{0.f, 3.f}}; s.cut = 99.f;
    s.loose = 0.05f * s.long_; s.frizz = 0.012f * s.long_; s.stray = 0.10f * s.long_; s.fly = 0.02f; s.layers = 0.f;
    s.strands = strands ? strands : (uint32_t)between(place(area * 8e6), 20000, 600000);
    // As thick as a guard hair is; where there are too few to cover the skin, as thick as does.
    const float covers = (float)(4.5 * area / ((double)s.strands * (double)mean));
    s.wide = 0.5e6f * withinf(covers, 0.07e-3f, 0.05f * mean);
    const float lock = withinf(0.26f * mean, 0.0016f, 0.03f);
    s.locks = (RU32Two){{(uint32_t)between(place(area / (double)(lock * lock)), 60, 24000), 6}};
    for (size_t i = 0; i < o->curl.n && s.points < 28; i++) if (AT(o->curl, i) > 0.02f) s.points = 28;
    return s;
}

void groom_own_guide(const GroomOwn *o, const GroomCombing *by, const GroomSeed *seed, Tri t, uint32_t i, GroomPaper *on, GroomGuide *g) {
    enum { N = 9 };
    const uint32_t luck = by->r->seed;
    const float long_ = mostf(groom_own_at(&o->length, &t, seed->on, 0.f), 2e-4f), stiff = groom_own_at(&o->stiff, &t, seed->on, 0.5f), step = long_ / (float)N, clump = groom_own_at(&o->clump, &t, seed->on, 0.5f);
    V3 way = o->lie.n ? groom_own_way(&o->lie, &t, seed->on) : v3(0.f, 0.f, 0.f), p = seed->at;
    // What no way was said for falls, a little off the skin.
    if (len(way) < 0.05f) way = unit(add(v3(0.f, 0.f, -1.f), mul(seed->up, 0.45f)));
    way = unit(way);
    // How much it stands is what of it goes out; what was said along the skin lies as close as hair lies on hair.
    const float out = withinf(dot(way, seed->up), 0.10f, 1.f), soft = 1.f - stiff;
    V3 flat_ = sub(way, mul(seed->up, dot(way, seed->up)));
    // Neighbours part from each other, more where it is in locks, and each lies a little higher or lower than the next.
    const V3 drift = groom_drift(mul(seed->at, 1.f / (4.f * by->cm)), luck + 3);
    flat_ = add(flat_, mul(sub(drift, mul(seed->up, dot(drift, seed->up))), (0.10f + 0.30f * clump) * len(flat_)));
    const float up = out * (1.f + 0.35f * chance(luck, i, 8)), flat = sqrtf(mostf(1.f - out * out, 0.f));
    V3 along = len(flat_) > 1e-4f ? unit(flat_) : v3(0.f, 0.f, 0.f);
    on->path.n = 0;
    PUSH(on->m, on->path, p);
    float high = 0.f;
    for (int k = 1; k <= N; k++) {
        const float u = ((float)k - 0.5f) / (float)N;
        const GroomUnder under = groom_land_under(by->land, p, &on->room);
        // Soft hair bends over as it goes and comes to lie; long hair hangs by its weight.
        const float rises = up * mix(1.f, 1.f - 1.05f * ease(1.15f * u), soft), hangs = soft * ease(long_ / 0.12f) * u * 1.3f;
        V3 on_ = sub(along, mul(under.up, dot(along, under.up)));
        if (len(on_) > 1e-4f) on_ = unit(on_);
        V3 d = add(add(mul(on_, mostf(flat, 0.35f * soft * u)), mul(under.up, rises)), v3(0.f, 0.f, -hangs));
        d = len(d) > 1e-4f ? unit(d) : seed->up;
        p = add(p, mul(d, step));
        // Never into the skin, and each hair on those under it: the longer the higher.
        high = mostf(high, 0.06f * long_ * sqrtf(u));
        const GroomUnder now = groom_land_under(by->land, p, &on->room);
        if (now.d < high) p = add(p, mul(now.up, leastf(high - now.d, 1.4f * step)));
        PUSH(on->m, on->path, p);
    }
    groom_even(on->m, &on->sum, on->path.p, on->path.n, g->at, g->n);
    groom_stand(by, g, &on->room);
}
